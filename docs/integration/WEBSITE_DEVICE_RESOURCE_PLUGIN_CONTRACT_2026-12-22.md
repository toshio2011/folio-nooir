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

`GET /api/v1/file-grants/pending` uses the device bearer and returns only grants for that authenticated device. The device validates the grant schema, operation, path, filename, explicit overwrite choice, size and digest before opening or promoting any destination. It then uses the existing authenticated file endpoint and whole-object integrity checks. A grant is consumed only after the verified atomic local commit; a failure returns a bounded failure receipt and preserves prior data. Relay expiry and single-use checks are authoritative; firmware must not infer trust from an `expiresAt` string.

The v1 transfer is not resumable or chunked. It reuses existing Sync v1 body limits and receipts; this contract adds no weaker verification or second file transport. An explicit Website/relay reply is still needed to confirm its account-session route and device queue support.

## Plugin Hub

The routes expose signed catalog metadata and queue bounded actions. They do not authorize arbitrary native code or create a second package manager. All mutation delegates to the existing verified inventory, `PluginHubActions`, package transaction, and rollback path.

### Inventory

`GET /api/v1/plugins?deviceId=<paired-device-id>` (Website user session) returns `nooir.plugin-inventory.v1`; each entry contains `id`, `name`, `version`, `packageSha256`, compatible device/firmware IDs, `declaredCapabilities`, `installedVersion`, and `enabled`. The relay must source installed state from the paired device, not infer it from catalog presence. Catalog entries must retain their existing signature and provenance.

### Actions

`POST /api/v1/plugins/actions` accepts `nooir.plugin-action.request.v1`: a lowercase 32-hex `requestId`, plugin ID, exact `packageSha256`, and one of `install`, `update`, `remove`, `enable`, or `disable`. The relay binds the action to the authenticated account/device and returns `nooir.plugin-action.v1` with a lowercase 32-hex `actionId`, state `queued`, and the bound digest. The device consumes actions from `GET /api/v1/plugins/actions/pending`, invokes the existing transaction, and acknowledges `completed`, `rejected`, or `failed` with a bounded result code. Requests are idempotent by `requestId`; replay with different content is rejected.

### Permission grants and events

`PUT /api/v1/plugins/permissions` accepts `nooir.plugin-permission.v1`: plugin ID, exact package digest, and a subset of the package's signed declared capabilities. Capability consent is explicit and digest-bound. For this version the only shared capabilities are `ReaderMetadataRead` and `ReaderProgressEventsV1`; unknown capabilities fail closed. Disabling or removing a plugin revokes its grants.

`POST /api/v1/plugins/events` accepts `nooir.plugin-event.v1`, bound to plugin ID, package digest, device, and the matching permission grant. The initial event is `reader.progress.v1` with the existing validated `bookId`, `currentPage`, and `totalPages` fields. `GET /api/v1/plugins/events` is Website-user authenticated and returns events only for paired devices. Event replay is idempotent by a lowercase 32-hex `eventId`. No arbitrary callback, script URL, or firmware-code execution is part of this contract.

## Acceptance and ownership

- Website owns its user-session routes and relay persistence; firmware owns device-side grant/action consumption and routes through existing verifiers and transactions. Master owns any shared `SyncV1Https` or Plugin Hub model changes; C3 remains owner of shared settings/application behavior.
- Website must confirm the account-session/device-pairing mechanism, account/device revocation behavior, route ownership, and the exact path normalization/size limits before production activation. The current Website loopback fixture is development-only and is not production trust evidence.
- Firmware tests must cover unpaired/mismatched devices, replay, digest mismatch, unsafe paths, overwrite denial, atomic replacement, rollback, cancellation, revocation, package replacement after consent, and event permission rejection. Website must test equivalent relay authorization and persistence cases.
- Until both sides accept the contract and those tests pass, hosted path operations remain disabled/manual handoff; Plugin Hub actions/events remain disabled. This is a contract checkpoint, not production activation.
