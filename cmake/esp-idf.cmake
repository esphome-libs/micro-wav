# cmake/esp-idf.cmake
# ESP-IDF specific build configuration for microWAV

if(__wav_esp_idf_defined)
    return()
endif()
set(__wav_esp_idf_defined TRUE)

function(wav_configure_esp_idf COMPONENT_LIB COMPONENT_DIR)
    # No warning flags of our own here. ESP-IDF compiles every component with -Werror, so any
    # flag added here is fatal in consumers' builds whenever a future IDF toolchain starts warning,
    # whatever the consumer asked for. The strict set lives in cmake/host.cmake instead: the source
    # has no ESP-only code paths, so the host build (-Werror in CI) compiles the same code with a
    # superset of these flags.

    # C++ standard
    target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_11)

    message(STATUS "microWAV: Building for ESP-IDF target ${IDF_TARGET}")
endfunction()
