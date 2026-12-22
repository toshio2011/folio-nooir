# Website device, resource, and Plugin Hub contract

Status: **shared contract proposal, awaiting Website/Master acceptance**. This contract names the production routes so Website and firmware can work in parallel. It does not enable live device actions or change the existing authentication boundary.

## Security boundary

- Website authenticates the user and verifies that the user is paired with the selected device. Relay routes below are server-side service routes; the browser never receives the device's Sync v1 bearer, signing key, or TLS client material.
- Firmware continues to use its provisioned, allowlisted HTTPS `SyncV1Https::Session`. Device identity and account identity come from that authenticated session, never from request JSON.
- Relay routes reject unpaired accounts, mismatched devices, expired/replayed grants, unsupported operation scopes, and requests whose digest or size disagrees with the signed/verified object.
- Do not proxy these actions through legacy unauthenticated `CrossPointWebServer` routes. TLS verification, origin allowlists, and the existing file integrity receipt stay enabled.

## File ID and destination negotiation

The existing whole-object `GET/PUT /api/v1/files?id=<opaque-file-id>` remains the transfer path. The new grant binds that object ID to one device-local destination and explicit overwrite consent.

### Website to relay

`POST /api/v1/file-grants` (Website user session; relay checks account/device pairing)

```json
{
  "schema": "nooir.file-grant.request.v1",
  "operation": "download_to_device",
  "fileId": "opaque-id-issued-by-relay",
  "path": "/Books/Example",
  "filename": "example.epub",
  "overwrite": false
}
```

`operation` is `download_to_device` or `upload_from_device`. Upload grants bind a relay-issued `fileId` to the source path and filename. The response is `nooir.file-grant.v1` with `grantId`, `fileId`, `deviceId`, `operation`, normalized `path`, `filename`, `overwrite`, `expiresAt`, and—when known—`bytes` and lowercase SHA-256. The relay records a one-use grant bound to the authenticated account/device pair. It must reject absolute host paths, traversal, empty path components, control characters, and filename path separators. The target's existing storage resolver remains the final path authority.

### Device consumption

`GET /api/v1/file-grants/pending` requires the device's scoped `files.grants` capability and returns a bounded `nooir.file-grants.v1` envelope:

```json
{
  "schema": "nooir.file-grants.v1",
  "grants": [{
    "grantId": "0123456789abcdef0123456789abcdef",
    "fileId": "opaque-id",
    "operation": "download_to_device",
    "path": "/Books/Inbox",
    "filename": "example.epub",
    "overwrite": false,
    "expiresAt": 1797955200000,
    "bytes": "12345",
    "sha256": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
  }]
}
```

For `upload_from_device`, `bytes` is initially `"0"` and `sha256` is empty; the upload's existing `nooir.files.ack.v1` receipt supplies the completed size and digest. Grant expiry is Unix milliseconds and is checked against a trusted device clock; untrusted time keeps the operation unavailable. Device capability `files.grants` is separate from `files.read` and `files.write`, which still authorize the actual whole-object transfer.

After a verified transfer commits locally (or the upload receives its exact whole-object receipt), firmware posts `nooir.file-grant-ack.v1` to `POST /api/v1/file-grants/{grantId}/ack` with `grantId`, `result: "completed"`, `resultCode: "ok"`, and the schema. The relay returns `{"schema":"nooir.file-grant-ack.v1","grantId":"…","state":"acknowledged"}`. The relay persists grants until this idempotent acknowledgement; lost acknowledgements replay the same immutable grant. Device downloads therefore treat an existing file with the exact signed size and digest as an already-completed retry. A transfer failure is left unacknowledged so the relay retries it; it never replaces existing data unless `overwrite: true` was explicitly granted.

The v1 transfer is not resumable or chunked. It reuses existing Sync v1 body limits and receipts; this contract adds no weaker verification or second file transport. An explicit Website/relay reply is still needed to confirm its account-session route and device queue support.

## Plugin Hub

The routes expose signed catalog metadata and queue bounded actions. They do not authorize arbitrary native code or create a second package manager. All mutation delegates to the existing verified inventory, `PluginHubActions`, package transaction, and rollback path.

### Inventory

`GET /api/v1/plugins?deviceId=<paired-device-id>` (Website user session) returns `nooir.plugin-inventory.v1`; each entry contains `id`, `version`, the exact signed `catalogSha256`, compatible device/firmware IDs, declared capabilities when present in the signed provider, and installed state queried from the paired device. The current provider has catalog digest and per-file hashes, but does not yet expose declared capabilities; Master/C3 must extend the existing signed view before remote enablement or event authorization. The relay must source installed state from the paired device, not infer it from catalog presence. Catalog entries retain their existing signature and provenance.

### Actions

`POST /api/v1/plugins/actions` accepts `nooir.plugin-action.request.v1`: a lowercase 32-hex `requestId`, plugin ID, exact `version` and `catalogSha256`, and one of `install`, `update`, `remove`, `enable`, or `disable`. The device compares that tuple to its current verified signed inventory before using existing `PluginHubActions` transactions. The relay binds the action to the authenticated account/device and returns `nooir.plugin-action.v1` with a lowercase 32-hex `actionId`, state `queued`, and the same digest binding. The device consumes actions from `GET /api/v1/plugins/actions/pending`, invokes the existing transaction, and acknowledges `completed` or `rejected` with a bounded result code. Requests are idempotent by `requestId`; replay with different content is rejected. The durable relay queue retains unacknowledged actions across reconnect and restart.

### Permission grants and events

`PUT /api/v1/plugins/permissions` accepts `nooir.plugin-permission.v1`: plugin ID, exact `version` and `catalogSha256`, and a subset of the signed provider's declared capabilities. Capability consent is explicit and bound using the existing `PluginEnableStore` catalog digest. For this version the only shared capabilities are `ReaderMetadataRead` and `ReaderProgressEventsV1`; unknown capabilities fail closed. Disabling or removing a plugin revokes its grants.

`POST /api/v1/plugins/events` accepts `nooir.plugin-event.v1`, bound to plugin ID, package digest, device, and the matching permission grant. The initial event is `reader.progress.v1` with the existing validated `bookId`, `currentPage`, and `totalPages` fields. `GET /api/v1/plugins/events` is Website-user authenticated and returns events only for paired devices. Event replay is idempotent by a lowercase 32-hex `eventId`. No arbitrary callback, script URL, or firmware-code execution is part of this contract.

## Acceptance and ownership

- Website owns its user-session routes and relay persistence; firmware owns device-side grant/action consumption and routes through existing verifiers and transactions. Master owns any shared `SyncV1Https` or Plugin Hub model changes; C3 remains owner of shared settings/application behavior.
- The firmware candidate uses the already accepted Sync v1 pairing/session and whole-object routes. Website must add the durable grant queue and idempotent grant acknowledgement above; its current development fixture does not yet provide these routes.
- The current authenticated Plugin Hub provider exposes catalog and file digests but not declared capabilities in its verified view. Master/C3 must extend that existing signed-provider view before firmware can safely authorize remote enablement or event callbacks; this workstream will not add a competing package catalog or permission model.
- Website must confirm the account-session/device-pairing mechanism, account/device revocation behavior, route ownership, and the exact path normalization/size limits before production activation. The current Website loopback fixture is development-only and is not production trust evidence.
- Firmware tests must cover unpaired/mismatched devices, replay, digest mismatch, unsafe paths, overwrite denial, atomic replacement, rollback, cancellation, revocation, package replacement after consent, and event permission rejection. Website must test equivalent relay authorization and persistence cases.
- Until both sides accept the contract and those tests pass, hosted path operations remain disabled/manual handoff; Plugin Hub actions/events remain disabled. This is a contract checkpoint, not production activation.
