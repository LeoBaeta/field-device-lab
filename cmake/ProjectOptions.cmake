# Standard C++ only, without GNU extensions (-std=c++20, not -std=gnu++20). Set in the
# project rather than left to a toolchain file, so it holds whichever provider
# configured the build (Conan toolchain, Yocto SDK or recipe).
set(CMAKE_CXX_EXTENSIONS OFF)

option(
    FIELD_DEVICE_WARNINGS_AS_ERRORS
    "Treat project compiler warnings as errors"
    OFF
)

function(field_device_apply_warnings target)
    if(NOT TARGET "${target}")
        message(FATAL_ERROR "Unknown target: ${target}")
    endif()

    target_compile_options(
        "${target}"
        PRIVATE
            $<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang>:
                -Wall
                -Wextra
                -Wpedantic
                # Rules of docs/security/coding-standard.md that the compiler checks.
                -Wconversion
                -Wsign-conversion
                -Wdouble-promotion
                -Wold-style-cast
                -Wcast-align
                -Wshadow
                -Wswitch-enum
                -Wimplicit-fallthrough
                -Wnull-dereference
                -Wnon-virtual-dtor
                -Woverloaded-virtual
                -Wformat=2
                -Wundef
            >
            # GCC only: Clang does not know these.
            $<$<COMPILE_LANG_AND_ID:CXX,GNU>:
                -Wduplicated-cond
                -Wlogical-op
            >
    )

    if(FIELD_DEVICE_WARNINGS_AS_ERRORS)
        target_compile_options(
            "${target}"
            PRIVATE
                $<$<COMPILE_LANG_AND_ID:CXX,GNU,Clang>:-Werror>
        )
    endif()
endfunction()

# Runtime sanitizers for every target defined after this file is included, tests and
# dependencies' header code included. Comma list passed to -fsanitize=, for example
# "address,undefined" or "thread". Prebuilt dependency libraries (GoogleTest) stay
# uninstrumented; that can hide bugs inside them but does not cause false reports here.
set(FIELD_DEVICE_SANITIZERS "" CACHE STRING
    "Sanitizers for every target: comma list of address, undefined, leak, thread")

if(FIELD_DEVICE_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
        message(FATAL_ERROR "FIELD_DEVICE_SANITIZERS needs GCC or Clang")
    endif()

    string(REPLACE "," ";" field_device_sanitizer_list "${FIELD_DEVICE_SANITIZERS}")
    foreach(sanitizer IN LISTS field_device_sanitizer_list)
        if(NOT sanitizer MATCHES "^(address|undefined|leak|thread)$")
            message(FATAL_ERROR "Unknown sanitizer '${sanitizer}' in FIELD_DEVICE_SANITIZERS")
        endif()
    endforeach()
    if("thread" IN_LIST field_device_sanitizer_list AND
       ("address" IN_LIST field_device_sanitizer_list OR
        "leak" IN_LIST field_device_sanitizer_list))
        message(FATAL_ERROR "ThreadSanitizer cannot be combined with address or leak")
    endif()

    add_compile_options(
        -fsanitize=${FIELD_DEVICE_SANITIZERS}
        # Readable stack traces in reports.
        -fno-omit-frame-pointer
        # UBSan only prints and continues by default, so a test would still pass.
        # Make every finding fatal instead.
        -fno-sanitize-recover=all
    )
    add_link_options(-fsanitize=${FIELD_DEVICE_SANITIZERS})
endif()

# Compiler hardening for every target defined after this file is included
# (docs/security/compiler-hardening.md says what each option does). Requested here, not left
# to the compiler's defaults: those differ between Ubuntu's GCC, Clang and an SDK.
# tools/check-hardening.py checks the result and must list the same options.
option(FIELD_DEVICE_HARDENING "Build with the compiler's exploit protections" ON)

# Sanitizers find the same mistakes in their own way, and fortified functions hide some of
# them from AddressSanitizer, so a sanitizer build is never hardened.
if(FIELD_DEVICE_HARDENING AND NOT FIELD_DEVICE_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
        message(FATAL_ERROR "FIELD_DEVICE_HARDENING needs GCC or Clang")
    endif()

    # Compile as position-independent code and link programs with -pie.
    include(CheckPIESupported)
    check_pie_supported(LANGUAGES CXX)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)

    add_compile_options(
        -fstack-protector-strong
        -fstack-clash-protection
        -ftrivial-auto-var-init=zero
        -D_GLIBCXX_ASSERTIONS
        # glibc refuses _FORTIFY_SOURCE without optimisation. Undefine it first: some
        # compilers predefine another level.
        $<$<NOT:$<CONFIG:Debug>>:-U_FORTIFY_SOURCE>
        $<$<NOT:$<CONFIG:Debug>>:-D_FORTIFY_SOURCE=3>
    )
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64)$")
        add_compile_options(-fcf-protection=full)
    elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64)$")
        add_compile_options(-mbranch-protection=standard)
    endif()
    add_link_options(-Wl,-z,relro -Wl,-z,now -Wl,-z,noexecstack)
endif()

# Fuzz targets (docs/security/fuzzing.md), among them a decoder that is broken on purpose.
# Off in every build that is tested or released. Needs Clang or AFL++'s afl-clang-fast++.
option(FIELD_DEVICE_FUZZING "Build the fuzz targets" OFF)

if(FIELD_DEVICE_FUZZING)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        message(FATAL_ERROR "FIELD_DEVICE_FUZZING needs Clang")
    endif()
    if(NOT FIELD_DEVICE_SANITIZERS)
        message(FATAL_ERROR "FIELD_DEVICE_FUZZING needs FIELD_DEVICE_SANITIZERS: "
            "without them many bugs do not crash")
    endif()
    # Reports which code an input reaches; the fuzzer itself is linked per target.
    add_compile_options(-fsanitize=fuzzer-no-link)
endif()
