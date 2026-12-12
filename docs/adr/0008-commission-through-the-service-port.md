# ADR 0008: Commission through the USB service port with a device code

Status: accepted

Date: 2026-12-12

## Context

People log in to the device with certificates from the station's certificate authority
(CA). The device ships with no usable account, so at first it has no way to check who is
speaking to it. Whoever installs the first CA, and sets the emergency account's password,
decides who can log in from then on.

The constraints:

- There is no default password (T-12).
- Commissioning must work without any service outside the station's network.
- An attacker may already be on the station network (P-01, P-05) or standing at the
  cabinet (P-03).
- A front port proves nothing about the person using it (T-31), and it may have been
  wired to a network (T-34).
- The device has no trusted time yet, so it cannot judge whether a certificate is within
  its dates.

There is also a dead end. If the station loses both its CA access and the emergency
password, nobody can log in to the device again.

## Decision

The first CA is installed **through the front USB Type-B service port (I-17) only, with a
code that only that device accepts**. The cable brings the person to the device; the code
shows that they are allowed. The same code, together with a request on the local HMI,
resets a device that nobody can log in to.

### States

| State | Measures | Interfaces that answer | How it leaves the state |
|---|---|---|---|
| not commissioned | yes, with default settings | I-17, for commissioning only | commissioning |
| commissioned | yes | as configured; by default I-16 and I-17 on, I-18 off | decommissioning or reset |

In a device that is not commissioned, both network interfaces, the RS-232 port and the
USB stick port are closed, and the local HMI shows only that it is not commissioned.

### The device code

The code has at least 128 random bits and is different on every device. It is delivered
separately from the device. The device stores only a value to check it against, never the
code itself.

The code is **never sent**. The laptop and the device each prove to the other that they
know it, or hold its check value, and this also sets up the encrypted connection. A fake
or swapped device therefore learns nothing from the installer and is noticed.

The code is not a login: it gives no role and no access to the functions or data of a
commissioned device.

### Commissioning

1. The installer connects a laptop to I-17 and enters the device code in the software.
   Every wrong code adds a growing delay.
2. The installer confirms the date and time, sends the CA certificate and sets the
   emergency account's password.
3. The installer logs in with their own certificate. It must come from that CA and carry
   the security administrator role. This names the person, and shows that the new CA works
   before anything is saved.
4. The device applies all of it or none of it, creates the key for its own identity,
   writes an audit record with the installer's identity and ends commissioning. It cannot
   be started again while the device is commissioned.
5. From then on everyone logs in. Each role loads its own settings, for example with a
   configuration file.

Unplugging the cable before step 4 is complete leaves the device not commissioned.

Two certificates are used. The **CA certificate** is public and tells the device whom to
trust. The **installer's certificate** names a person and their role; its private key
stays with that person and never reaches the device.

```mermaid
sequenceDiagram
    participant CA as Station CA
    participant IN as Installer and laptop
    participant DEV as New device
    Note over CA,IN: At the office, before the visit
    IN->>IN: Create a personal key pair
    IN->>CA: Certificate request (public key, name)
    CA->>CA: Check the person and the role
    CA->>IN: Installer's certificate and the CA certificate
    Note over IN,DEV: At the cabinet, over the USB service port
    IN->>DEV: Prove the device code (never sent)
    DEV->>IN: Prove the same code
    IN->>DEV: Time, CA certificate, emergency password
    IN->>DEV: Log in with the installer's certificate
    DEV->>DEV: Check it against the new CA, and the role
    DEV->>DEV: Save everything, create the device key, write the audit record
    DEV->>IN: Commissioned
```

### Reset at the device

For a commissioned device that nobody can log in to:

1. A person asks for the reset on the local HMI. This needs no login, and alone it does
   nothing except open I-17 for a reset for 15 minutes, even if that port was switched
   off. The request is audited.
2. The person enters the device code on a laptop connected to I-17. Wrong codes add a
   growing delay and are audited; measurement continues.
3. The device records the reset and tries, for a limited time, to forward the audit
   records it still holds.
4. It erases credentials, the identity key, the CA certificate, settings, stored data and
   its copy of the audit log, and returns to **not commissioned**. The new audit log
   starts with the reset and the number of records that could not be forwarded.

A reset keeps the firmware, its security version, the keys that verify the firmware and
the value that checks the device code. It gives back the device, never its data or its
old identity.

Decommissioning by a security administrator, with a normal login, leads to the same
state.

## Security review

- **Threats:** answers T-12 and, for a new device, T-31 and T-34; limits guessing as in
  T-13. It adds two threats to the model: someone else commissions the device first
  (T-41), and someone resets a working device to stop it or to erase evidence (T-42). T-25
  gains the code's check value.
- **Interfaces and boundaries:** I-17 and I-07, across B-03; I-06 for the last audit
  records. No new interface. The network boundaries B-01 and B-02 are not involved. Two
  things happen without a login: commissioning on I-17, which needs the code, and the
  reset request on I-07, which changes no data or setting.
- **Requirements:** settles the Open point of EDR 3.13, and which front ports are on in a
  new device. Departs from CR 1.1 in the reset only, as explained below. Changes CR 1.5,
  CR 1.11, CR 2.8, CR 3.9, CR 7.7 and CR 4.2 (a
  reset also erases the device's copy of the audit log).
- **Privileges and secrets:** whoever has the code and reaches the front of the device can
  own it before commissioning, and can empty it afterwards. The station therefore keeps
  the code for the device's whole life, apart from the emergency password.
- **When it fails:** a power cut, an error or an unplugged cable during commissioning
  leaves the device not commissioned. One during a reset lets the erase finish at the next
  start. Measurement continues during commissioning and wrong codes. A completed reset is
  the exception: it interrupts measurement briefly and brings back default settings.
- **Checked against CR 1.1:** the requirement makes no exception for commissioning or
  recovery, and at level 2 each person has to be identified.
  - Commissioning: the code gives access and the installer's own certificate names the
    person, so nothing is saved before they are identified.
  - Reset: a known limit, like the emergency account. Nobody can log in at that moment, so
    the code shows permission but names no one. The station records who took the code from
    its safe place, and the device records the request and the reset.
- **Still open:**
  - accepted risk: someone who intercepts both the device and its code can take it over;
  - accepted risk: malware on the installer's laptop can install another CA or keep the
    code (T-33);
  - accepted risk: someone with the code at the cabinet can erase audit records that were
    not forwarded yet.
- **Documents updated:** threat model (0.4), interface inventory (0.4, including the fixed
  limit on audit records), requirements list (0.2) and security context.

Reviewed by: Claude (AI assistant), which also drafted this record, 2026-12-12.
Independent of the author: no. Accepted by the maintainer, 2026-12-12.

## Consequences

### Benefits

- A new device offers nothing on any network, so an attacker there has nothing to reach.
- A person at the cabinet cannot take over or reset the device without the code.
- A leaked code is not enough from a distance, unless I-17 has been connected to a network.
- A wrong CA certificate is noticed before it is saved, so it cannot lock everyone out.
- There is one secret to deliver per device, and no long code to type on a small screen.
- A locked-out device can be recovered without the supplier, and without a key that opens
  every device.

### Costs and constraints

- Someone has to visit each device with a laptop.
- A code has to be created for each device during manufacture and delivered safely.
- The station has to store one more secret per device for years.
- The CA has to issue the installer's certificate before the visit.
- A broken USB service port means the device cannot be commissioned or reset.
- The tests have to cover: every other interface closed before commissioning; a wrong
  code; a certificate from another CA or without the security administrator role; a fake
  device that does not know the code; an unplugged cable and a power cut at
  each step; a successful commissioning; a reset refused without the request on the HMI,
  without the code and after 15 minutes; a reset with I-17 switched off; a successful
  reset that leaves no old data.

## Alternatives considered

### Over the management network, in a window opened on the local HMI

The first draft of this record, written before the device had front ports. It needs no
service port. Rejected because an attacker on the network can try during the window, the
installer needs a fingerprint to recognise the device, and there is one more action
without a login.

### Through the RS-232 port as well

Useful if the USB port is broken. Rejected because one way in is easier to protect and
test, and serial ports are the ones most often wired to network converters (T-34).

### From a file on a USB stick

Needs no laptop. Rejected because the code and the emergency password would travel in a
file, and the stick port would have to be on in a new device (T-35).

### Service port without a code

Simplest, with nothing to deliver. Rejected because anyone at the cabinet could take the
device over.

### Reset with the code only

Rejected because an infected laptop left connected, or a port wired to a network, could
try it without anyone at the device, and because a switched-off port would leave no way
back.

### Trust the first connection

Needs no code. Rejected because the first one to connect owns the device.

### Install the customer's CA in the factory

Safe and quick for large orders: the customer sends its public CA certificate with the
order. Not chosen as the main way because it does not suit single units, spares, resale
or a CA that changes during storage. It can be added later.

### Recover through the supplier

Returning the device is safe but slow, and stays possible. An unlock signed by the
supplier was rejected because that key would open every device.

## Deferred decisions

- The protocol with which both sides prove they know the code. It must be a published one
  with a maintained library; if none fits, a device fingerprint delivered with the code
  replaces it, and this record is revised.
- How the device gets and renews the certificate for its identity key.
- Whether the installer also sends a revocation list. Without one, commissioning cannot
  notice that the installer's certificate was revoked.
- The USB function of I-17.
- Whether the supplier keeps a record of device codes. Without one, a lost code means
  returning the device; with one, the record is a target.
- What a normal decommissioning does when the collector cannot be reached.

## References

- [Threat model](../security/threat-model.md)
- [Interface inventory](../security/interfaces.md), sections 2 and 4
- [62443-4-2 requirements list](../security/62443-4-2-mapping.md)
