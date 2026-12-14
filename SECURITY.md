# Security policy

Field Device Lab is an educational simulation of a fictional field device. It is not
protection equipment, production control equipment, or a standards-conformant utility
product, and it must not be used to operate or protect real electrical equipment.
Security reports are still welcome: the project treats its own code as if it shipped
in a device.

## Supported versions

| Version | Supported |
|---|---|
| `main` | yes |
| latest release | yes |
| older releases | no: fixes go into the next release |

## Reporting a vulnerability

Report privately through GitHub: on the repository's **Security** tab, choose
**Report a vulnerability**. Please do not open a public issue or pull request for a
vulnerability.

A useful report includes:

- the affected version or commit;
- what an attacker can do, and under which conditions;
- steps or an input that reproduces it;
- any suggested fix.

## What to expect

This is a one-person project, so responses are best effort:

- acknowledgement within 7 days;
- an assessment within 14 days: whether it is a vulnerability, its severity
  ([CVSS v4.0](https://www.first.org/cvss/v4-0/)), and the planned fix or an explanation;
- a fix in a new release, with a GitHub security advisory that credits the reporter,
  unless they prefer to stay anonymous;
- coordinated disclosure: details are published once a fix is available, or after
  90 days, whichever comes first, unless agreed otherwise.

Target times for the fix, counted from the report:

| Severity | Fixed release within |
|---|---|
| Critical, high | 30 days |
| Medium | 90 days |
| Low | the next release |

These are goals, not guarantees. If one can't be met, the reporter hears about it before the
date.

An advisory names the affected and fixed versions, the severity, the impact and a
workaround if there is one. [Vulnerability handling](docs/security/vulnerability-handling.md)
describes the steps behind this, and how vulnerabilities in dependencies are treated.

There is no bug bounty.

## Scope

In scope: the code and build files in this repository (`include/`, `src/`, `app/`,
`tests/`, CMake, Conan and CI configuration).

Out of scope: vulnerabilities in third-party dependencies (report them upstream; a
note here that the project is affected is welcome), and findings that depend on using
the simulator as real equipment.

The intended deployment and its threats are described in the
[security context](docs/security/security-context.md) and the
[threat model](docs/security/threat-model.md).

Good-faith research that follows this policy will not be treated as hostile.
