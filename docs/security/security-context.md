# Security context

The environment the device is designed for, and the assumptions its security rests on.
The [threat model](threat-model.md) and later security guidelines build on this page.
It plays the role of the product security context in ISA/IEC 62443-4-1 (practice 2,
requirement SR-1).

The device is fictional and educational (see the [product concept](../product-concept.md)).
This page describes design intent, not a deployed or certified product.

## Deployment

- The device is installed at a distribution-feeder bay of a substation and sits on the
  substation LAN, behind a station firewall. It is never exposed directly to the
  internet.
- It has two network interfaces with separate rules:
  - **management:** engineering and security administration (configuration, users and
    roles, updates, audit retrieval);
  - **SCADA and telemetry:** measurements, events and device health sent to the station
    or control-centre system.
- It has three ports on its front panel for people at the cabinet: an **RS-232** port and a
  **USB Type-B** service port, which lead to the same management service as the network,
  and a **USB port for a storage stick**.
- Remote access from outside the substation, if the operator allows it at all, ends at
  the operator's own remote-access service, never at the device.
- Internally the device has a **measurement node** (real-time acquisition) and an
  **application processor** (Linux, the monitoring service and the platform services),
  joined by an **internal link**. Whether these are two chips or two cores of one
  system-on-chip is left open; the threat model notes where the difference matters.

## Physical security assumed

- The device is in a locked substation cabinet. Physical access is possible for an
  insider or an intruder, so it is a threat to defend against, not something assumed
  away.
- Debug ports are locked in production, and opening the enclosure is detected and
  recorded.
- The front ports are reached without opening the enclosure, so using them is not detected
  as tampering. They give no trust for being local: the same login applies.
- Measurement inputs come from instrument transformers through wiring inside the
  cabinet.

## What the environment provides

- A **time source** for timestamps of events and audit records.
- A **certificate authority** that issues operator and device certificates.
- A **collector for security events** (the device forwards its audit and security
  events there).
- Network segmentation and the station firewall rules.
- Accounts for people are managed by the operator's processes: who joins, changes role
  or leaves.
- Safekeeping of the password of each device's emergency account: kept sealed, with a
  record of who opened it.
- Safekeeping of each device's code for its whole life, apart from the emergency password,
  with a record of who took it. It is needed for commissioning and for a reset
  ([ADR 0008](../adr/0008-commission-through-the-service-port.md)).
- A certificate for the installer, issued before the visit.
- Control of what is plugged into the front ports: which laptops and USB sticks are
  allowed, how they are checked for malware, and what happens to a lost stick.
- Safekeeping of the approved configuration of each device, and the decision who may sign
  a new one.
- No permanent connection, modem or network converter on the front ports.

## What the device does not do

- It runs no downloadable scripts, plugins or user programs.
- It runs nothing from a USB stick and never starts from one.
- It has no wireless interface.
- It does not issue protection or control commands: it measures, detects, records and
  reports. It never trips a breaker.
- It is not directly reachable from the internet and offers no cloud connection.

## Essential functions

The device's essential functions are measuring the feeder, detecting and recording
events, and signalling its own health. Security features must not stop them, and when
normal operation cannot be kept the device enters its defined fail state. Both are
described in the [product concept](../product-concept.md#essential-functions-and-fail-state).

## Security level target

The target is security capability level 2 (SL-C 2) of ISA/IEC 62443-4-2, with selected
level 3 enhancements where the hardware supports them. In plain terms, level 2 is
meant to hold against a deliberate attacker who has ordinary tools, little funding and
general IT knowledge; level 3 against one with advanced tools, some funding and
knowledge specific to industrial control systems. This is a design target, not a claim
of conformance or certification. The
[62443-4-2 requirements list](62443-4-2-mapping.md) shows how each requirement is designed
to be met and what is built so far.
