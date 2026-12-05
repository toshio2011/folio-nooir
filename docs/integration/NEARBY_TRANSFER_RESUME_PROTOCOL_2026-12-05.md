# Nearby resumable book transfer protocol

This note documents the optional resume extension to Nooir's bounded Nearby
book transfer protocol. It does not change the packet version or the five
supported reading formats.

## Compatibility negotiation

The existing Offer payload remains unchanged. A capable sender sets bit 15 of
the requested chunk-size field and places the complete file's IEEE CRC-32 in
the packet sequence field. The low 15 bits retain the requested chunk size.
Older receivers clamp the marked value to their supported chunk size and
ignore the sequence field, so they continue to return the existing two-byte
Accept. A capable receiver only sends the extended Accept when both the
capability bit and a nonzero file CRC are present. A new sender accepts either
form.

The extended Accept is 14 bytes, little-endian:

| Offset | Size | Meaning |
| ---: | ---: | --- |
| 0 | 2 | Negotiated chunk size |
| 2 | 8 | Resume offset in bytes |
| 10 | 4 | IEEE CRC-32 of bytes `[0, offset)` |

An offset must be chunk-aligned or equal to the complete file size. Offset zero
uses CRC zero. The existing Data sequence number starts at `offset / chunk`.

## Durable resume state

The receiver stages the book beside its destination as
`<name>.nearby.tmp` and records a bounded, versioned `.nearby.resume` sidecar.
The sidecar includes the file name, full size, full-file CRC, committed byte
count, chunk size, prefix CRC, and a CRC-32 over the sidecar bytes. The receiver
syncs staged data before replacing the checkpoint. It checkpoints every 32
accepted chunks and again when an interrupted receive exits cleanly. It keeps
at most one 1 KiB transfer buffer in memory.

Resume is offered only after the sidecar, exact staged-file length, file name,
full-file size and CRC, chunk size, and recomputed staged-prefix CRC all match.
The sender also recomputes the source prefix CRC before seeking to the accepted
offset. Any mismatch falls back to a fresh transfer on the next offer. Final
size and CRC are still checked before the staged file is renamed into the
library. Existing destinations are never overwritten; the user must choose a
keep-both name or decline the transfer.

An abrupt power loss between checkpoint writes can leave extra bytes after the
last committed offset. Since this firmware does not truncate a staged file in
place, that checkpoint is rejected and the next transfer restarts from zero.
Graceful timeout, cancel, or leaving the transfer screen syncs and records the
current offset for retry.

The CRC values detect accidental mismatch and corruption; they do not
authenticate a peer or replace the existing sender approval prompt.
