# Threat model

Version 0.12, 2026-12-26. What the feeder-monitoring device must defend against, why, and
how. It builds on the [security context](security-context.md) and is revised as the
device grows (see [Review](#9-review)).

## 1. Scope and status

**What is modelled.** The intended device described in the
[product concept](../product-concept.md): a feeder-monitoring IED with a measurement
node, an application processor running Linux, a management interface with users,
roles and audit, a SCADA/telemetry interface, a local HMI, front service ports (RS-232
and USB), a port for a USB stick, signed updates and verified
boot. Most of it is not built yet. Modelling it now means the threats shape the design
instead of being found afterwards.

**What exists today.** The measurement and event library (`include/`, `src/`), the
`grid-monitor` host program that runs built-in synthetic scenarios (it reads no files
and opens no network connection), and the build, test and CI pipeline. Every element
and mitigation below is marked:

| Mark | Meaning |
|---|---|
| **exists** | implemented in this repository today |
| **partial** | some of the listed mitigations exist, the rest are planned |
| **planned** | designed here, not implemented yet |
| **accepted** | not mitigated by the device; the residual risk is stated |

**Hardware-neutral.** The device has a **measurement node** (real-time acquisition), an
**application processor** (Linux, the monitoring service and the platform services)
and an **internal link** between them. They may be two chips on one board or two cores
of one system-on-chip (for example a Linux-capable SoC with a microcontroller core
beside the application cores). The model holds for both; where the choice changes a
mitigation, the threat says so. A later revision may specialise the model to an
i.MX 93-class SoC.

**Frameworks and versions.** Every framework ID was checked against these versions:

| Framework | Version | Used for |
|---|---|---|
| STRIDE | (the six categories) | the kind of property each threat breaks |
| [MITRE EMB3D](https://emb3d.mitre.org/) | 2.0.x | the device weakness behind each threat (`TID-xxx`) |
| [MITRE ATT&CK for ICS](https://attack.mitre.org/matrices/ics/) | v20.1 | the techniques each attacker profile would use (`Txxxx`) |
| [CVSS](https://www.first.org/cvss/v4-0/) | v4.0, base metrics | the severity of each threat, computed with the Python `cvss` package 3.6 |

ATT&CK IDs change between versions (version 20 replaced several well-known ICS IDs), so
a revision of this document re-checks every ID against the version it states.

**How to read the IDs.** `A-xx` assets, `E-xx` elements, `B-xx` trust boundaries,
`P-xx` attacker profiles, `T-xx` threats. IDs are never reused: a threat that no longer
applies stays in the table, marked **withdrawn**, with the reason. Other documents may
refer to these IDs.

## 2. System overview

Data flows and trust boundaries of the intended device. Dashed boxes labelled B-xx are
trust boundaries (B-04 is the internal link itself); everything a boundary encloses
trusts the rest of that box more than anything outside it. The two boxes inside the
cabinet are the application processor: its network-facing services (B-05) and its
core.

```mermaid
%%{init: {"flowchart": {"subGraphTitleMargin": {"top": 6, "bottom": 12}}}}%%
flowchart TB
    subgraph B01["B-01 station management network"]
        ENG["Engineering workstation"]
        ENV["E-15 environment services<br/>time · CA · event collector"]
    end
    subgraph B06["B-06 supply chain"]
        PIPE["E-16 build and release pipeline<br/>source · dependencies · CI"]
    end
    subgraph B02["B-02 station SCADA network"]
        SCADA["Station / control-centre SCADA"]
    end
    subgraph B03["B-03 cabinet and enclosure: physical access"]
        IN["E-01 measurement input<br/>VT/CT wiring"]
        MN["E-02 measurement node<br/>and its firmware"]
        HMI["E-09 local HMI"]
        DBG["E-13 debug ports"]
        FRONT["E-18 front service ports<br/>RS-232 · USB Type-B"]
        STICK["E-19 USB stick port"]
        HEALTH["E-14 health output"]
        subgraph B05["B-05 network-facing services<br/>application processor"]
            MGMT["E-07 management interface"]
            UPD["E-10 update mechanism"]
            SCADAIF["E-08 SCADA/telemetry interface"]
            TIMEC["E-17 time client"]
        end
        subgraph CORE["Application processor core<br/>E-11 boot chain and OS"]
            CFG[("E-06 configuration store")]
            APP["E-04 monitoring application"]
            STORE[("E-05 event and audit store")]
            KEYS[("E-12 keys and certificates")]
        end
    end
    ENG -- "commands · login" --> MGMT
    ENV -- "certificates" --> MGMT
    ENV -- "time" --> TIMEC
    PIPE -- "signed images" --> UPD
    SCADAIF -- "reports" --> SCADA
    MGMT -- "settings · users" --> CFG
    MGMT -- "audit records" --> STORE
    STORE -- "security events" --> ENV
    CFG -- "thresholds" --> APP
    APP -- "events" --> STORE
    APP -- "measurements · events" --> SCADAIF
    APP -- "health" --> HEALTH
    IN -- "secondary V and I" --> MN
    MN -- "E-03 internal link · B-04<br/>measurement frames" --> APP
    HMI -- "view · acknowledge" --> APP
    UPD -- "new firmware" --> MN
    FRONT -- "commands · login" --> MGMT
    STICK -- "signed packages" --> UPD
    STICK -- "signed backups · configuration" --> MGMT
    STORE -- "exported records" --> STICK
    DBG -. "bench only" .-> MN
    DBG -. "bench only" .-> CORE
    classDef boundary stroke-dasharray:5 5
    class B01,B02,B03,B05,B06 boundary
```

## 3. Assets

What needs protecting, and the property that matters most for each.

| ID | Asset | Property that matters | Why |
|---|---|---|---|
| A-01 | Measurements and derived values | integrity, availability, timeliness | operators and SCADA act on them; a wrong value is worse than a missing one |
| A-02 | Event records (sags and later event types) | integrity, completeness | a hidden or invented event misleads operators and later analysis |
| A-03 | Device health signal and fail state | integrity, availability | it tells everyone else whether to trust A-01 and A-02 |
| A-04 | Configuration: thresholds, network settings, users and roles | integrity | changing a threshold silently changes what gets detected |
| A-05 | Audit log | integrity, availability | the record of who did what; needed to investigate any other threat |
| A-06 | Credentials, private keys and certificates | confidentiality, integrity | whoever holds them can act as the device or as an operator |
| A-07 | Firmware and software images (both processors) | integrity, authenticity | whoever controls the code controls every other asset |
| A-08 | Time | integrity | event order and audit records depend on it |
| A-09 | Source code and build pipeline | integrity | a change here reaches every device |

## 4. Elements, entry points and trust boundaries

The [interface inventory](interfaces.md) lists each interface of these elements, with
its roles and protections.

### Elements

| ID | Element | Entry point for | Status |
|---|---|---|---|
| E-01 | Measurement input: instrument-transformer wiring to the measurement node | physical access in the cabinet | simulated (synthetic scenarios) |
| E-02 | Measurement node and its firmware | debug port, internal link, update | planned |
| E-03 | Internal link between measurement node and application processor (a bus between two chips, or shared memory and messaging between cores) | physical access (two chips); a compromised core (one SoC) | planned |
| E-04 | Monitoring application: validation, event detection, event recording | measurement frames, configuration | exists (library and host program) |
| E-05 | Event and audit store | the services that write to it; storage media | planned |
| E-06 | Configuration store | management interface; local HMI; configuration files, also from a USB stick (E-19); storage media | planned |
| E-07 | Management interface: engineering and security administration, with users, roles (IEC 62351-8 model) and audit | management network (B-01); front service ports (E-18) | planned |
| E-08 | SCADA/telemetry interface (future IEC 60870-5-104 and IEC 61850 experiments) | SCADA network (B-02) | planned |
| E-09 | Local HMI on the device | person at the cabinet | planned |
| E-10 | Update mechanism for both processors | management interface; update packages, also from a USB stick (E-19) | planned |
| E-11 | Boot chain and operating system of the application processor | storage media; debug port; network services after compromise | planned |
| E-12 | Keys, certificates and credential store, with the value that checks the device code | storage media; debug port; memory | planned |
| E-13 | Debug ports (JTAG/SWD, serial console) and the enclosure | person at the cabinet | planned |
| E-14 | Health output (the "device healthy" contact) and fail state | the monitoring application; a stopped or compromised service | planned |
| E-15 | Environment services the device relies on: time source, certificate authority, security-event collector | management network (B-01) | outside the device |
| E-16 | Build and release pipeline: source, third-party dependencies, CI, release signing | contributors, dependencies, CI services | partial (CI exists; release signing planned) |
| E-17 | Time client: sets the device clock from the environment's time source | management network (B-01) | planned |
| E-18 | Front service ports: RS-232 and USB Type-B, two local ways to the management interface | person at the cabinet with a laptop | planned |
| E-19 | USB port for a storage stick: signed packages, backups and configuration files in, records, backups and configuration out | person at the cabinet with a USB stick | planned |

### Trust boundaries

| ID | Boundary | What crosses it | Note |
|---|---|---|---|
| B-01 | Station management network ↔ device | logins, commands, configuration, updates, time, certificates, security events | separate network interface from B-02 |
| B-02 | Station SCADA network ↔ device | measurements, events, health reports | separate network interface from B-01 |
| B-03 | Cabinet and enclosure ↔ the outside | a person's hands: debug ports, storage, wiring, HMI, front ports; laptops and USB sticks | locked cabinet; enclosure opening detected, but the front ports are reached without opening it |
| B-04 | Measurement node ↔ application processor | measurement frames; measurement-node firmware | on two chips this is a physical bus; on one SoC it is the isolation between cores and their memory |
| B-05 | Network-facing services ↔ the monitoring application, stores and keys | parsed requests, configuration changes | each service runs with least privilege, separated from the core |
| B-06 | Supply chain ↔ released images | source changes, dependencies, CI actions, release keys | pinned dependencies, required CI checks, signed releases |

## 5. Attacker profiles

Who might attack the device, from where, and how. The capability column relates each
profile to the security level target in the [security context](security-context.md#security-level-target):
profiles P-01, P-02, P-03 and P-05 are what level 2 is meant to hold against; a
determined, well-funded version of P-01 or P-04 is level 3 and beyond.

| ID | Profile | Access | Capability | Motivation | Enters through |
|---|---|---|---|---|---|
| P-01 | Remote attacker who has reached the station network, for example through the corporate network or a compromised remote-access path | network, no credentials at first | moderate: public exploits, ICS protocol knowledge | disruption, misleading operators, a foothold for wider attacks | B-01, B-02 |
| P-02 | Insider with valid credentials (engineer or operator), malicious or careless | management interface, front ports and HMI with a legitimate role | knows the device and the process | grievance, covering a mistake, convenience | B-01, B-03 |
| P-03 | Person at the cabinet: an intruder, or an insider who has the key | physical: debug ports, front ports, storage, wiring, HMI | low to moderate: bench tools, published hardware techniques | theft of keys, planting persistent access, tampering | B-03, B-04 |
| P-04 | Supply-chain attacker | a dependency, a CI action, the build or release process | high: patient, targets many devices at once | access to every device that installs the code | B-06 |
| P-05 | Untargeted malware spreading on the station LAN, or carried in on a laptop or a USB stick | network, or an infected laptop or stick; opportunistic | automated: scans, default passwords, known exploits | ransom or destruction; the device is collateral | B-01, B-02, B-03 |

### Techniques per profile (ATT&CK for ICS v20.1)

Each profile lists the techniques it would most likely use against this device. Where a
technique belongs to several tactics, the tactic shown is the one that fits its use
here. Sub-techniques are written as "parent: sub-technique".

**P-01 remote attacker on the station network**

| Technique | Tactic | Against |
|---|---|---|
| T0846.001 Remote System Discovery: Port Scan | Discovery | E-07, E-08 |
| T0888 Remote System Information Discovery | Discovery | E-07, E-08 |
| T0842 Network Sniffing | Discovery | E-07, E-08 |
| T0866 Exploitation of Remote Services | Initial Access | E-07, E-08 |
| T0886 Remote Services | Initial Access | E-07 |
| T1694.001 Insecure Credentials: Default Credentials | Lateral Movement | E-07 |
| T0830 Adversary-in-the-Middle | Collection | E-08, E-17 |
| T0836 Modify Parameter | Impair Process Control | E-06 |
| T1692.002 Unauthorized Message: Reporting Message | Impair Process Control | E-08 |
| T0814 Denial of Service | Inhibit Response Function | E-04, E-07, E-08 |
| T0832 Manipulation of View | Impact | E-08 |
| T0815 Denial of View | Impact | E-08 |
| T0882 Theft of Operational Information | Impact | E-05 |

**P-02 insider with valid credentials**

| Technique | Tactic | Against |
|---|---|---|
| T0859 Valid Accounts | Persistence | E-07, E-09 |
| T0836 Modify Parameter | Impair Process Control | E-06 |
| T0838 Modify Alarm Settings | Inhibit Response Function | E-06 |
| T0878 Alarm Suppression | Inhibit Response Function | E-09 |
| T0892 Change Credential | Inhibit Response Function | E-07 |
| T0816 Device Restart/Shutdown | Inhibit Response Function | E-07, E-10 |
| T0872 Indicator Removal on Host | Evasion | E-05 |
| T0882 Theft of Operational Information | Impact | E-05, E-19 |

**P-03 person at the cabinet**

| Technique | Tactic | Against |
|---|---|---|
| T0864 Transient Cyber Asset | Initial Access | E-07, E-13, E-18 |
| T0847 Replication Through Removable Media | Initial Access | E-10, E-11, E-19 |
| T0800 Activate Firmware Update Mode | Inhibit Response Function | E-02, E-10 |
| T1693.001 Modify Firmware: System Firmware | Persistence | E-11 |
| T1693.002 Modify Firmware: Module Firmware | Persistence | E-02 |
| T0893 Data from Local System | Collection | E-05, E-12 |
| T0878 Alarm Suppression | Inhibit Response Function | E-09 |
| T0816 Device Restart/Shutdown | Inhibit Response Function | E-14 |
| T0809 Data Destruction | Inhibit Response Function | E-05, E-06 |

**P-04 supply-chain attacker**

| Technique | Tactic | Against |
|---|---|---|
| T0862 Supply Chain Compromise | Initial Access | E-16 |
| T1694.002 Insecure Credentials: Hardcoded Credentials | Persistence | E-07 |
| T1693.001 Modify Firmware: System Firmware | Persistence | E-10, E-11 |
| T0851 Rootkit | Evasion | E-11 |
| T0849 Masquerading | Evasion | E-16 |

**P-05 untargeted malware on the station LAN, a laptop or a USB stick**

| Technique | Tactic | Against |
|---|---|---|
| T0864 Transient Cyber Asset | Initial Access | E-18 |
| T0847 Replication Through Removable Media | Initial Access | E-19 |
| T0846.001 Remote System Discovery: Port Scan | Discovery | E-07, E-08 |
| T0866 Exploitation of Remote Services | Lateral Movement | E-07, E-08 |
| T1694.001 Insecure Credentials: Default Credentials | Lateral Movement | E-07 |
| T0867 Lateral Tool Transfer | Lateral Movement | E-11 |
| T0814 Denial of Service | Inhibit Response Function | E-07, E-08 |
| T0809 Data Destruction | Inhibit Response Function | E-05, E-06 |
| T0829 Loss of View | Impact | E-08 |

## 6. Threats

The [62443-4-2 requirements list](62443-4-2-mapping.md#5-from-threat-to-requirement) traces
each threat to the requirements and constraints it relates to.

**Order.** Threats to the essential functions (measuring, detecting and recording,
signalling health) and to the integrity of reported values come first, then access
control, communication, the platform and the supply chain. The order is by what the
threat hits, not by score. Threats added later follow at the end: T-31 to T-38 are the
front ports, T-39 and T-40 configuration files, T-41 and T-42
commissioning and reset, T-43 text from outside in logs and on terminals.

**Severity.** Each threat has a CVSS v4.0 base score. CVSS was made for scoring
vulnerabilities, not design-time threats; here it serves as a consistent severity
scale. The rules:

- Each threat is scored **as if none of its mitigations existed**, so the score shows
  how much the mitigations matter.
- Base metrics only (no threat, environmental or supplemental metrics).
- Attack vector: **Adjacent** for attacks from the station networks (the device is
  never routed to the internet), **Physical** for access at the cabinet, **Local** for
  an attacker already running code on the device, **Network** only for the supply chain.
- The vulnerable system is the device. The subsequent systems are SCADA and the
  operators' view of the feeder: false or missing data reaching them counts as low
  integrity or availability impact there. A threat that gives the attacker control of
  the reported values (forging them at will, or running their own code or firmware on
  the device) counts as high.
- Scores and severities are computed from the vectors (table below) by the Python
  `cvss` package 3.6, never typed by hand.

**EMB3D.** "none" means the threat is outside what EMB3D describes (a weakness of the
installation or of a process rather than of the device), or that no entry fits it.

| ID | Element | Threat | STRIDE | EMB3D | Profiles | Severity | Mitigations | Status |
|---|---|---|---|---|---|---|---|---|
| T-01 | E-03 | Someone with access to the internal link injects or alters measurement frames, so the device reports false values and raises or hides events while looking healthy. | S, T | TID-106, TID-114 | P-03 | 6.7 Medium | Frames carry a source ID and sequence number (exists; gap and replay checks planned); every frame is validated (exists); message authentication with a per-device key on a two-chip link, or memory isolation between cores on one SoC (planned) | partial |
| T-02 | E-02 | Modified measurement-node firmware, loaded through its debug port or over the internal link, scales or fakes measurements while reporting good quality. | T | TID-113, TID-119 | P-03, P-04 | 6.8 Medium | Measurement-node firmware signed and verified before it runs: by the node's own secure boot on a separate chip, or by the application processor's verified boot when it starts a co-processor core (planned); debug port locked (planned); firmware version and hash reported in device health (planned) | planned |
| T-03 | E-01 | A person at the cabinet alters the instrument-transformer wiring or injects signals, so the true values never reach the device. | T | none | P-03 | 6.7 Medium | Locked cabinet (environment); validation flags physically impossible values (exists); plausible but false values are beyond what the device can detect | accepted |
| T-04 | E-04 | Malformed measurement frames (values that are not finite or out of range, bad identifiers) from a faulty or tampered node crash the monitoring application or produce wrong events. | T, D | TID-327 | P-03 | 5.2 Medium | Structural and physical validation of every frame, with quality flags (exists); unit tests and sanitizer builds in CI (exists); [compiler hardening](compiler-hardening.md), checked in CI (exists); messages of the internal link decoded with every length checked (exists); [fuzzing](fuzzing.md) of that decoder (exists, not in CI yet) | partial |
| T-05 | E-14 | After a crash or compromise of the monitoring application, the health output stays "healthy", so SCADA keeps trusting stale or invalid values. | T, D | TID-222 | P-01, P-03 | 6.9 Medium | Hardware watchdog fed only while the monitoring application makes progress (planned); the health contact drops by default when software stops (planned); defined fail state that flags every value invalid, tested (planned) | planned |
| T-06 | E-07, E-08, E-18 | A flood of traffic on the management or SCADA interface, or on a front service port starves the processor, so measurements are processed late or events are lost. | D | TID-404, TID-405 | P-01, P-05 | 7.1 High | Monitoring application scheduled above network services, with resource limits per service (planned); rate limits and a host firewall on both network interfaces and the front service ports (planned); missed processing deadlines drop the health output (planned); a test floods each port while checking event detection (planned) | planned |
| T-07 | E-05 | Filling the event or audit store (an event storm, repeated failed logins) stops recording or crashes the service that writes to it. | D | TID-222 | P-01, P-02 | 7.1 High | Bounded stores on their own partition with a defined policy when full: oldest events overwritten and counted, a full audit store raised as an alarm, measurement never stopped (planned) | planned |
| T-08 | E-07 | An unauthenticated request on the management interface changes detection thresholds, so sags stop being reported. | T, E | TID-310 | P-01, P-05 | 7.2 High | Every command authenticated and checked against the user's role (planned); configuration changes audited and reported to SCADA as an event (planned) | planned |
| T-09 | E-08 | An attacker on the SCADA network sends forged reports in the device's name, or alters or replays real ones in transit. | S, T | TID-406, TID-407 | P-01 | 6.3 Medium | Authenticated, integrity-protected sessions with device certificates, following the IEC 62351 approach for the chosen protocol (planned); replay protection within each session (planned) | planned |
| T-10 | E-17 | A spoofed or manipulated time source shifts the device clock, so event and audit timestamps are wrong and certificate checks fail or pass wrongly. | T | TID-406 | P-01 | 2.3 Low | Authenticated time synchronisation (planned); limits on clock steps, with each step audited (planned); event order kept by sequence numbers and session time, independent of the wall clock (exists) | partial |
| T-11 | E-09 | Anyone standing at the cabinet uses the local HMI to acknowledge or suppress alarms, or to change settings, without logging in. | S, E | none | P-02, P-03 | 5.2 Medium | The HMI needs a login for everything, viewing included, except to ask for a reset (T-42), with the same roles and audit as the management interface (planned); a status-only page without login is a security setting, off by default, changed only by the security administrator and audited (planned) | planned |
| T-12 | E-07 | Default or hard-coded credentials let anyone log in with a privileged role. | S, E | TID-311, TID-328 | P-01, P-04, P-05 | 9.3 Critical | No default accounts: the device accepts no login until commissioning installs the certificate authority's trust anchor and sets a device-unique password for the single emergency account (planned); credentials and keys unique per device (planned); a release check that images contain no credentials (planned) | planned |
| T-13 | E-07 | Weak passwords are guessed by repeated login attempts. | S | TID-314 | P-01, P-05 | 8.8 High | Growing delay and temporary lockout after failed attempts, which never stop measurement (planned); certificate login for everyday use, with a password only on the emergency account, under a configurable strength policy (planned); failed logins and every use of the emergency account audited and reported as security events (planned) | planned |
| T-14 | E-07 | A user acts beyond their role, for example an operator changes thresholds or another user's credentials, because a command misses its role check. | E | TID-312 (credential changes only) | P-02 | 7.0 High | One authorization check in front of every command, deny by default (planned); a test for every role and command pair (planned); only the security administrator changes which permissions a role holds, each change audited, within limits no setting can lift (planned) | planned |
| T-15 | E-07 | A user denies an action (acknowledging an alarm, changing a setting) because commands are not tied to an individual account and a trusted time. | R | none | P-02 | 5.1 Medium | Individual identities, with the emergency account as the only exception: its use is reported at once and its password changed afterwards (planned); every command recorded with user, role, time and result (planned) | planned |
| T-16 | E-05 | Audit records are deleted or altered to hide what someone did. | R, T | TID-225 | P-01, P-02 | 6.8 Medium | Append-only audit store that no role can edit; the security auditor role only reads (planned); records forwarded to the environment's event collector (planned); records chained by hash so gaps show (planned) | planned |
| T-17 | E-05 | Logs or audit records contain passwords, keys or session tokens that anyone who reads the logs can reuse. | I | TID-226 | P-02 | 6.9 Medium | Secrets are never logged; a test checks log output for them (planned) | planned |
| T-18 | E-07, E-08, E-18 | A malformed protocol message exploits a memory-safety bug in a parser of the SCADA or management interface, or in the link code of a front service port before any login, and runs code in that service. | T, E | TID-202, TID-327 | P-01, P-05 | 8.8 High | Strict compiler warnings, clang-tidy and cppcheck gates, and sanitizer test runs in CI (exists); [compiler hardening](compiler-hardening.md), checked in CI (exists); fuzzing of every network parser (planned); parsers in a separate least-privileged process (planned) | partial |
| T-19 | E-07, E-08 | Weak certificate checks (any certificate accepted, revocation ignored) let an attacker pose as SCADA or as an engineer. | S | TID-316 | P-01 | 7.6 High | Full chain validation to the environment's CA, with revocation checks (planned); tests with expired, wrong-issuer and revoked certificates (planned) | planned |
| T-20 | E-07, E-08, E-18 | Credentials, configuration or measurements sent in clear text are read on the network or on the cable to a front service port. | I | TID-408 | P-01 | 6.0 Medium | Management only over encrypted, authenticated channels, with no clear-text management protocol (planned); SCADA traffic protected as in T-09 (planned) | planned |
| T-21 | E-07 | If the management interface is a web application, session hijacking, cross-site request forgery or script injection lets an attacker act as a logged-in engineer. | S, T, E | TID-319, TID-321, TID-322 | P-01 | 7.3 High | The interface style is not decided; a command-line interface over an authenticated channel avoids this class (planned); if it is web, standard session, request-forgery and output-encoding protections (planned) | planned |
| T-22 | E-11 | An attacker who controls one network service gains root through a kernel bug, a misconfiguration or tools left in the image, and then controls the whole device. | E | TID-204, TID-205, TID-219 | P-01, P-05 | 9.2 Critical | Each service runs as its own user with only the capabilities it needs and a restricted view of the filesystem (planned); production image without shell login, compilers or debuggers (planned); kernel kept updated (planned) | planned |
| T-23 | E-11 | A modified bootloader, kernel or root filesystem written to the storage boots, giving persistent control. | T | TID-111, TID-201 | P-03, P-04 | 8.4 High | Verified boot from a hardware root of trust: a signed bootloader checked by the boot ROM, a signed kernel and an integrity-checked root filesystem (planned); boot only from internal storage, never from a front port (planned); some two-chip prototype boards cannot anchor this in hardware (see section 8) | planned |
| T-24 | E-13 | An open JTAG/SWD port or serial console gives memory access or a root shell. | E, I | TID-116, TID-119, TID-224 | P-03 | 8.3 High | Debug ports locked in production, permanently or behind authenticated debug (planned); no serial console without login (planned); enclosure opening detected and audited (planned) | planned |
| T-25 | E-12 | Private keys or credentials are read from removed or dumped storage, letting the attacker act as the device or as an operator. | I, S | TID-108, TID-115, TID-214 | P-03 | 6.7 Medium | Device key kept in hardware: a secure element, a TPM, or a key store wrapped by the SoC's hardware-unique key (planned); secrets encrypted at rest (planned); the device code never stored, only a value to check it (planned); unique keys per device, so one stolen device exposes only itself (planned) | planned |
| T-26 | E-10 | An unsigned or wrongly verified update package, sent over a management connection or read from a USB stick, is installed on either processor. | T, E | TID-211, TID-213 | P-01, P-03, P-04 | 9.3 Critical | Update packages signed with keys kept offline in hardware, and the signature checked before anything is written (planned); only the security administrator role may start an update, and every update is audited (planned) | planned |
| T-27 | E-10 | An older version, correctly signed but vulnerable, is installed to reopen a fixed hole. | T | TID-216 | P-02, P-03 | 7.5 High | Anti-rollback: a security version in the signed metadata, checked against a counter the attacker cannot lower (planned) | planned |
| T-28 | E-10 | An update interrupted by power loss, or a bad image, leaves the device unable to boot or without its essential functions. | D | TID-217 | P-01, P-02 | 6.9 Medium | Two system partitions with automatic fallback when the new one fails its health check (planned); tested by cutting power during updates (planned) | planned |
| T-29 | E-16 | A compromised dependency, CI action or build step puts malicious code into released images. | T | TID-301 | P-04 | 9.5 Critical | Dependencies pinned by version and CI actions by commit (exists); Dependabot updates for the CI actions (exists); protected main branch with required checks (exists); dependency register, software bill of materials and weekly vulnerability scan (exists); signed version tags, checksums and build provenance for [releases](../releasing.md) (exists); the SHA-256 of the cross-compilation SDK checked before CI runs it (exists; the SDK itself has no build provenance); reproducible builds (planned) | partial |
| T-30 | E-16 | A vulnerability published in a dependency stays exploitable in installed devices, because nobody notices it or no update reaches them. | T, E | TID-210 | P-01, P-05 | 8.8 High | Vulnerability reporting policy with target fix times (exists, `SECURITY.md`); [handling process](vulnerability-handling.md) for reports and dependencies (exists); dependency register with a weekly vulnerability scan (exists); the update mechanism of T-26 to T-28 (planned) | partial |
| T-31 | E-18 | Someone at the cabinet connects a laptop to a front service port and manages the device without a login, because the port is trusted for being local. | S, E | TID-116 | P-03 | 8.4 High | Same login, roles and audit on the front ports as on the management interface (planned); never a console or shell on them (planned); both ports can be switched off (planned) | planned |
| T-32 | E-18 | An engineer unplugs or walks away without logging out, and the next person at the port continues the session. | S | none | P-02, P-03 | 5.4 Medium | Session ends when the cable is unplugged (planned); idle lock and time limit for cables that do not show it (planned) | planned |
| T-33 | E-18 | Malware on an engineer's laptop sends commands inside the session the engineer has opened. | S, T | TID-303 | P-05 | 5.3 Medium | Permissions limited by role, so no single session can do everything (planned); configuration changes audited and reported to SCADA as an event (planned); updates, backups and configuration files accepted only with a valid signature, whatever the laptop says (planned); control of the laptops (environment) | planned |
| T-34 | E-18 | A front port becomes a path between networks: it is wired to a modem or a serial-to-network converter, or the device forwards traffic between a connected laptop and the station networks. | S, E | TID-412 | P-01, P-05 | 8.8 High | The device never forwards traffic between a front port and its networks (planned); login and delays after failures as on the management interface, so a remote user still needs a valid login (planned); no permanent connection to the front ports (environment) | planned |
| T-35 | E-19 | A prepared file or file system on a USB stick runs code on the device, by being started or by exploiting a bug in the code that reads it. | T, E | TID-111, TID-327 | P-02, P-03, P-05 | 8.4 High | Port off by default and switched on for a limited time (planned); nothing on a stick runs or is copied by itself (planned); packages and backups need a valid signature before their content is used (planned); file-system code and parsers fuzzed and run with least privilege (planned) | planned |
| T-36 | E-19 | A device shaped like a USB stick acts as a keyboard or a network adapter and sends commands or opens a network path. | S, E | none | P-03 | 8.4 High | Only USB mass storage is accepted; the drivers for other USB devices are not in the image (planned); port off by default (planned); refused devices audited (planned) | planned |
| T-37 | E-19 | Event records, the audit log, the configuration or a backup leave the station on a USB stick that is stolen, lost or taken on purpose. | I | none | P-02, P-03 | 5.1 Medium | Each kind of copy allowed only to the roles that need it, and audited (planned); no keys or passwords in exported files (planned); encryption of exported files (not decided); rules for sticks (environment) | planned |
| T-38 | E-18, E-19 | A surge, a wrong cable or a device built to destroy USB ports damages the electronics through a front port and stops the device. | D | TID-118 | P-03 | 5.1 Medium | Surge protection on every front port, isolation on the service ports and a current limit on the stick port, so damage stays at the port (planned); the health contact drops if the device stops (planned) | planned |
| T-39 | E-06 | A configuration file that was altered, is meant for another device, is outdated or is incomplete is loaded, so the device detects the wrong things while looking healthy. | T | none | P-02, P-03, P-05 | 5.9 Medium | File signed, and bound to one device and a version (planned); changes shown and confirmed before they apply (planned); every value checked, all applied or none, previous configuration kept (planned); import audited and reported to SCADA as an event (planned) | planned |
| T-40 | E-06 | A user loads a configuration file that holds settings beyond their role, and they are applied because only the import is checked, not the content. | E | none | P-02 | 7.0 High | Every setting in a file checked against the role of the logged-in user, the whole file refused if one fails (planned); a test with a forbidden setting for each role (planned); files never hold passwords, private keys or the trust anchor (planned) | planned |
| T-41 | E-18, E-07 | Someone else commissions a new or reset device first, installs their own certificate authority and so decides who can log in. | S, E | TID-310 | P-01, P-03 | 8.8 High | Before commissioning only the USB service port answers (planned); a code that only that device accepts, delivered separately and never sent (planned); growing delay after wrong codes (planned); the installer has to log in with a certificate from the new authority, so the audit record names a person (planned); someone who holds both the device and its code can still do it (accepted) | planned |
| T-42 | E-09, E-18 | Someone resets a working device at the cabinet, to stop it, to lose its settings or to erase evidence. | T, R, D | TID-225 | P-02, P-03 | 5.2 Medium | A reset needs a request on the local HMI and the device code over the USB service port (planned); request, wrong codes and reset audited and sent to the collector (planned); audit records forwarded first, the number of missing ones kept (planned); the station keeps the code locked away and records who takes it (environment) | planned |
| T-43 | E-05, E-07 | Text from outside, such as a user name or a value in a malformed request, is written raw into a record or onto an engineer's terminal; its control characters forge records, hide real ones or change what the terminal shows. | T, R | TID-225 | P-01, P-02 | 5.3 Medium | Characters that are not printable written as codes (`\xNN`), [coding rule C-26](coding-standard.md) (exists; one program today); a test with control characters for each place that writes text from outside (planned) | partial |

### CVSS vectors

| ID | Element | CVSS v4.0 base vector | Score |
|---|---|---|---|
| T-01 | E-03 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:N/VI:H/VA:N/SC:N/SI:H/SA:N` | 6.7 Medium |
| T-02 | E-02 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:L/VI:H/VA:H/SC:N/SI:H/SA:N` | 6.8 Medium |
| T-03 | E-01 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:N/VI:H/VA:N/SC:N/SI:H/SA:N` | 6.7 Medium |
| T-04 | E-04 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:N/VI:L/VA:H/SC:N/SI:N/SA:L` | 5.2 Medium |
| T-05 | E-14 | `CVSS:4.0/AV:L/AC:L/AT:N/PR:L/UI:N/VC:N/VI:H/VA:H/SC:N/SI:L/SA:L` | 6.9 Medium |
| T-06 | E-07, E-08, E-18 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:N/UI:N/VC:N/VI:N/VA:H/SC:N/SI:N/SA:L` | 7.1 High |
| T-07 | E-05 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:N/UI:N/VC:N/VI:L/VA:H/SC:N/SI:N/SA:N` | 7.1 High |
| T-08 | E-07 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:N/UI:N/VC:L/VI:H/VA:L/SC:N/SI:L/SA:N` | 7.2 High |
| T-09 | E-08 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:N/UI:N/VC:N/VI:N/VA:N/SC:N/SI:H/SA:N` | 6.3 Medium |
| T-10 | E-17 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:N/VI:L/VA:L/SC:N/SI:L/SA:N` | 2.3 Low |
| T-11 | E-09 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:L/VI:H/VA:L/SC:N/SI:L/SA:N` | 5.2 Medium |
| T-12 | E-07 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 9.3 Critical |
| T-13 | E-07 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.8 High |
| T-14 | E-07 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:L/UI:N/VC:L/VI:H/VA:L/SC:N/SI:L/SA:N` | 7.0 High |
| T-15 | E-07 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:L/UI:N/VC:N/VI:L/VA:N/SC:N/SI:N/SA:N` | 5.1 Medium |
| T-16 | E-05 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:H/UI:N/VC:N/VI:H/VA:N/SC:N/SI:N/SA:N` | 6.8 Medium |
| T-17 | E-05 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:L/UI:N/VC:H/VI:N/VA:N/SC:N/SI:N/SA:N` | 6.9 Medium |
| T-18 | E-07, E-08, E-18 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.8 High |
| T-19 | E-07, E-08 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:H/VI:H/VA:N/SC:N/SI:L/SA:N` | 7.6 High |
| T-20 | E-07, E-08, E-18 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:H/VI:N/VA:N/SC:N/SI:N/SA:N` | 6.0 Medium |
| T-21 | E-07 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:A/VC:H/VI:H/VA:L/SC:N/SI:L/SA:N` | 7.3 High |
| T-22 | E-11 | `CVSS:4.0/AV:L/AC:L/AT:N/PR:L/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 9.2 Critical |
| T-23 | E-11 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.4 High |
| T-24 | E-13 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:N` | 8.3 High |
| T-25 | E-12 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:H/VI:N/VA:N/SC:N/SI:H/SA:N` | 6.7 Medium |
| T-26 | E-10 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:L/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 9.3 Critical |
| T-27 | E-10 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:L/UI:N/VC:H/VI:H/VA:H/SC:N/SI:L/SA:L` | 7.5 High |
| T-28 | E-10 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:L/UI:N/VC:N/VI:N/VA:H/SC:N/SI:N/SA:L` | 6.9 Medium |
| T-29 | E-16 | `CVSS:4.0/AV:N/AC:H/AT:P/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 9.5 Critical |
| T-30 | E-16 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.8 High |
| T-31 | E-18 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.4 High |
| T-32 | E-18 | `CVSS:4.0/AV:P/AC:L/AT:P/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:L/SA:L` | 5.4 Medium |
| T-33 | E-18 | `CVSS:4.0/AV:P/AC:L/AT:P/PR:N/UI:P/VC:H/VI:H/VA:L/SC:N/SI:L/SA:N` | 5.3 Medium |
| T-34 | E-18 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.8 High |
| T-35 | E-19 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:P/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.4 High |
| T-36 | E-19 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.4 High |
| T-37 | E-19 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:L/UI:N/VC:H/VI:N/VA:N/SC:N/SI:N/SA:N` | 5.1 Medium |
| T-38 | E-18, E-19 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:N/VI:N/VA:H/SC:N/SI:N/SA:L` | 5.1 Medium |
| T-39 | E-06 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:P/VC:N/VI:H/VA:L/SC:N/SI:L/SA:N` | 5.9 Medium |
| T-40 | E-06 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:L/UI:N/VC:L/VI:H/VA:L/SC:N/SI:L/SA:N` | 7.0 High |
| T-41 | E-18, E-07 | `CVSS:4.0/AV:A/AC:L/AT:P/PR:N/UI:N/VC:H/VI:H/VA:H/SC:N/SI:H/SA:L` | 8.8 High |
| T-42 | E-09, E-18 | `CVSS:4.0/AV:P/AC:L/AT:N/PR:N/UI:N/VC:N/VI:H/VA:H/SC:N/SI:N/SA:L` | 5.2 Medium |
| T-43 | E-05, E-07 | `CVSS:4.0/AV:A/AC:L/AT:N/PR:N/UI:N/VC:N/VI:L/VA:N/SC:N/SI:N/SA:N` | 5.3 Medium |

**Summary.** 43 threats. By severity: Critical 4, High 18, Medium 20, Low 1. By STRIDE category (a threat may have several): Spoofing 14, Tampering 21, Repudiation 4, Information disclosure 5, Denial of service 7, Elevation of privilege 16.

## 7. Third-party dependencies

Third-party code that reaches the device or the build. Each one is part of the attack
surface of T-29 and T-30.

**Today.** The [dependency register](dependencies.toml) lists every component with its
version, licence, source, purpose, whether it ships in the device and how its
vulnerabilities are watched. CI compares it with what the build really uses and writes a
software bill of materials (CycloneDX) of what ships. A weekly scan looks up known
vulnerabilities. Its limits: the database is not complete, and the compilers and their C++
runtime are watched through Ubuntu's security updates, outside the scan and the SBOM.

The [Yocto layers](../../platform/yocto/README.md) that build the target software are fixed
to commits and registered too (ADR 0010). The SDK built from them is published as a
development tool, and CI uses it (ADR 0011). CI runs its installer only if the SHA-256 is the one
in the repository, and the check fails if the layers change without a new SDK. The maintainer
builds the SDK, so a manipulated maintainer's computer could still put code into it. That is
accepted for testing only: no device software built with it is released yet. The scan and the
SBOM do not cover the layers and the SDK; that has to change before such a release.

**Planned (chosen when the part is built)**

| Dependency | Choice open between | Reaches the device |
|---|---|---|
| Board support for the Linux build | the BSP layer of the chosen board | yes: kernel and bootloader |
| Measurement-node firmware base | an RTOS such as Zephyr or FreeRTOS | yes |
| TLS and cryptography | a maintained TLS library with a validated algorithm set | yes |
| Protocol stacks | IEC 60870-5-104 and IEC 61850 libraries | yes |
| Bootloader | the board's verified-boot chain (for example U-Boot with signed images) | yes |

A dependency moves from this table to the register in the change that adds it.

## 8. Assumptions and residual risk

**Assumptions.** The model relies on the [security context](security-context.md): the
station firewall and network segmentation, the locked cabinet, the environment's time
source, certificate authority and event collector, and the operator's account
management. If any of these is missing in a real installation, the threats that rely
on it (mainly T-09, T-10, T-19 and everything with Adjacent access) become more likely.

**Residual risk.** What remains even when every planned mitigation exists:

- **Measurement wiring (T-03).** Accepted. The device cannot tell a plausible false
  signal from a real one; the cabinet lock is the control.
- **Hardware without a root of trust.** Verified boot, key storage and firmware checks
  (T-02, T-23, T-25) are only as strong as the hardware under them. A prototype board
  with no boot-ROM signature check or key store gets software-only versions of these
  mitigations, and this document says so for each board when the hardware is chosen.
- **Emergency account.** It names the device's account, not a person, so the operator's
  own procedure (who can open the sealed password, and when) has to say who used it. It
  also leaves one password on an interface that otherwise needs a certificate.
- **Infected laptops (T-33).** The device cannot tell a command from the engineer from one
  sent by malware on the engineer's laptop. Roles, signatures and audit limit the damage;
  keeping the laptops clean is the operator's task.
- **Front-panel access (T-31, T-38).** The front ports are reached without opening the
  enclosure, so only the cabinet lock stands before them, and someone at the cabinet can
  still destroy a port.
- **The device code (T-41, T-42).** Whoever holds it and reaches the front of the device can
  commission a new device or empty a working one, including audit records that were not
  forwarded yet. The operator's safekeeping of the code is the control.
- **Trusted administrators.** A security administrator (P-02 at the highest role) can
  do harm with legitimate commands. Audit records forwarded off the device make it
  visible afterwards; nothing makes it impossible.
- **Not modelled in this version.** Side-channel and fault-injection attacks on the
  hardware (EMB3D hardware threats such as TID-101, TID-102 and TID-105), theft or
  destruction of the device, and attacks on the SCADA system itself. They are beyond
  the security level target or outside the device.
- **Educational project.** Vulnerability handling follows [SECURITY.md](../../SECURITY.md)
  on a best-effort basis; there is no round-the-clock response.

## 9. Review

The model is reviewed at least once a year, and whenever one of these happens:

- a new interface or entry point is built (management interface, SCADA protocol, local
  HMI, update mechanism);
- a trust boundary moves, for example the measurement node and application processor
  move onto one chip, or a service gains new privileges;
- the hardware is chosen or changes (the model is then specialised for it);
- a vulnerability or test result shows a threat was missed or misjudged;
- a framework version used here changes (ATT&CK, EMB3D, CVSS): every ID is re-checked.

A review updates the status marks, adds threats with new IDs, marks threats that no
longer apply as withdrawn, and adds a row below.

| Version | Date | Change |
|---|---|---|
| 0 | 2026-12-05 | First version: intended device, hardware-neutral; ATT&CK for ICS v20.1, EMB3D 2.0.x, CVSS v4.0 |
| 0.1 | 2026-12-12 | Corrections: sub-techniques named with their parent; new element E-17 (time client) for T-10; T-18, T-19 and T-20 cover both network interfaces; T-27 and T-28 rescored without assuming the update role check. Decisions: one emergency account (T-12, T-13, T-15) and role permissions that can be changed within fixed limits (T-14). |
| 0.2 | 2026-12-12 | T-11: the local HMI needs a login by default, viewing included; a status-only page without login is an optional security setting. |
| 0.3 | 2026-12-12 | Front ports: new elements E-18 (RS-232 and USB Type-B service ports) and E-19 (USB stick port), new threats T-31 to T-38; configuration files: T-39 and T-40; T-06, T-18, T-20, T-23 and T-26 and the profiles P-02, P-03 and P-05 cover them. |
| 0.4 | 2026-12-12 | Commissioning and reset (ADR 0008): new threats T-41 and T-42; T-11 and T-25 updated. |
| 0.5 | 2026-12-13 | Dependency register, SBOM and weekly vulnerability scan exist (T-29, T-30); the register replaces the table of current dependencies. |
| 0.6 | 2026-12-13 | Compiler hardening exists and is checked in CI (T-04, T-18). |
| 0.7 | 2026-12-13 | Signed version tags, checksums and build provenance exist (T-29). |
| 0.8 | 2026-12-14 | Vulnerability handling process and target fix times exist (T-30). |
| 0.9 | 2026-12-16 | New threat T-43, found by the [first advisory](https://github.com/LeoBaeta/field-device-lab/security/advisories/GHSA-r2h3-655m-8pgm): text from outside in logs and on terminals. |
| 0.10 | 2026-12-18 | The decoder for the internal link exists and is fuzzed (T-04). |
| 0.11 | 2026-12-24 | Section 7: Yocto layers chosen, fixed to commits and registered (ADR 0010, T-29). |
| 0.12 | 2026-12-26 | Section 7: the project's SDK is published, and CI checks it before use (ADR 0011, T-29). |
