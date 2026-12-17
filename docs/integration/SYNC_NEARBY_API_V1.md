# Folio Nooir Sync and Nearby contract v1 (implementation proposal)

This contract is a bounded firmware-side API model. It does not enable network access or replace the 1.6.8 manual-handoff policy. HTTP pairing, Sync and file routes remain inactive until owner-approved identity, authenticated transport, CA maintenance and Website acceptance gates pass.

## Routes

The proposed shared route names are the existing Website device contract: `/.well-known/folio-nooir/device-v1`, `/api/v1/pair/challenges`, `/api/v1/pair/sessions`, `/api/v1/device`, `/api/v1/capabilities`, `/api/v1/files`, `GET /api/v1/sync/snapshot?cursor=<uint64>`, and `POST /api/v1/sync/changes`. Discovery returns protocol version and supported capabilities. A paired request is bound to the authenticated device identity; a caller-supplied device ID is never proof of identity.

## Bounded change contract

Version 1 batches contain a stable 128-bit `requestId`, opaque stable `deviceId`, `sinceCursor`, and 1–16 changes. Each change has a stable 128-bit `operationId`, entity kind (`progress`, `annotation`, `folder`, `reading_session`), mutation (`upsert`, `tombstone`, `append`), stable entity ID, base entity revision and SHA-256 digest of its canonical payload. The firmware persists the exact batch before send; retries reuse identical request and operation IDs and bytes. The server durably binds a request ID to the SHA-256 of the exact UTF-8 HTTP body bytes: identical-byte replay returns the original result, while reuse with different content is rejected. Operation IDs are independently idempotent with the same-content rule.

Acknowledgments contain one result for every submitted operation, no unknown or duplicate IDs, and a cursor no lower than `sinceCursor`. A client persists each applied/rejected/conflict result before dropping that outbox operation; it advances its incoming cursor only after the corresponding incoming changes are durably applied. Partial batch success is explicit and does not discard pending operations.

## Entity and conflict policy

- Progress: stale base returns both current remote and submitted local state. The client retains the conflict for explicit resolution; no last-writer overwrite.
- Annotation: stale-base edits preserve both versions with source/revision metadata until reviewed.
- Folder membership: add/remove are revisioned operations; removals are tombstones so offline devices cannot resurrect deleted memberships.
- Reading statistics: immutable session events keyed by a stable session ID; duplicate session IDs are acknowledged as replay and never counted twice.

The C++ contract caps each batch at 16 operations and uses fixed arrays. Payload bytes are digested and streamed by the storage/network adapter; the model does not allocate or retain arbitrary payloads. Incoming pages must be bounded independently. Server-side idempotency records and tombstones require durable retention sufficient for supported offline intervals; expiration behavior must be negotiated before live sync.

## Acceptance gates

Website must implement the same envelope, route version, durable idempotency, cursor and conflict semantics. Device adapters must persist outbox-before-send, apply-before-cursor, recover torn writes, and preserve conflicts. The v1 model is not authorization to enable unauthenticated HTTP/WebSocket or remote file access. Pairing/session algorithm, key custody and rotation, trust revocation, server retention, and transport profile require owner approval. 1.6.8 manual handoff remains in force meanwhile.


## JSON wire representation (v1)

All request/response bodies are UTF-8 JSON with media type `application/vnd.nooir.sync.v1+json`. Version is explicit in `schema`; unknown schema versions fail closed. Cursor and revision values are unsigned decimal strings (not JSON numbers) to avoid JavaScript precision loss. `requestId` and `operationId` are exactly 32 lowercase hexadecimal characters (128-bit IDs); SHA-256 values are exactly 64 lowercase hexadecimal characters. Payload object hashes use RFC 8785 canonical JSON (UTF-8, no duplicate object keys, finite integers only in v1); the outer request replay digest is SHA-256 of the exact UTF-8 HTTP body bytes. A retry MUST resend those exact bytes.

`POST /api/v1/sync/changes` request:

```json
{
  "schema": "nooir.sync.changes.v1",
  "requestId": "0123456789abcdef0123456789abcdef",
  "deviceId": "opaque-paired-device-id",
  "sinceCursor": "1842",
  "changes": [
    {
      "operationId": "fedcba9876543210fedcba9876543210",
      "entity": "annotation",
      "mutation": "upsert",
      "entityId": "book-id:annotation-id",
      "baseRevision": "7",
      "payloadSha256": "0000000000000000000000000000000000000000000000000000000000000000",
      "payload": { "bookId": "book-id", "text": "bounded annotation fields are entity-versioned" }
    }
  ]
}
```

The example digest is illustrative and must be computed over the canonical `payload` object. `entityId` is at most 64 ASCII bytes and `deviceId` at most 32 ASCII bytes; both use only `[A-Za-z0-9._:-]`. `baseRevision` is a required unsigned decimal string (`"0"` means the entity does not yet exist). The whole request body is at most 64 KiB, with each payload at most 8 KiB, parsed incrementally without retaining the complete batch body. Required keys are exact; malformed, duplicate, missing, or unknown top-level/operation keys are rejected for v1. The server derives the authenticated identity from the paired session and verifies that it matches `deviceId`; the field alone never authenticates a caller. Each request has 1–16 operations and a bounded encoded body no larger than 64 KiB. Each payload is bounded to 8 KiB; large files use the separate authenticated file-transfer contract.

Response:

```json
{
  "schema": "nooir.sync.ack.v1",
  "requestId": "0123456789abcdef0123456789abcdef",
  "requestSha256": "1111111111111111111111111111111111111111111111111111111111111111",
  "cursor": "1845",
  "results": [
    { "operationId": "fedcba9876543210fedcba9876543210", "status": "conflict", "entityRevision": "8" }
  ]
}
```

There is exactly one result per submitted operation in request order. `status` is `applied`, `replayed`, `conflict`, or `rejected`; conflict/rejected responses include a stable `code` and may include the bounded current revision. The response cursor cannot be lower than `sinceCursor`. The client persists each result before deleting or parking an outbox operation.

`GET /api/v1/sync/snapshot?cursor=<decimal>&limit=1..16` returns `{ "schema":"nooir.sync.snapshot.v1", "fromCursor":"1842", "cursor":"1845", "hasMore":false, "changes":[...] }`. Each change has a monotonically increasing decimal `sequence`, stable `entity`, `mutation`, `entityId`, `entityRevision`, and payload plus its SHA-256. The client applies the whole bounded page durably before advancing its local cursor. Re-reading the same cursor is safe. A server must retain tombstones and deduplication records through the negotiated offline-retention window; if that window expires, it requires a fresh snapshot rather than silently dropping conflicts.

Nearby and HTTP Sync use the same JSON schemas and entity semantics; the authenticated channel/session wrapper is transport-specific. Device persistence remains outbox-before-send and apply-before-cursor, with CRC/versioned crash-safe local records. No live route is enabled by this contract alone.


## Firmware correlation check

The fixed-size C++ SyncContract model binds every acknowledgment to the originating request ID and the SHA-256 of the exact serialized request body. The serializer/network adapter must compute and persist that digest before send; a retry must keep the same ID and bytes. A mismatched request ID or digest is rejected before cursor or operation results are consumed. This is correlation/idempotency validation, not transport authentication; paired-session authentication and verified HTTPS remain separate required gates.

## Device journal and HTTPS adapter

`SyncV1Outbox::Journal` uses the existing CRC and atomic rotation in `SyncFiles` to hold one serialized in-flight batch. The caller supplies canonical entity payloads from the source queue. The journal keeps the original body, operation identities and validated reply until the source has durably consumed every outcome. The same enrolled audience and device identity must be used to read, send or retire a batch. Export can stream the exact request for conflict review. The adapter never advances the incoming snapshot cursor.

`SyncV1Https::sendChanges` streams the journal over CA-verified HTTPS with an already-enrolled relay origin and bearer session. Redirects are disabled. It checks the v1 response media type and passes the bounded response to the journal for exact request correlation. These components require a compatible live relay and source-queue integration before being exposed as a device workflow. The Website PR #4 loopback fixture at `cca76a2c016eeff032c95500ae45dd486293cb46` still returns an aggregate response and does not yet interoperate with this adapter.
