# Secure coding standard

Version 1, 2026-12-16. The rules for all C++ code in this repository, tests included. It
plays the role of the secure coding standard in ISA/IEC 62443-4-1 (practice 4, secure
implementation).

## 1. Scope

The rules are **based on** the SEI CERT
[C++](https://cmu-sei.github.io/secure-coding-standards/sei-cert-cpp-coding-standard/rules/)
and [C](https://cmu-sei.github.io/secure-coding-standards/sei-cert-c-coding-standard/rules/)
coding standards, which are free to read. A few restrictions common in embedded work are
added. This is a chosen subset: the project claims no conformance with SEI CERT or MISRA.

**Why 26 rules.** They are the ones that make sense for the code and the design as they are
now. SEI CERT C++ alone has 83 rules, and many concern features this code does not use.
Coverage grows when the project needs it: with the first parser of outside input, with
threads, with new language features, or when a bug shows that a rule is missing. A possible
next step is to assess the code against all SEI CERT C++ rules of level 1, the most
important ones.

The measurement node's firmware gets its own rules when its language and operating system
are chosen.

**How to read a row.** `C-xx` are this project's rules, and the IDs are never reused.
"Based on" names the SEI CERT rule, or says **own**. `T-xx` are threats of the
[threat model](threat-model.md). "Checked by" says what finds a violation:

| Mark | Meaning |
|---|---|
| **compiler**, **clang-tidy**, **cppcheck** | CI refuses the change; a [test](#4-how-the-rules-are-enforced) proves that the check works |
| **sanitizer** | found only if a test runs the faulty code |
| **review** | no tool decides it; the reviewer looks for it |

A tool finds the common forms of a mistake, not every form. A clean run does not prove
that a rule is kept.

## 2. Rules

### Values and memory

| ID | Rule | Why | Based on | Checked by |
|---|---|---|---|---|
| C-01 | No implicit conversion that can change a value or its sign. Convert explicitly, after checking the range. | A measurement or a length changes silently. | INT31-C, FLP34-C | compiler, clang-tidy |
| C-02 | No C-style casts, `reinterpret_cast` or `const_cast`. | They switch off the type system. | EXP55-CPP | compiler, clang-tidy |
| C-03 | No signed overflow, division by zero or oversized shift. Check first when a value comes from outside. | Undefined behaviour; the optimiser may remove later checks. | INT32-C, INT33-C, INT34-C | cppcheck, sanitizer |
| C-04 | Initialise every variable when it is declared. | Old memory content is used or leaked. | EXP53-CPP | clang-tidy, compiler |
| C-05 | Stay inside arrays and containers. Use `std::span`, ranges or iterators, not pointer arithmetic. | Reading or writing out of bounds is the classic way in (T-18). | CTR50-CPP, ARR30-C | cppcheck, clang-tidy, sanitizer |
| C-06 | No `malloc`, `free`, or owning `new` and `delete`. Memory belongs to a container or a smart pointer. | Leaks, double frees. | MEM51-CPP | clang-tidy, sanitizer |
| C-07 | Do not use an object after its lifetime or after moving from it. Do not store a `string_view`, `span` or reference longer than what it points to. | Use after free. | EXP54-CPP, EXP63-CPP, MEM50-CPP | clang-tidy, sanitizer, review |
| C-08 | Check an optional or a pointer before using its value. | A crash stops an essential function. | EXP34-C | clang-tidy, sanitizer |

### Input and errors

| ID | Rule | Why | Based on | Checked by |
|---|---|---|---|---|
| C-09 | Check everything from outside before using it: length, characters, range, and number of items. Reject what is wrong; do not repair it. | Malformed frames, messages and files (T-04, T-18, T-35, T-39). | own | review, tests |
| C-10 | Turn text into numbers with a function that reports errors, such as `std::from_chars`. | `atoi` returns 0 for nonsense. | ERR34-C, ERR62-CPP | clang-tidy |
| C-11 | Do not ignore an error result. Mark functions whose result matters `[[nodiscard]]`. | A failed write or check looks like a success. | ERR33-C | clang-tidy, compiler |
| C-12 | Nothing that can throw runs before `main`, and no exception leaves a thread or a destructor. | The program ends without reaching its fail state. | ERR58-CPP, ERR51-CPP, DCL57-CPP | clang-tidy, review |
| C-13 | Every path of a function returns a value, and a `switch` over an enumeration names every case. | A new state is silently treated as an old one. | MSC52-CPP | compiler |
| C-26 | Before text from outside goes to a terminal, a log or a message, write each character that is not printable ASCII, and the backslash, as `\xNN`. | Control characters clear the screen, fake lines or forge log records (T-43, [GHSA-r2h3-655m-8pgm](https://github.com/LeoBaeta/field-device-lab/security/advisories/GHSA-r2h3-655m-8pgm)). | own | review, tests |

### Structure

| ID | Rule | Why | Based on | Checked by |
|---|---|---|---|---|
| C-14 | No `goto` and no recursion. | Stack use cannot be bounded. | own | clang-tidy |
| C-15 | An inner name does not hide an outer one. | The wrong variable is checked or changed. | own | compiler |
| C-16 | No global variables that can change. | Hidden state and data races. | own | clang-tidy |
| C-17 | No C-style variadic functions of our own, and no format string that is not a literal. | A format string from outside reads or writes memory. | DCL50-CPP, FIO30-C | compiler, clang-tidy |
| C-18 | Never start a shell or call `system()`. | Input becomes a command. | ENV33-C | clang-tidy |

### Security functions

| ID | Rule | Why | Based on | Checked by |
|---|---|---|---|---|
| C-19 | Random values for security come from the operating system or the cryptographic library, never from `rand` or a fixed seed. | Predictable keys and session identifiers. | MSC50-CPP, MSC51-CPP | clang-tidy, review |
| C-20 | No passwords, keys or certificates in the source, not even for tests. | Every device would share them (T-12). | MSC41-C | review |
| C-21 | No secrets in logs, and no internal details in messages to users. | Logs are read by more people than the secrets (T-17). | own | review, tests |
| C-22 | Use a maintained library for cryptography. Compare secrets in constant time with its function. | Home-made cryptography fails in ways tests do not show. | own | review |
| C-23 | Data shared between threads is protected by a lock or is atomic. | Data races give wrong values now and then. | CON43-C | sanitizer, review |
| C-24 | Everything that outside input can make grow has a limit: buffers, queues, loops, sessions, log records. | A flood uses up memory or time (T-06, T-07). | own | review, tests |
| C-25 | Check permission in the one common place, refuse by default, and treat an error in the check as a refusal. | A command that misses its check (T-14). | own | review, tests |

C-19 to C-25 mostly concern code that does not exist yet.

## 3. Deviations

A rule may be broken when following it would make the code worse. Then:

- **One place:** suppress that single finding next to the code, with the check's name and
  the reason, for example `// NOLINTNEXTLINE(cppcoreguidelines-owning-memory): the C
  library frees it`. Never a bare `NOLINT`.
- **A whole check:** switch it off in the tool's configuration file with the reason. These
  are in [`.clang-tidy`](../../.clang-tidy), [`tests/.clang-tidy`](../../tests/.clang-tidy)
  and [`cppcheck-suppressions.txt`](../../cppcheck-suppressions.txt).
- **A rule only review checks:** a comment with the rule's ID and the reason.

The maintainer accepts or refuses a deviation in the pull request. Today there are no
deviations in the device code. The tests suppress two cppcheck findings and switch off four
clang-tidy checks. One of those belongs to C-08: it does not understand the GoogleTest
macros.

## 4. How the rules are enforced

1. **Compiler warnings** are errors in CI, with GCC and Clang. The list is in
   [`cmake/ProjectOptions.cmake`](../../cmake/ProjectOptions.cmake).
2. **clang-tidy and cppcheck** run through
   [`tools/static-analysis.sh`](../../tools/static-analysis.sh); any finding fails.
3. **Sanitizers** run the tests in CI: memory, undefined behaviour and data races.
4. **The rules are tested too.** [`tests/coding-rules/`](../../tests/coding-rules) holds
   short files with one deliberate mistake each. CI runs
   [`tools/test-coding-rules.py`](../../tools/test-coding-rules.py), which fails if the
   named check misses one, so an update cannot lose a check unnoticed. It uses the Clang
   build's flags.
5. **Review** covers the rest: the rows marked review, every deviation, C-09 for each new
   input and C-26 for each new place that shows text from outside.
6. **[Fuzzing](fuzzing.md)** supports C-05 and C-09 for code that reads bytes from outside:
   today the frame decoder. It does not run in CI yet.

One developer cannot provide an independent review; this limit is stated in
[the requirements list](62443-4-2-mapping.md#2-common-constraints).

## 5. Review of this document

The standard is reviewed at least once a year, when a tool version changes, when a new
language or processor is added, and when a bug is found that a rule should have prevented.

| Version | Date | Change |
|---|---|---|
| 0 | 2026-12-12 | First version: 25 rules, stricter compiler warnings and tests of the rules. |
| 1 | 2026-12-16 | C-26, after the first advisory: a bug that no rule covered. |
