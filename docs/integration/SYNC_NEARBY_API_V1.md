# Folio Nooir Sync and Nearby contract v1 (implementation proposal)

This contract is a bounded firmware-side API model. It does not enable network access or replace the 1.6.8 manual-handoff policy. HTTP pairing, Sync and file routes remain inactive until owner-approved identity, authenticated transport, CA maintenance and Website acceptance gates pass.

## Routes

The proposed shared route names are the existing Website device contract: `/.well-known/folio-nooir/device-v1`, `/api/v1/pair/challenges`, `/api/v1/pair/sessions`, `/api/v1/device`, `/api/v1/capabilities`, `/api/v1/files`, `GET /api/v1/sync/snapshot?cursor=<uint64>`, and `POST /api/v1/sync/changes`. Discovery returns protocol version and supported capabilities. A paired request is bound to the authenticated device identity; a caller-supplied device ID is never proof of identity.

## Bounded change contract

Version 1 batches contain a stable 128-bit `requestId`, opaque stable `deviceId`, `sinceCursor`, and 1–16 changes. Each change has a stable 128-bit `operationId`, entity kind, mutation, stable entity ID, base entity revision and SHA-256 digest of its canonical payload. The firmware persists the exact batch before send; retries reuse identical request and operation IDs and bytes. The server durably binds a request ID to the canonical request digest: identical replay returns the original result, while reuse with different content is rejected. Operation IDs are independently idempotent with the same-content rule.

Acknowledgments contain one result for every submitted operation, no unknown or duplicate IDs, and a cursor no lower than `sinceCursor`. A client persists each applied/rejected/conflict result before dropping that outbox operation; it advances its incoming cursor only after the corresponding incoming changes are durably applied. Partial batch success is explicit and does not discard pending operations.

## Entity and conflict policy

- Progress: stale base returns both current remote and submitted local state. The client retains the conflict for explicit resolution; no last-writer overwrite.
- Annotation: stale-base edits preserve both versions with source/revision metadata until reviewed.
- Folder membership: add/remove are revisioned operations; removals are tombstones so offline devices cannot resurrect deleted memberships.
- Reading statistics: immutable session events keyed by a stable session ID; duplicate session IDs are acknowledged as replay and never counted twice.

The C++ contract caps each batch at 16 operations and uses fixed arrays. Payload bytes are digested and streamed by the storage/network adapter; the model does not allocate or retain arbitrary payloads. Incoming pages must be bounded independently. Server-side idempotency records and tombstones require durable retention sufficient for supported offline intervals; expiration behavior must be negotiated before live sync.

## Acceptance gates

Website must implement the same envelope, route version, durable idempotency, cursor and conflict semantics. Device adapters must persist outbox-before-send, apply-before-cursor, recover torn writes, and preserve conflicts. The v1 model is not authorization to enable unauthenticated HTTP/WebSocket or remote file access. Pairing/session algorithm, key custody and rotation, trust revocation, server retention, and transport profile require owner approval. 1.6.8 manual handoff remains in force meanwhile.
