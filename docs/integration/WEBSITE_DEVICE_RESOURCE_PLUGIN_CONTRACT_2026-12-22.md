# Website device, resource, and Plugin Hub contract

Status: **shared contract proposal, awaiting Website/Master acceptance**. This contract names the production routes so Website and firmware can work in parallel. It does not enable live device actions or change the existing authentication boundary.

## Device identity, hardware capability, and relay trust

The signed pairing identity keeps the existing six fields: `family` is the literal `folio-nooir`; `deviceId` is the unique per-unit identity (not a model name); `model` is the canonical product code; `boardRevision`, `buildId`, and `firmwareVersion` identify the exact hardware/software tuple. Canonical `model` values should reuse the existing resource and OTA product codes: `x3`, `x4`, `x4-pro`, `x4-classic`, and `picco`. Website must bind a pairing and every grant/action to the exact opaque per-unit `deviceId` and should display the canonical model as product metadata. A model code is not authorization and must not be accepted as a substitute for the unique device identity.

Hardware capabilities are a separate, firmware-profile-owned fact set, not relay permissions. Current source profiles are:

| Model | MCU | PSRAM | Native fonts | Buttons | Touch | Tilt | Function switch |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `x3` | ESP32-C3 | No | No | Yes | No | No | No |
| `x4` | ESP32-C3 | No | No | Yes | No | No | No |
| `x4-pro` | ESP32-S3 | Yes | Yes | Yes | Yes | No | No |
| `x4-classic` | ESP32-S3 | Yes | Yes | Yes | No | No | No |
| `picco` | ESP32-S3 | Yes | Yes | Yes | Yes | Yes | Yes |

This table is sourced from `src/util/NooirDeviceProfile.h`; it describes compiled software profiles, not physical acceptance. The existing pairing `authorization.capabilities` values (`sync.push`, `files.read`, `files.write`, `files.grants`, `plugins.actions`, and `sync.pull`) are scoped relay operations and must never be inferred from touch, storage, font, tilt, or other hardware traits. No new wire capability field is proposed here. If Website needs a device-card capability payload, agree on a read-only profile descriptor separately; it must not grant operations. Firmware trust continues to require the owner-provisioned exact HTTPS origin and trust anchor, plus the device proof signature over the exact pairing identity. Unknown model codes or identity mismatch fail closed.

## Security boundary

- Website owns browser authentication, same-origin session/CSRF enforcement, and user-to-device authorization. The routes below use the Website's existing authenticated session; they do not add a second login or let browser JavaScript call a device directly. The Website deployment owns its canonical same-origin API host.
- The relay owns device pairing records, grant/action/event persistence, and revocation checks. Firmware owns the device-side HTTPS client and obtains `deviceId` from its authenticated `SyncV1Https::Session`, never from user input. The provisioned exact HTTPS host/origin and trust anchor remain firmware-profile-owned; production requires the owner-approved host and key to be provisioned.
- Firmware continues to use its provisioned, allowlisted HTTPS `SyncV1Https::Session`. The browser never receives the device's Sync v1 bearer, signing key, or TLS client material.
- Relay routes reject unpaired accounts, mismatched devices, expired/replayed grants, unsupported operation scopes, and requests whose digest or size disagrees with the signed/verified object.
- Do not proxy these actions through legacy unauthenticated `CrossPointWebServer` routes. TLS verification, origin allowlists, and the existing file integrity receipt stay enabled.

## File ID and destination negotiation

The existing whole-object `GET/PUT /api/v1/files?id=<opaque-file-id>` remains the transfer path. The new grant binds that object ID to one device-local destination and explicit overwrite consent.

### Website to relay

`POST /api/v1/file-grants` (Website user session; relay checks account/device pairing)

```json
{
  "schema": "nooir.file-grant.request.v1",
  "requestId": "0123456789abcdef0123456789abcdef",
  "deviceId": "paired-device-id",
  "operation": "download_to_device",
  "fileId": "opaque-id-issued-by-relay",
  "path": "/Books/Example",
  "filename": "example.epub",
  "overwrite": false
}
```

The request is at most 1024 bytes. `requestId` is a lowercase 32-hex idempotency key. Repeating an identical request returns the same grant (201 for creation, 200 for an identical retry); reusing it with changed fields returns 409. `operation` is `download_to_device` or `upload_from_device`. Upload grants bind a relay-issued `fileId` to the source path and filename. The response is `nooir.file-grant.v1` with `grantId`, `fileId`, exact `deviceId`, `operation`, normalized `path`, `filename`, `overwrite`, `expiresAt`, and—when known—`bytes` and lowercase SHA-256. `expiresAt` is a JSON integer (not a quoted string), Unix epoch milliseconds, positive and representable as an unsigned 64-bit value; the same representation is used by device pending responses. It must be emitted without truncation or conversion to seconds. The relay records a one-use grant bound to the authenticated account/device pair. It must reject absolute host paths, traversal, empty path components, control characters, and filename path separators. The target's existing storage resolver remains the final path authority.

### Device consumption

`GET /api/v1/file-grants/pending` requires the device's scoped `files.grants` capability and returns a bounded `nooir.file-grants.v1` envelope:

```json
{
  "schema": "nooir.file-grants.v1",
  "grants": [{
    "grantId": "0123456789abcdef0123456789abcdef",
    "deviceId": "paired-device-id",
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

For `upload_from_device`, `bytes` is exactly `"0"` and `sha256` is empty; the upload's existing `nooir.files.ack.v1` receipt supplies the completed size and digest. Every queued grant includes `deviceId`, and firmware rejects an item whose value differs from the authenticated session's device identity. Grant expiry is Unix milliseconds and is checked against a trusted device clock; untrusted time keeps the operation unavailable. Device capability `files.grants` is separate from `files.read` and `files.write`, which still authorize the actual whole-object transfer.

After a verified transfer commits locally (or the upload receives its exact whole-object receipt), firmware posts a body at most 512 bytes using `nooir.file-grant-ack.v1` to `POST /api/v1/file-grants/{grantId}/ack` with exactly `grantId`, `result: "completed"`, `resultCode: "ok"`, and `schema`. A 200 response is exactly `{"schema":"nooir.file-grant-ack.v1","grantId":"…","state":"acknowledged"}`. Repeating the same ack returns the same success; a mismatched ID/body returns 409. Firmware does not acknowledge a failed transfer: the relay leaves it pending and retries the same immutable grant until expiry or revocation. Device downloads treat an existing file with the exact signed size and digest as an already-completed retry. Existing data is replaced only when `overwrite: true` was explicitly granted.

Wire limits follow the pinned firmware policy: 4 grants per poll; pending response at most 8192 bytes; `deviceId` 1–32 ASCII identity bytes; grant ID 32 lowercase hex; file ID 1–64 ASCII alphanumeric/underscore/hyphen; path 1–255 UTF-8 bytes rooted at the SD card, beginning `/`, with no empty, `.` or `..` component, controls, or FAT-forbidden characters; filename at most 180 bytes and restricted to supported EPUB/TXT/XTC/XTCH/CBZ book names; transfer at most `UINT32_MAX` bytes. Grant lifetime is positive and no more than 24 hours. Download grants require exact nonzero decimal `bytes` and a lowercase 64-hex SHA-256. Upload grants start with bytes `"0"` and empty SHA-256; the existing whole-object receipt binds the actual upload bytes and digest. The v1 transfer is not resumable or chunked and reuses the existing Sync v1 whole-object transport and receipt.

Grant state is `pending`, `acknowledged`, `expired`, or `revoked`. Expiry/revocation removes it from the device pending queue; a device that is offline does not extend expiry. Either user account revocation or device-pair revocation makes new grant creation and polling unavailable. Website/relay must confirm its concrete session and storage backing before production enablement.

## Plugin Hub

The routes expose signed catalog metadata and queue bounded actions. They do not authorize arbitrary native code or create a second package manager. All mutation delegates to the existing verified inventory, `PluginHubActions`, package transaction, and rollback path.

### Inventory

`GET /api/v1/plugins?deviceId=<paired-device-id>` (Website user session) returns `nooir.plugin-inventory.v1`, at most 8192 bytes and 8 entries; each entry contains `id` (1–24 bytes), `version` (1–20 bytes), the exact signed `catalogSha256`, compatible device/firmware IDs, declared capabilities when present in the signed provider, and installed state queried from the paired device. The current provider has catalog digest and per-file hashes, but does not yet expose declared capabilities; C3 is assigned to extend this existing signed view, and remote enablement/event authorization remains closed until the accepted C3 work is consumed. The relay must source installed state from the paired device, not infer it from catalog presence. Catalog entries retain their existing signature and provenance.

### Actions

`POST /api/v1/plugins/actions` accepts a body no larger than 4096 bytes using `nooir.plugin-action.request.v1`: a lowercase 32-hex `requestId`, exact paired `deviceId`, plugin ID (existing 24-byte ID limit), exact version (existing 20-byte limit) and lowercase 64-hex `catalogSha256`, and one of `install`, `update`, `remove`, `enable`, or `disable`. The device compares that tuple to its current verified signed inventory before using existing `PluginHubActions` transactions. The relay binds the action to the authenticated account/device and returns `nooir.plugin-action.v1` with the exact queued receipt below (IDs, version, action and digest are echoed, not inferred by the client):

```json
{
  "schema": "nooir.plugin-action.v1",
  "actionId": "0123456789abcdef0123456789abcdef",
  "requestId": "fedcba9876543210fedcba9876543210",
  "deviceId": "paired-device-id",
  "pluginId": "reader-tools",
  "version": "1.2.3",
  "catalogSha256": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
  "action": "enable",
  "state": "queued",
  "expiresAt": 1797955200000
}
```

`expiresAt` uses the same unsigned JSON integer Unix-millisecond representation defined for file grants. A repeated identical `requestId` returns the same receipt and action ID; changed content returns 409 with the same error envelope used for other request validation errors, and no queued action is created. The device consumes a maximum of 4 actions in an at-most-8192-byte `GET /api/v1/plugins/actions/pending` response; each queued item carries the same bound fields as the receipt. It acknowledges through `POST /api/v1/plugins/actions/{actionId}/ack` using `nooir.plugin-action-ack.v1`, exact `actionId`, `deviceId`, `result` (`completed` or `rejected`) and a bounded lowercase result code; exact success response is `nooir.plugin-action-ack.v1` with the same `actionId` and `state: "acknowledged"`. Requests are idempotent by `requestId`; replay with different content returns 409. The durable relay queue retains unacknowledged actions across reconnect and restart. Action expiry is at most 24 hours; states are `queued`, `acknowledged`, `expired`, or `revoked`, with `GET /api/v1/plugins/actions/{actionId}` exposing owner-authorized status and the same immutable action identity fields plus current state.

### Permission grants and events

`PUT /api/v1/plugins/permissions` accepts a body no larger than 4096 bytes using `nooir.plugin-permission.v1`: exact `deviceId`, plugin ID, `version`, `catalogSha256`, and a subset of the signed provider's declared capabilities. This operation **replaces** the grant set for that exact device/plugin/version/digest; an empty capability array revokes all grants. Capability consent is explicit and bound using the existing `PluginEnableStore` catalog digest. For this version the only shared capabilities are `ReaderMetadataRead` and `ReaderProgressEventsV1`; unknown capabilities fail closed. Disabling/removing a plugin, digest/version replacement, unpairing the device, or revoking the user account invalidates its grants.

`POST /api/v1/plugins/events` accepts a `nooir.plugin-event.v1` JSON body at most 4096 bytes, bound to exact `deviceId`, plugin ID, version, package/catalog digest, and matching permission grant. `eventId` is a lowercase 32-hex idempotency key. The initial event is `reader.progress.v1` with the existing validated `bookId` (1–64 lowercase hex/hyphen bytes), `currentPage`, and `totalPages`; numeric values are 32-bit unsigned, `totalPages` is nonzero and `currentPage <= totalPages`. A successful response is `nooir.plugin-event-ack.v1` with the identical eventId and `state: "accepted"`; retry with the same body returns the same ack, while reuse with changed body returns 409. The relay retains accepted events for 7 days or 1000 per device, whichever limit is reached first.

`GET /api/v1/plugins/events?deviceId=<paired-device-id>&after=<opaque-cursor>&limit=20` is Website-user authenticated and returns events only for paired devices. `limit` is 1–20; response is at most 8192 bytes and includes a next cursor. The client advances only after processing the full page; replaying a cursor is safe. No arbitrary callback, script URL, or firmware-code execution is part of this contract.

## Acceptance and ownership

- Website owns its user-session routes and relay persistence; firmware owns device-side grant/action consumption and routes through existing verifiers and transactions. Master owns any shared `SyncV1Https` or Plugin Hub model changes; C3 remains owner of shared settings/application behavior.
- The firmware candidate uses the already accepted Sync v1 pairing/session and whole-object routes. Website must add the durable grant queue and idempotent grant acknowledgement above; its current development fixture does not yet provide these routes.
- The current authenticated Plugin Hub provider exposes catalog and file digests but not declared capabilities in its verified view. Master/C3 must extend that existing signed-provider view before firmware can safely authorize remote enablement or event callbacks; this workstream will not add a competing package catalog or permission model.
- Website/Master must confirm that these concrete route/schema/limit decisions match the Website's existing account session and relay deployment. Website owns same-origin user session and CSRF checks; relay owns account-device pairing/revocation and durable queues; firmware trusts only its owner-provisioned exact origin/key and device bearer. The current Website loopback fixture is development-only and is not production trust evidence.
- Firmware tests must cover unpaired/mismatched devices, replay, digest mismatch, unsafe paths, overwrite denial, atomic replacement, rollback, cancellation, revocation, package replacement after consent, and event permission rejection. Website must test equivalent relay authorization and persistence cases.
- Until both sides accept the contract and those tests pass, hosted path operations remain disabled/manual handoff; Plugin Hub actions/events remain disabled. This is a contract checkpoint, not production activation.
