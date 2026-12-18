# Interface inventory

Version 0.6, 2026-12-18. Every interface of the feeder-monitoring device: what crosses
it, which trust boundary it sits on, who may use it and how it is protected. It plays
the role of the interface list in ISA/IEC 62443-4-1 (practice 3, secure design,
requirement SD-1).

## 1. Scope and status

**What is listed.** The intended device, the same scope as the
[threat model](threat-model.md): its network interfaces, physical interfaces at the
cabinet and the internal interfaces between its parts. The environment it is designed
for is described in the [security context](security-context.md). Most interfaces are
not built yet. Listing them now fixes what the device exposes before it exists.

**How to read the IDs.** `I-xx` are interfaces. `E-xx` (elements), `B-xx` (trust
boundaries) and `T-xx` (threats) are the [threat model](threat-model.md)'s IDs. The
protections in each row are the mitigations of the threats it cites, each with the
status the threat model gives it. IDs are never reused: an interface that is removed
stays in the table, marked **withdrawn**, with the reason.

**Status marks.** The Status column says whether the **interface itself** is built.
Each protection carries its own mark in brackets, so a planned interface can already
have protections that exist (for example the CI gates that check every parser).

| Mark | In the Status column | On a protection |
|---|---|---|
| **exists** | the interface is implemented in this repository today | implemented today |
| **partial** | part of the interface is implemented | — |
| **planned** | designed here, not implemented yet | designed, not implemented yet |
| **simulated** | replaced by synthetic data in this repository | — |
| **accepted** | — | not mitigated by the device; the residual risk is stated in the threat model |
| **withdrawn** | the interface was removed; the row stays with the reason | — |
| **not provided** | deliberately absent from the device (section 3) | — |

**Not fixed yet.** Port numbers, cipher suites and protocol libraries are chosen when
each interface is built; this inventory is updated then (see [Review](#5-review)).

The [62443-4-2 requirements list](62443-4-2-mapping.md) cites these interfaces for each
requirement they help to meet.

## 2. Interfaces

"Roles" says who may use the interface: the user roles of section 4, a certificate
for machine-to-machine sessions, or physical access for interfaces at the cabinet.

| ID | Interface | Element | Boundary | Int/ext | Direction | Protocol | Roles | Protections | Threats | Status |
|---|---|---|---|---|---|---|---|---|---|---|
| I-01 | Management interface: engineering and security administration | E-07 | B-01 | external | in: commands, logins, configuration files; out: responses, exported configuration | authenticated, encrypted channel with certificate login (mutual TLS), and a password for the emergency account only; command line or web not decided | see section 4; emergency account | No clear-text management protocol (planned); certificate chain and revocation checked (planned); every command authenticated, checked against the user's role with deny by default, and audited (planned); no default accounts, credentials unique per device, one emergency account whose use is reported (planned); growing delay and lockout after failed logins, never stopping measurement (planned); rate limits and host firewall (planned); parser fuzzed and run in a separate least-privileged process (planned); compiler warnings, static analysis and sanitizer runs in CI (exists); if web: session, request-forgery and output-encoding protections (planned) | T-06, T-08, T-12, T-13, T-14, T-15, T-18, T-19, T-20, T-21, T-39, T-40 | planned |
| I-02 | Update package intake for both processors, carried over I-01 or I-17, or read from a USB stick (I-18) | E-10 | B-01, B-03 | external | in: update packages | over I-01 or I-17; file on I-18 | security administrator | Package signature, made with keys kept offline in hardware, checked before anything is written (planned); anti-rollback security version (planned); two system partitions with automatic fallback (planned); every update audited (planned) | T-26, T-27, T-28, T-30 | planned |
| I-03 | SCADA/telemetry interface | E-08 | B-02 | external | out: measurements, events, health; in: session setup and interrogation, never control commands or settings | IEC 60870-5-104 or IEC 61850 experiments, protected following IEC 62351 for the chosen protocol | certificate (device and SCADA) | Authenticated, integrity-protected sessions with device certificates (planned); replay protection within each session (planned); certificate chain and revocation checked (planned); rate limits and host firewall, network services scheduled below the monitoring application (planned); parser fuzzed and run in a separate least-privileged process (planned); compiler warnings, static analysis and sanitizer runs in CI (exists) | T-06, T-09, T-18, T-19, T-20 | planned |
| I-04 | Time synchronisation client | E-17, E-15 | B-01 | external | in: time | authenticated time synchronisation | n/a | Authenticated synchronisation (planned); limits on clock steps, each step audited (planned); event order kept by sequence numbers and session time (exists) | T-10 | planned |
| I-05 | Certificate and revocation retrieval | E-15, E-12 | B-01 | external | in: certificates, revocation lists | — | n/a | Full chain validation to the environment's CA, with revocation checks (planned); tests with expired, wrong-issuer and revoked certificates (planned); device key kept in hardware (planned) | T-19, T-25 | planned |
| I-06 | Security event forwarding to the collector | E-05, E-15 | B-01 | external | out: audit records, security events | — | n/a | Audit records forwarded to the environment's collector (planned); records chained by hash so gaps show (planned); secrets never logged, checked by a test (planned) | T-16, T-17 | planned |
| I-07 | Local HMI | E-09 | B-03 | external | out: status; in: acknowledgements, settings | — | see section 4 | Login needed for everything, viewing included, except to ask for a reset, which alone changes no data or setting (planned); same roles and audit as I-01 (planned); a status-only page without login is a security setting, off by default, changed only by the security administrator and audited (planned) | T-11, T-42 | planned |
| I-08 | Debug ports: JTAG/SWD | E-13 | B-03 | external | both | — | physical access (bench only) | Locked in production, permanently or behind authenticated debug (planned); enclosure opening detected and audited (planned) | T-02, T-24 | planned |
| I-09 | Serial console | E-13 | B-03 | external | both | — | physical access (bench only) | No console without login (planned); production image without shell login, compilers or debuggers (planned); enclosure opening detected and audited (planned) | T-22, T-24 | planned |
| I-10 | Measurement inputs: instrument-transformer wiring | E-01 | B-03 | external | in: secondary voltages and currents | — | n/a | Locked cabinet (environment); physically impossible values flagged by validation (exists); plausible but false values cannot be detected (accepted) | T-03 | simulated |
| I-11 | Health output: the "device healthy" contact | E-14 | B-03 | external | out: healthy / not healthy | — | n/a | Hardware watchdog fed only while the monitoring application makes progress (planned); contact drops by default when software stops (planned); defined fail state that flags every value invalid (planned) | T-05 | planned |
| I-12 | Internal link: measurement frames, and firmware for the measurement node | E-03, E-02 | B-04 | internal | in: measurement frames; out: measurement-node firmware | — | n/a | Frames carry a source ID and sequence number (exists in the library; gap and replay checks planned); binary message decoded with every length and code checked ([ADR 0009](../adr/0009-encode-measurement-frames-in-a-small-binary-format.md); exists in the library, not connected to a link yet); every frame validated (exists in the library); message authentication on a two-chip link, or memory isolation between cores on one SoC (planned); measurement-node firmware signed and verified before it runs (planned); frame decoder [fuzzed](fuzzing.md) (exists) | T-01, T-02, T-04 | planned |
| I-13 | Network services to core: configuration writes, audit writes | E-04, E-05, E-06, E-07 | B-05 | internal | in: parsed requests, configuration changes, audit records | — | n/a | Each service runs as its own user with only the capabilities it needs and a restricted view of the filesystem (planned); monitoring application scheduled above network services, with resource limits per service (planned); configuration changes audited and reported to SCADA as an event (planned); bounded stores on their own partition (planned); append-only audit store (planned) | T-06, T-07, T-08, T-16, T-22 | planned |
| I-14 | Storage media: boot storage and its removal | E-11, E-12 | B-03 | external | both | — | physical access | Verified boot from a hardware root of trust (planned); boot only from internal storage (planned); secrets encrypted at rest, device key kept in hardware (planned) | T-23, T-25 | planned |
| I-15 | `grid-monitor` host program: command line and JSON Lines on standard output (development host only, not a device interface) | E-04 | none | n/a | in: `--scenario <name>`; out: diagnostic JSON Lines | command line | n/a | Runs only built-in synthetic scenarios: no file, network, clock or environment access, enforced by the imported-symbol test (exists); compiler warnings, static analysis and sanitizer runs in CI (exists) | — | exists |
| I-16 | Front RS-232 port: local connection for the engineering software | E-18 | B-03 | external | in: commands, logins, configuration files; out: responses, exported configuration | the same encrypted service as I-01 over the serial line; link protocol not decided | as I-01 | Same login, roles and audit as I-01, with no trust for being local (planned); session ends when the cable is unplugged, and after an idle time (planned); never a console or shell, and no firmware download mode (planned); no traffic forwarded to the station networks (planned); no updates over this port (planned); can be switched off (planned); link code fuzzed and run with least privilege (planned); surge protection and electrical isolation (planned) | T-06, T-18, T-20, T-31, T-32, T-33, T-34, T-38, T-39, T-40 | planned |
| I-17 | Front USB Type-B service port: local connection for commissioning, maintenance and updates | E-18 | B-03 | external | in: commands, logins, configuration files, update packages; out: responses, exported configuration | the same encrypted service as I-01 over USB, with the device as the USB peripheral; USB function not decided | as I-01 | As I-16, except that it also carries updates (planned); the only interface open in a device that is not commissioned, where it needs the device code (planned); offers one fixed USB function, never its storage (planned) | T-06, T-18, T-20, T-31, T-32, T-33, T-34, T-38, T-39, T-40, T-41, T-42 | planned |
| I-18 | Front USB port for a storage stick | E-19 | B-03 | external | in: signed update packages, backups and configuration files; out: event records, audit log, backups, exported configuration | USB mass storage only | no direct use: a logged-in user starts each copy on I-01, I-16 or I-17 | Off by default; the security administrator switches it on for a limited time (planned); only storage accepted, so keyboards, network adapters and hubs are refused (planned); nothing on a stick runs or is copied by itself, and the device never boots from it (planned); update packages, backups and configuration files need a valid signature (planned); file-system code and file parsers fuzzed and run with least privilege (planned); every insertion and copy audited (planned); surge protection and a current limit (planned) | T-26, T-27, T-35, T-36, T-37, T-38, T-39, T-40 | planned |

**The front ports.** I-16, I-17 and I-18 are on the front panel, inside the cabinet but
outside the enclosure, so using them does not trigger the enclosure sensor. Being able to
reach one proves nothing about the person. I-16 and I-17 are two more ways to the
management service of I-01, not new services: **where this document gives a role access on
I-01, it has the same access on I-16 and I-17**, except that I-16 carries no updates.
They are not the serial console (I-09), which stays inside the enclosure.

By default I-16 and I-17 are on and I-18 is off once the device is commissioned; before
that, only I-17 answers (see [Commissioning and reset](#commissioning-and-reset)).

**Open** for these ports: the link protocol on I-16, the USB function on I-17, and how
files exported to a stick are encrypted.

## 3. Not provided

Interfaces the device deliberately does not have. Adding one is a design change: it
gets a row in section 2 and a threat-model revision first.

| Interface | Why not |
|---|---|
| Wireless (Wi-Fi, Bluetooth, cellular) | The device sits on a wired substation LAN; see the [security context](security-context.md#what-the-device-does-not-do). |
| USB devices other than a storage stick (keyboards, network adapters, hubs) | Only the stick port (I-18) accepts a USB device, and no field use needs more. |
| Starting the device from a front port or a USB stick | The device boots only from internal storage (I-14). |
| Cloud connection or internet exposure | The device is reached only from the station networks; remote access ends at the operator's own service. See the [security context](security-context.md#deployment). |
| Scripting, plugins or user programs | The device runs only its own signed software; see the [security context](security-context.md#what-the-device-does-not-do). |
| Protection or control commands | The device measures, detects, records and reports; it never trips a breaker. I-03 accepts no control commands. |

## 4. Roles

Users act on the device through I-01 and I-07, and through the front service ports I-16
and I-17, which lead to the same service as I-01. Every user has an individual
identity; the one exception is the emergency account described below (T-15).

**Where identities and roles come from.** On I-01 a user logs in with a personal
certificate issued by the environment's certificate authority (E-15); the certificate
carries the user's role. The device does not create users or assign roles to people: it
holds the certificate authority's trust anchor, the revocation settings, the permissions
of each role and its own security settings. At commissioning the trust anchor is
installed, so the first security administrator is whoever holds a
security-administrator certificate from that authority. The device ships with no usable
account (T-12).

**Emergency account.** Certificates can fail as a whole: the authority is unreachable,
its certificate expired, or the trust anchor is wrong. For that case the device has one
local account, used on I-01 with a password:

- It has the security administrator's permissions, enough to install a new trust anchor
  or correct the revocation settings. It is not meant for daily work.
- Its password is set at commissioning, is different on every device and must meet a
  configurable strength policy. The operator keeps it sealed (T-12, T-13).
- Failed logins bring a growing delay and a temporary lockout, never a permanent one, so
  an attacker can't disable it for good. Measurement continues throughout (T-13).
- Every use is audited and reported as a security event at once, and the password is
  changed afterwards (T-15).

**Login at the local HMI.** How a person logs in at the local HMI (I-07), where
presenting a certificate may not be practical, is **not decided yet**. If it ends up as a
local PIN or password, those local credentials are managed by the security administrator
on I-01 and protected against guessing (T-13). The emergency account is not used there.

The role names follow the
IEC 62351-8 model for power-system equipment; what each role may do on this device is
this project's own design, shown in the matrix below.

| Role | In plain words |
|---|---|
| viewer | sees status, measurements and events; changes nothing |
| operator | also acknowledges alarms |
| engineer | also changes detection thresholds and device settings |
| security administrator | manages the trust anchor, revocation settings, role permissions, local HMI credentials and security settings; starts updates; runs the self-test; ends sessions; backs up, restores and decommissions the device |
| security auditor | reads the audit log, security settings, self-test results and component inventory; changes nothing |

Other roles the IEC 62351-8 model names are not used:

- **installer:** commissioning is the installation of the trust anchor (above), and
  updates are assigned to the security administrator (T-26). A separate role that
  installs software would contradict T-26.
- **RBAC management:** who holds a role is decided in the certificates the environment's
  certificate authority issues, outside the device. What a role may do is set on the
  device by the security administrator, so a separate role is not needed.

### Commissioning and reset

Decided in [ADR 0008](../adr/0008-commission-through-the-service-port.md). Neither is an action
of a role, because nobody can log in at that moment.

- **Commissioning** installs the trust anchor and sets the emergency password, over I-17
  only, with a code that only that device accepts. The installer then logs in with a
  security administrator certificate from the new authority before anything is saved. Until
  then every other interface is closed (T-41).
- **A reset** is for a device nobody can log in to. A person asks for it on I-07 and enters
  the device code over I-17. It erases the configuration, the credentials, the stored data
  and the device's copy of the audit log, and the device has to be commissioned again
  (T-42).

### Role matrix

The **default** permissions. Each cell names the interfaces where the role may take the
action; "—" means not allowed. A security administrator can change which permissions
each role holds (62443-4-2 CR 2.1, enhancement 2), within the fixed limits below.

| Action | viewer | operator | engineer | security administrator | security auditor |
|---|---|---|---|---|---|
| View status and measurements | I-01, I-07 | I-01, I-07 | I-01, I-07 | I-01, I-07 | I-01, I-07 |
| Read events | I-01, I-07 | I-01, I-07 | I-01, I-07 | I-01, I-07 | I-01, I-07 |
| Acknowledge alarms | — | I-01, I-07 | I-01, I-07 | — | — |
| Change detection thresholds and device settings | — | — | I-01, I-07 | — | — |
| Import or export a configuration file: thresholds and device settings | — | — | I-01 | — | — |
| Import or export a configuration file: security settings and role permissions | — | — | — | I-01 | — |
| Read the audit log | — | — | — | I-01 | I-01 |
| Read security settings, self-test results and the component inventory | — | — | — | I-01 | I-01 |
| Copy event records to a USB stick (I-18) | — | — | I-01 | — | — |
| Copy the audit log to a USB stick (I-18) | — | — | — | I-01 | I-01 |
| Switch the front ports (I-16, I-17, I-18) on or off | — | — | — | I-01 | — |
| Run the security self-test | — | — | — | I-01 | — |
| End another user's session | — | — | — | I-01 | — |
| Manage the trust anchor, revocation settings, local HMI credentials and security settings | — | — | — | I-01 | — |
| Change which permissions each role holds | — | — | — | I-01 | — |
| Start an update (through I-02) | — | — | — | I-01 | — |
| Back up, restore and decommission | — | — | — | I-01 | — |

**Fixed limits.** No permission change can lift these:

- **Nobody edits or deletes audit records**, in any role; the audit store is
  append-only (T-16). This holds for the security administrator's lifecycle actions
  too: a restore never rewrites the audit store, and a decommission first forwards
  every audit record to the environment's collector (I-06) and records itself before
  erasing the device. Both are audited. The one exception is a reset with the device code:
  if the collector does not answer, it goes on, and the new log starts with the number of
  records that were not forwarded (T-42).
- **Only the security administrator starts an update** (T-26) or changes role
  permissions (T-14).
- **The security administrator cannot change detection thresholds or device settings**,
  and cannot grant itself that permission. The person who controls access is not the one
  who decides what gets detected. Restoring a backup does bring back earlier settings, so
  only a signed backup is accepted and each restore is reported as a security event.
- **The security auditor only reads.**

Rules behind the matrix:

- **By default an operator cannot change thresholds or anyone's credentials** (T-14).
- **Every change to role permissions is audited** and reported as a security event, and
  the defaults can be restored.
- **The HMI needs a login for everything, viewing included** (T-11), except to ask for a
  reset. A security setting
  can allow a status-only page without one. It is off by default, only the security
  administrator changes it, and the change is audited. The health output (I-11) always
  shows at the cabinet whether the device is healthy.
- **Every command is recorded** with user, role, time and result (T-15).
- **I-03 has no user roles.** The SCADA session is authenticated by the device's and
  the SCADA system's certificates (T-09, T-19), and it carries reports and
  interrogation only.
- **One authorization check sits in front of every command**, deny by default, with a
  test for every role and action pair (T-14).

### Device configuration

Where the device can be configured, by the roles in the matrix above:

| Configuration | Interfaces |
|---|---|
| single settings, and import or export of a configuration file | I-01, I-16, I-17 |
| single settings only | I-07 |
| source or destination of a configuration file; a logged-in user starts the copy on I-01, I-16 or I-17 | I-18 |
| none: SCADA reads, it never configures | I-03 |
| none: for debugging only, locked in production | I-08, I-09 |

Rules for a configuration file (T-39, T-40), all planned:

- **The logged-in user gives the permission, not the file.** If the file holds one setting
  outside the user's role, all of it is refused. The fixed limits above apply to it too.
- **It is signed**, and names the device it is for and its version. A file for another
  device is refused; an older version needs an extra confirmation.
- **The user sees what will change and confirms it.** The laptop shows this on I-01, I-16
  and I-17, so it does not help against an infected laptop (T-33).
- **All or nothing.** Every value is checked before any is applied, measurement continues
  meanwhile, and the previous configuration is kept so the user can return to it.
- **Every import and export is audited**, with the user, the signer and the version. An
  import is also reported to SCADA as an event.
- **It never holds passwords, private keys or the trust anchor.**

A **backup** is something else: it holds the whole configuration, security settings
included, so only the security administrator restores one.

**Open:** who signs a configuration file and how, for example with the engineer's own
certificate.

## 5. Review

The inventory is updated whenever an interface is added, changed, removed or built
(with its ports, protocol and library then), and at each revision of the
[threat model](threat-model.md#9-review).

| Version | Date | Change |
|---|---|---|
| 0 | 2026-12-11 | First version: the intended device's interfaces, what it does not provide, roles and role matrix. |
| 0.1 | 2026-12-12 | One emergency account for when certificates fail; role permissions can be changed within fixed limits; I-04 belongs to the new element E-17 (time client). |
| 0.2 | 2026-12-12 | The local HMI needs a login by default, viewing included; a status-only page without login is an optional security setting. Role matrix: self-test, security settings and ending sessions added. |
| 0.3 | 2026-12-12 | Front ports added: RS-232 (I-16), USB Type-B service port (I-17) and USB stick port (I-18), with three actions in the role matrix. USB was listed as not provided before. Device configuration: which interfaces allow it, rules for configuration files, and two actions in the role matrix. |
| 0.4 | 2026-12-12 | Commissioning and reset (ADR 0008): only I-17 is open before commissioning; reset request on I-07; exception to the fixed limit on audit records. |
| 0.5 | 2026-12-18 | I-12: the message format is decided (ADR 0009) and its decoder exists in the library. |
| 0.6 | 2026-12-18 | I-12: the frame decoder is fuzzed. |
