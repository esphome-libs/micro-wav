# cmake/host.cmake
# Host platform build configuration for microWAV

if(__wav_host_defined)
    return()
endif()
set(__wav_host_defined TRUE)

message(STATUS "microWAV: Building for host platform")

function(wav_configure_host TARGET SOURCE_DIR)
    target_include_directories(${TARGET} PUBLIC
        ${SOURCE_DIR}/include
    )

    target_include_directories(${TARGET} PRIVATE
        ${SOURCE_DIR}/src
    )

    target_compile_options(${TARGET} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wconversion
        -Wsign-conversion
        -Wdouble-promotion
        -Wformat=2
        -Wimplicit-fallthrough
        # Any function not declared in a header must be static; keeps
        # -Wunused-function able to see dead internal functions. Clang and GCC
        # spell the C++ variant of this check differently.
        $<$<CXX_COMPILER_ID:Clang,AppleClang>:-Wmissing-prototypes>
        $<$<CXX_COMPILER_ID:GNU>:-Wmissing-declarations>
        # Require static_cast/reinterpret_cast over C-style casts
        -Wold-style-cast
        $<$<BOOL:${ENABLE_WERROR}>:-Werror>
    )

    # Optional AddressSanitizer + UndefinedBehaviorSanitizer for host test/debug
    # builds. The WAV decoder is UBSan-clean (unsigned shifts, bounded integer
    # math, clamped float->int), so all checks stay on with no suppressions.
    # Sanitizers must instrument both compile and link, so apply to both.
    #
    # -fno-sanitize-recover=undefined makes every UBSan finding abort instead of
    # printing and continuing: by default UBSan recovers and the process still
    # exits 0, so ctest would report a pass even when a check fired. Mirrors the
    # fuzz harness's -fno-sanitize-recover=all.
    if(ENABLE_SANITIZERS)
        target_compile_options(${TARGET} PRIVATE
            -fsanitize=address,undefined
            -fno-sanitize-recover=undefined
            -fno-omit-frame-pointer
            -g
        )
        target_link_options(${TARGET} PRIVATE
            -fsanitize=address,undefined
            -fno-sanitize-recover=undefined
        )
    endif()

    # C++ standard: PUBLIC for libraries (propagates to consumers), PRIVATE for executables
    get_target_property(_target_type ${TARGET} TYPE)
    if(_target_type STREQUAL "EXECUTABLE")
        target_compile_features(${TARGET} PRIVATE cxx_std_11)
    else()
        target_compile_features(${TARGET} PUBLIC cxx_std_11)
    endif()

endfunction()
