#!/usr/bin/env bash
# Fuzz the frame decoder with AFL++, AddressSanitizer and UndefinedBehaviorSanitizer.
#
# First a decoder that is broken on purpose: if its bug is not found, the fuzzing does not
# work and the script stops. Then the real decoder, for the time given.
#
# Usage: tools/fuzz.sh MINUTES [output-dir]     (default: out/fuzz-<date>-<time>)
#   JOBS            fuzzers side by side on the real decoder (default 4)
#   CANARY_SECONDS  longest time to find the deliberate bug (default 300)
#
# Needs AFL++ and the Conan install of conan/profiles/clang-debug.
# Exit status: 0 nothing found, 1 crashes or hangs found, 2 the fuzzing did not work.
set -euo pipefail
cd "$(dirname "$0")/.."

fail() { echo "error: $*" >&2; exit 2; }

minutes=${1:-}
[[ ${minutes} =~ ^[1-9][0-9]*$ ]] || fail "usage: tools/fuzz.sh MINUTES [output-dir]"
output=${2:-out/fuzz-$(date +%Y%m%d-%H%M%S)}
jobs=${JOBS:-4}
[[ ${jobs} =~ ^[1-9][0-9]*$ ]] || fail "JOBS must be a number from 1"
canary_seconds=${CANARY_SECONDS:-300}
[[ ! -e ${output} ]] || fail "${output} already exists"
command -v afl-fuzz >/dev/null || fail "afl-fuzz not found; install the package afl++"

export AFL_NO_UI=1
# Ubuntu hands a program that dies from a signal to its crash reporter, which takes more than
# a second, so AFL++ would count the crash as a timeout. The sanitizers therefore end the
# program with an exit code, also after abort() and invalid memory accesses, and AFL++ takes
# that code for a crash. It also refuses to start without abort_on_error=1; the last value
# given is the one that counts.
export AFL_CRASH_EXITCODE=86
export ASAN_OPTIONS=abort_on_error=1:abort_on_error=0:exitcode=86:handle_abort=1:symbolize=0:detect_leaks=0
export UBSAN_OPTIONS=${ASAN_OPTIONS}
export AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES=1
# Changing the processor's power settings needs root; it only costs speed.
export AFL_SKIP_CPUFREQ=1

mkdir -p "${output}"
{ cmake --preset afl-fuzz && cmake --build --preset afl-fuzz; } >"${output}/build.log" 2>&1 ||
    fail "the build failed, see ${output}/build.log"
targets=build/clang/afl/tests/fuzz
"${targets}/frame-decoder-seeds" "${output}/seeds"

echo "== deliberate bug (at most ${canary_seconds} s)"
AFL_BENCH_UNTIL_CRASH=1 afl-fuzz -V "${canary_seconds}" -i "${output}/seeds" \
    -o "${output}/weak" -- "${targets}/weak-decoder-fuzz" >"${output}/weak.log" 2>&1 || true
crash=$(find "${output}/weak" -path '*/crashes/id*' -print -quit 2>/dev/null || true)
[[ -n ${crash} ]] || fail "the deliberate bug was not found, see ${output}/weak.log"
# The right bug, not just any crash.
"${targets}/weak-decoder-fuzz" "${crash}" >"${output}/weak-crash.txt" 2>&1 || true
grep -q 'stack-buffer-overflow' "${output}/weak-crash.txt" ||
    fail "the crash is not the deliberate bug, see ${output}/weak-crash.txt"
echo "found: ${crash}"

echo "== frame decoder (${minutes} min, ${jobs} fuzzers)"
fuzzers=()
trap 'kill "${fuzzers[@]}" 2>/dev/null || true' EXIT
for ((index = 0; index < jobs; ++index)); do
    role=$([[ ${index} -eq 0 ]] && echo -M || echo -S)
    afl-fuzz -V "$((minutes * 60))" "${role}" "fuzzer${index}" -i "${output}/seeds" \
        -o "${output}/real" -- "${targets}/frame-decoder-fuzz" \
        >"${output}/fuzzer${index}.log" 2>&1 &
    fuzzers+=($!)
done
for index in "${!fuzzers[@]}"; do
    wait "${fuzzers[index]}" || fail "fuzzer ${index} stopped, see ${output}/fuzzer${index}.log"
done
fuzzers=()

awk -F ' *: *' '
    $1 == "execs_done" { inputs += $2 }
    $1 == "edges_found" && $2 > edges { edges = $2 }
    $1 == "run_time" { seconds += $2 }
    END { printf "%d inputs, %.1f processor hours, %d edges reached\n", inputs, seconds / 3600, edges }
' "${output}"/real/*/fuzzer_stats | tee "${output}/summary.txt"
mapfile -t found < <(find "${output}/real" \( -path '*/crashes/id*' -o -path '*/hangs/id*' \))
if [[ ${#found[@]} -gt 0 ]]; then
    printf 'found: %s\n' "${found[@]}"
    echo "repeat one with: ${targets}/frame-decoder-replay FILE"
    exit 1
fi
echo "fuzzing: nothing found"
