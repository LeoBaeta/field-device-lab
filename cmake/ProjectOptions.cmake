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
