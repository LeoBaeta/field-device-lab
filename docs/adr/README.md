# Architecture decision records

An architecture decision record (ADR) keeps one significant design decision together
with its reasons. Start a new one from the [template](template.md).

## When to write one

Write an ADR when a decision shapes the structure, the data, the security or the
behaviour of the device, has real alternatives, and would be expensive to change or
confusing to rediscover. It is discussed and accepted **before** the implementation.
Smaller choices belong in the code, a design note or a commit message.

## Security review

Every ADR from 0008 on has a security review, filled in before the record is accepted.
It asks what the decision changes in the [threat model](../security/threat-model.md), the
[interface inventory](../security/interfaces.md) and the
[62443-4-2 requirements list](../security/62443-4-2-mapping.md). A decision without any
security effect says so in one sentence, with the reason.

The record names who did the review and whether they are independent of the author. This
is a one-person project, so often they are not, and the record says that plainly. A
review by an AI assistant is named as such.

ADRs 0001 to 0007 were accepted before the threat model existed and have no such section.

## Status

| Status | Meaning |
|---|---|
| proposed | under discussion; not implemented |
| accepted | the current decision |
| rejected | considered and not adopted |
| deprecated | no longer recommended, without a replacement |
| superseded | replaced by a later ADR, which it links to |

An accepted ADR is history: when the decision changes, write a new one and mark the old
one superseded. Corrections that don't change the meaning are fine.

## Index

| ADR | Decision | Status |
|---|---|---|
| [0001](0001-time-semantics.md) | Separate measurement time from system-processing time | accepted |
| [0002](0002-source-session-sequence-identity.md) | Identify frames by source, session, and sequence | accepted |
| [0003](0003-protocol-neutral-measurement-quality.md) | Represent measurement usability and reasons explicitly | accepted |
| [0004](0004-three-phase-measurements-and-units.md) | Model fixed three-phase measurements in schema-defined units | accepted |
| [0005](0005-start-with-deterministic-host-cli.md) | Start with a deterministic finite host CLI | accepted |
| [0006](0006-use-strong-domain-types-and-thin-cli.md) | Use strong domain types and a thin CLI boundary | accepted |
| [0007](0007-use-conan-for-explicit-host-dependencies.md) | Use Conan for explicit host dependencies | accepted |
| [0008](0008-commission-through-the-service-port.md) | Commission through the USB service port with a device code | accepted |
| [0009](0009-encode-measurement-frames-in-a-small-binary-format.md) | Encode measurement frames in a small binary format | accepted |
| [0010](0010-build-target-software-with-yocto-wrynose.md) | Build the target software with Yocto 6.0 (Wrynose), 64-bit ARM first | accepted |
| [0011](0011-publish-the-sdk-as-a-release.md) | Give CI the target SDK through a GitHub release | proposed |
