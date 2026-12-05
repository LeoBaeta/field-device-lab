# Threat model

Version 0, 2026-12-05. What the feeder-monitoring device must defend against, why, and
how. It builds on the [security context](security-context.md) and is revised as the
device grows (see [Review](#9-review)).

## 1. Scope and status

**What is modelled.** The intended device described in the
[product concept](../product-concept.md): a feeder-monitoring IED with a measurement
node, an application processor running Linux, a management interface with users,
roles and audit, a SCADA/telemetry interface, a local HMI, signed updates and verified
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

Data flows and trust boundaries of the intended device. Dashed boxes are trust
boundaries; everything a boundary encloses trusts the rest of that box more than
anything outside it.

```mermaid
flowchart LR
    subgraph B01["B-01 station management network"]
        ENG["Engineering workstation"]
        ENV["E-15 environment services<br/>time · CA · event collector"]
    end
    subgraph B02["B-02 station SCADA network"]
        SCADA["Station / control-centre SCADA"]
    end
    subgraph B06["B-06 supply chain"]
        PIPE["E-16 build and release pipeline<br/>source · dependencies · CI"]
    end
    subgraph B03["B-03 cabinet and enclosure"]
        IN["E-01 measurement input<br/>VT/CT wiring"]
        MN["E-02 measurement node<br/>and its firmware"]
        HMI["E-09 local HMI"]
        DBG["E-13 debug ports"]
        HEALTH["E-14 health output"]
        subgraph AP["Application processor · E-11 boot chain and OS"]
            subgraph B05["B-05 network-facing services"]
                MGMT["E-07 management interface"]
                SCADAIF["E-08 SCADA/telemetry interface"]
                UPD["E-10 update mechanism"]
            end
            APP["E-04 monitoring application"]
            STORE[("E-05 event and audit store")]
            CFG[("E-06 configuration store")]
            KEYS[("E-12 keys and certificates")]
        end
    end
    IN -- "secondary V and I" --> MN
    MN -- "E-03 internal link · B-04<br/>measurement frames" --> APP
    APP -- "events" --> STORE
    CFG -- "thresholds" --> APP
    APP -- "health" --> HEALTH
    APP -- "measurements · events" --> SCADAIF
    SCADAIF -- "reports" --> SCADA
    ENG -- "commands · login" --> MGMT
    MGMT -- "settings · users" --> CFG
    MGMT -- "audit records" --> STORE
    STORE -- "security events" --> ENV
    ENV -- "time · certificates" --> MGMT
    HMI -- "view · acknowledge" --> APP
    PIPE -- "signed images" --> UPD
    UPD -- "new firmware" --> MN
    DBG -. "bench only" .-> MN
    DBG -. "bench only" .-> AP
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

### Elements

| ID | Element | Entry point for | Status |
|---|---|---|---|
| E-01 | Measurement input: instrument-transformer wiring to the measurement node | physical access in the cabinet | simulated (synthetic scenarios) |
| E-02 | Measurement node and its firmware | debug port, internal link, update | planned |
| E-03 | Internal link between measurement node and application processor (a bus between two chips, or shared memory and messaging between cores) | physical access (two chips); a compromised core (one SoC) | planned |
| E-04 | Monitoring application: validation, event detection, event recording | measurement frames, configuration | exists (library and host program) |
| E-05 | Event and audit store | the services that write to it; storage media | planned |
| E-06 | Configuration store | management interface; storage media | planned |
| E-07 | Management interface: engineering and security administration, with users, roles (IEC 62351-8 model) and audit | management network (B-01) | planned |
| E-08 | SCADA/telemetry interface (future IEC 60870-5-104 and IEC 61850 experiments) | SCADA network (B-02) | planned |
| E-09 | Local HMI on the device | person at the cabinet | planned |
| E-10 | Update mechanism for both processors | management interface; update packages | planned |
| E-11 | Boot chain and operating system of the application processor | storage media; debug port; network services after compromise | planned |
| E-12 | Keys, certificates and credential store | storage media; debug port; memory | planned |
| E-13 | Debug ports (JTAG/SWD, serial console) and the enclosure | person at the cabinet | planned |
| E-14 | Health output (the "device healthy" contact) and fail state | the monitoring application; a stopped or compromised service | planned |
| E-15 | Environment services the device relies on: time source, certificate authority, security-event collector | management network (B-01) | outside the device |
| E-16 | Build and release pipeline: source, third-party dependencies, CI, release signing | contributors, dependencies, CI services | partial (CI exists; release signing planned) |

### Trust boundaries

| ID | Boundary | What crosses it | Note |
|---|---|---|---|
| B-01 | Station management network ↔ device | logins, commands, configuration, updates, time, certificates, security events | separate network interface from B-02 |
| B-02 | Station SCADA network ↔ device | measurements, events, health reports | separate network interface from B-01 |
| B-03 | Cabinet and enclosure ↔ the outside | a person's hands: debug ports, storage, wiring, HMI | locked cabinet; enclosure opening detected |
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
| P-02 | Insider with valid credentials (engineer or operator), malicious or careless | management interface and HMI with a legitimate role | knows the device and the process | grievance, covering a mistake, convenience | B-01, B-03 |
| P-03 | Person at the cabinet: an intruder, or an insider who has the key | physical: debug ports, storage, wiring, HMI | low to moderate: bench tools, published hardware techniques | theft of keys, planting persistent access, tampering | B-03, B-04 |
| P-04 | Supply-chain attacker | a dependency, a CI action, the build or release process | high: patient, targets many devices at once | access to every device that installs the code | B-06 |
| P-05 | Untargeted malware spreading on the station LAN | network, opportunistic | automated: scans, default passwords, known exploits | ransom or destruction; the device is collateral | B-01, B-02 |

### Techniques per profile (ATT&CK for ICS v20.1)

Each profile lists the techniques it would most likely use against this device. Where a
technique belongs to several tactics, the tactic shown is the one that fits its use
here.

**P-01 remote attacker on the station network**

| Technique | Tactic | Against |
|---|---|---|
| T0846.001 Port Scan | Discovery | E-07, E-08 |
| T0888 Remote System Information Discovery | Discovery | E-07, E-08 |
| T0842 Network Sniffing | Discovery | E-07, E-08 |
| T0866 Exploitation of Remote Services | Initial Access | E-07, E-08 |
| T0886 Remote Services | Initial Access | E-07 |
| T1694.001 Default Credentials | Lateral Movement | E-07 |
| T0830 Adversary-in-the-Middle | Collection | E-08, E-15 |
| T0836 Modify Parameter | Impair Process Control | E-06 |
| T1692.002 Reporting Message | Impair Process Control | E-08 |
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

**P-03 person at the cabinet**

| Technique | Tactic | Against |
|---|---|---|
| T0864 Transient Cyber Asset | Initial Access | E-07, E-13 |
| T0847 Replication Through Removable Media | Initial Access | E-10, E-11 |
| T0800 Activate Firmware Update Mode | Inhibit Response Function | E-02, E-10 |
| T1693.001 System Firmware | Persistence | E-11 |
| T1693.002 Module Firmware | Persistence | E-02 |
| T0893 Data from Local System | Collection | E-05, E-12 |
| T0878 Alarm Suppression | Inhibit Response Function | E-09 |
| T0816 Device Restart/Shutdown | Inhibit Response Function | E-14 |

**P-04 supply-chain attacker**

| Technique | Tactic | Against |
|---|---|---|
| T0862 Supply Chain Compromise | Initial Access | E-16 |
| T1694.002 Hardcoded Credentials | Persistence | E-07 |
| T1693.001 System Firmware | Persistence | E-10, E-11 |
| T0851 Rootkit | Evasion | E-11 |
| T0849 Masquerading | Evasion | E-16 |

**P-05 untargeted malware on the station LAN**

| Technique | Tactic | Against |
|---|---|---|
| T0846.001 Port Scan | Discovery | E-07, E-08 |
| T0866 Exploitation of Remote Services | Lateral Movement | E-07, E-08 |
| T1694.001 Default Credentials | Lateral Movement | E-07 |
| T0867 Lateral Tool Transfer | Lateral Movement | E-11 |
| T0814 Denial of Service | Inhibit Response Function | E-07, E-08 |
| T0809 Data Destruction | Inhibit Response Function | E-05, E-06 |
| T0829 Loss of View | Impact | E-08 |

## 6. Threats

## 7. Third-party dependencies

## 8. Assumptions and residual risk

## 9. Review
