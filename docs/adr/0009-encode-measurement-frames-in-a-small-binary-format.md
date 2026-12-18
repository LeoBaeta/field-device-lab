# ADR 0009: Encode measurement frames in a small binary format

Status: accepted

Date: 2026-12-18

## Context

The measurement node sends measurement frames to the application processor over the
internal link (I-12). On some hardware that link is a bus between two chips; on other
hardware it is shared memory between two cores. The frame exists as a C++ type, but
nothing says yet what it looks like as bytes.

The constraints:

- The bytes come from outside the application. A faulty or tampered node may send anything
  (T-01, T-04), so the code that reads them has to be small and easy to review, test and
  fuzz.
- The measurement node may be a microcontroller, so encoding must be cheap and must not
  need a large library.
- ADR 0003 requires an absent value to be really absent, not zero or NaN.
- The same frame must always give the same bytes, so that tests and recordings can be
  compared.

## Decision

A measurement frame travels as **one message in the binary format below**. The core library
gets a function that decodes a message and one that encodes a frame.

### Message, version 1

Integers are little-endian. Fields follow each other without padding.

| Field | Bytes | Meaning |
|---|---|---|
| version | 1 | 1 |
| source length | 1 | n, from 0 to 128 |
| source | n | source ID, one byte per character |
| session length | 1 | m, from 0 to 128 |
| session | m | session ID, one byte per character |
| sequence | 8 | unsigned |
| measurement time | 8 | signed (two's complement), nanoseconds since the start of the session |
| measurements | 3 or 11 each | seven, in this order: phase A voltage, phase A current, phase B voltage, phase B current, phase C voltage, phase C current, frequency |

Each measurement:

| Field | Bytes | Meaning |
|---|---|---|
| usability | 1 | 0 good, 1 questionable, 2 invalid, 3 unavailable |
| reasons | 2 | one bit per reason, see below |
| value | 8, or absent | IEEE 754 double in the unit of ADR 0004; absent exactly when usability is 3 |

| Bit | Reason | Bit | Reason |
|---|---|---|---|
| 0 | out of physical range | 5 | substituted |
| 1 | sensor fault | 6 | source stale |
| 2 | calculation failed | 7 | configuration error |
| 3 | insufficient samples | 8 | overflow |
| 4 | estimated | 9 | unknown |

Bits 10 to 15 are 0. A message has at most 352 bytes.

These numbers belong to the format. The code maps them to the C++ enumerations
explicitly, so that changing an enumeration cannot change the format unnoticed.

### Rules for decoding

- The decoder gets exactly one complete message, in memory that the sender can no longer
  change. Data in shared memory is copied first; otherwise the other core could change a
  length after it was checked.
- It accepts the whole message or none of it. It rejects: a message that ends too early,
  an unknown version, an identifier longer than 128 bytes, an unknown usability, a reason
  bit that is not defined, and bytes left over at the end. It names the first problem it
  meets and never repairs one.
- It checks the **structure** only. The caller then runs the existing validation, which
  checks identifier characters, number ranges, NaN, negative time and whether the reasons
  fit the usability. A decoded frame is not trusted until it has passed.
- A frame has exactly one encoding: decoding an accepted message and encoding it again
  gives the same bytes.

### Versions

Any change to the format, even an added field or reason, gets a new version number. A
decoder rejects versions it does not know. Both ends ship in the same update package, so
they change together.

### Example

Source `lab/f1`, session `s1`, sequence 3, 60 ms, 96 bytes in total:

```text
01                                  version 1
06 6c 61 62 2f 66 31                source "lab/f1"
02 73 31                            session "s1"
03 00 00 00 00 00 00 00             sequence 3
00 87 93 03 00 00 00 00             60 000 000 ns
00 00 00 9a 99 99 99 99 99 50 40    A voltage  good, 66.4 V
00 00 00 00 00 00 00 00 00 08 40    A current  good, 3.0 A
01 10 00 00 00 00 00 00 00 4d 40    B voltage  questionable, estimated, 58.0 V
03 02 00                            B current  unavailable, sensor fault
00 00 00 9a 99 99 99 99 99 50 40    C voltage  good, 66.4 V
00 00 00 00 00 00 00 00 00 08 40    C current  good, 3.0 A
00 00 00 00 00 00 00 00 00 4e 40    frequency  good, 60.0 Hz
```

## Security review

- **Threats:** works against T-04: malformed messages are rejected before the validation
  sees them. It does not answer T-01: anyone who can write to the link can send a correct
  message with false values. It creates no new threat, but it adds the first code that
  parses bytes from outside, which is where T-04 would be exploited.
- **Interfaces and boundaries:** I-12, across B-04. No new interface, and `grid-monitor`
  does not use the decoder.
- **Requirements:** provides the decoder that CR 3.5 lists as missing. Its fuzzing is still
  to be done. CR 3.1 and CR 1.14 (authenticated frames) are not affected. Settles no Open
  point.
- **Privileges and secrets:** none. The format carries no secret and the decoder needs no
  rights.
- **When it fails:** a bad message gives an error and no frame, and the decoder keeps no
  state, so the next message is not affected. What the device does after repeated errors is
  decided with the link. Work and memory per message are limited by the 352 bytes.
- **Still open:** everything below the message on the link, see "Deferred decisions".
- **Documents updated:** the interface inventory and the requirements list, in the change
  that adds the decoder. Threat model: T-04 changes when the decoder has been fuzzed.

Reviewed by: Claude (AI assistant), which also drafted this record, 2026-12-18.
Independent of the author: no. Accepted by the maintainer, 2026-12-18.

## Consequences

### Benefits

- The reading code is small, in one place, and needs no dependency.
- Every limit is known in advance, so a receiver can use a fixed buffer.
- A value that is absent cannot be read by mistake: there are no bytes for it.
- One encoding per frame gives the tests and the fuzzer a strong check, beyond "it did not
  crash".

### Costs and constraints

- The format, its documentation and both ends have to be maintained here.
- There are no ready-made tools to look inside a message.
- Both ends must be updated together.
- The identifiers are repeated in every message: 49 of the 145 bytes of a v1 scenario
  frame. At 50 frames a second that is about 7 kB/s in total.
- The tests have to cover: the example above, each kind of rejection, a message cut at
  every possible length, the longest message, every quality state, and decoding followed
  by encoding.

## Alternatives considered

### Protocol Buffers, with nanopb on the node

Maintained, documented and made for adding fields later. Not chosen because it brings a
library and a code generator for one message type. It also ignores fields it does not know,
and the same content can be encoded in more than one way. It is the first candidate if the
two ends ever have to be updated separately, or if many message types are added.

### CBOR

A standard format (RFC 8949), and the JSON library in use can read it. Not chosen because
that library would enter the core, against ADR 0006, and because the code would still have
to check every name, type and count after the library has read them.

### JSON text

Readable without tools. Rejected because it is larger, expensive to produce on a
microcontroller, and turns every number into text and back.

### Copy the C++ structure as it is in memory

No code at all. Rejected because the layout depends on the compiler and the processor,
padding can leak old memory, and the frame contains strings, which are not stored inside
it.

### Fixed-size identifiers

Every field would have a fixed position, without lengths to check. Rejected because every
message would grow to the maximum size, and unused bytes would need rules of their own.

## Deferred decisions

- How a receiver finds where a message starts and ends, and the checksum on a physical bus.
- Authentication, and the checks for replayed or missing frames (T-01). They wrap the
  message and do not change it.
- Sending the identifiers once per session instead of in every message, if the link turns
  out to be too slow.
- What the device reports when messages are rejected repeatedly.

## References

- [ADR 0002](0002-source-session-sequence-identity.md),
  [ADR 0003](0003-protocol-neutral-measurement-quality.md) and
  [ADR 0004](0004-three-phase-measurements-and-units.md)
- [Threat model](../security/threat-model.md), T-01 and T-04
- [Interface inventory](../security/interfaces.md), I-12
- [62443-4-2 requirements list](../security/62443-4-2-mapping.md), CR 3.5
