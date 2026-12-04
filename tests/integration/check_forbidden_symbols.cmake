# Static half of the determinism check, run with `cmake -P`.
#
# Lists the functions a binary imports (`nm --undefined-only`) and fails if any of them
# reads a clock, random source, file, network, environment variable, or sleeps. Behaviour
# that the binary never links to cannot affect its output.
#
# Required: BINARY (path to check), NM (path to nm, ELF targets only).
#
# Limits: only calls made by the binary's own code are seen. Shared libraries it loads
# may use these functions internally (libstdc++ does, at start-up); that is outside the
# program's control and does not change its output.

# Script mode starts with old policies; IN_LIST needs CMP0057.
cmake_minimum_required(VERSION 3.25)

if(NOT DEFINED BINARY OR NOT DEFINED NM)
    message(FATAL_ERROR "BINARY and NM are required")
endif()

# C library functions, matched by exact name.
set(forbidden_functions
    # wall clock and CPU time
    time clock clock_gettime gettimeofday timespec_get ftime
    localtime localtime_r gmtime gmtime_r mktime
    # random sources
    rand rand_r random srand srandom drand48 lrand48 mrand48
    getrandom getentropy arc4random
    # files and directories
    fopen fopen64 freopen fdopen open open64 openat openat64 creat opendir
    # network
    socket connect bind listen accept accept4 getaddrinfo gethostbyname
    send sendto sendmsg recv recvfrom recvmsg
    # sleeping
    sleep usleep nanosleep clock_nanosleep
    # environment
    getenv secure_getenv
)

# C++ library facilities, matched as substrings of demangled names.
set(forbidden_cxx
    "system_clock::now" "steady_clock::now" "high_resolution_clock::now"
    "random_device"
    "basic_filebuf" "basic_ifstream" "basic_ofstream" "basic_fstream"
    "std::filesystem::"
    "this_thread::__sleep_for"
)

execute_process(
    COMMAND "${NM}" --undefined-only --demangle "${BINARY}"
    RESULT_VARIABLE status
    OUTPUT_VARIABLE listing
    ERROR_VARIABLE errors
)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "nm failed on ${BINARY}:\n${errors}")
endif()

# A statically linked binary imports nothing: library code is copied in, so an empty
# list would pass without checking anything. Refuse to judge it.
if(listing STREQUAL "")
    message(FATAL_ERROR "${BINARY} imports no functions (statically linked?); "
                        "this check needs a dynamically linked binary")
endif()

string(REPLACE "\n" ";" lines "${listing}")
set(found "")
foreach(line IN LISTS lines)
    # "                 U clock_gettime@GLIBC_2.17" -> "clock_gettime"
    if(NOT line MATCHES "^ *[A-Za-z] +(.+)$")
        continue()
    endif()
    string(REGEX REPLACE "@.*$" "" symbol "${CMAKE_MATCH_1}")

    if(symbol IN_LIST forbidden_functions)
        list(APPEND found "${symbol}")
        continue()
    endif()
    foreach(pattern IN LISTS forbidden_cxx)
        string(FIND "${symbol}" "${pattern}" position)
        if(NOT position EQUAL -1)
            list(APPEND found "${symbol}")
            break()
        endif()
    endforeach()
endforeach()

if(found)
    list(JOIN found "\n  " report)
    message(FATAL_ERROR "${BINARY} imports nondeterministic functions:\n  ${report}")
endif()
