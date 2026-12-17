option(JAPIC_ENABLE_ESPRUINO "Build and bundle Espruino embedded interpreter" OFF)
option(JAPIC_FETCH_ESPRUINO "Fetch Espruino from GitHub when no source dir is supplied" OFF)
set(JAPIC_ESPRUINO_SOURCE_DIR "" CACHE PATH
    "Path to an Espruino checkout")
set(JAPIC_ESPRUINO_PREGENERATED_DIR "" CACHE PATH
    "Directory containing pre-generated Espruino embed sources")
set(JAPIC_ESPRUINO_GIT_REPOSITORY "https://github.com/espruino/Espruino.git"
    CACHE STRING "Espruino repository used by JAPIC_FETCH_ESPRUINO")
set(JAPIC_ESPRUINO_GIT_TAG "master" CACHE STRING
    "Espruino Git ref used by JAPIC_FETCH_ESPRUINO")

if(JAPIC_ENABLE_ESPRUINO)
    set(_japic_espruino_source_dir "${JAPIC_ESPRUINO_SOURCE_DIR}")
    if(NOT _japic_espruino_source_dir AND JAPIC_FETCH_ESPRUINO)
        include(FetchContent)
        FetchContent_Declare(japic_espruino_src
            GIT_REPOSITORY "${JAPIC_ESPRUINO_GIT_REPOSITORY}"
            GIT_TAG "${JAPIC_ESPRUINO_GIT_TAG}"
            GIT_SHALLOW TRUE)
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_espruino_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_espruino_source_dir "${japic_espruino_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_espruino_source_dir)
        message(FATAL_ERROR
            "JAPIC_ENABLE_ESPRUINO=ON requires JAPIC_ESPRUINO_SOURCE_DIR or JAPIC_FETCH_ESPRUINO=ON")
    endif()
    if(NOT EXISTS "${_japic_espruino_source_dir}/Makefile" OR
       NOT EXISTS "${_japic_espruino_source_dir}/targets/embed/embed.h")
        message(FATAL_ERROR "JAPIC_ESPRUINO_SOURCE_DIR is not an Espruino source tree")
    endif()

    find_program(JAPIC_ESPRUINO_MAKE NAMES make mingw32-make gmake)
    if(NOT JAPIC_ESPRUINO_MAKE)
        message(FATAL_ERROR
            "Espruino bundling requires GNU make (the official BOARD=EMBED generator)")
    endif()

    set(_japic_espruino_build_dir "${CMAKE_CURRENT_BINARY_DIR}/espruino-generated")
    if(JAPIC_ESPRUINO_PREGENERATED_DIR)
        set(_japic_espruino_generated_dir "${JAPIC_ESPRUINO_PREGENERATED_DIR}")
    else()
        set(_japic_espruino_generated_dir "${_japic_espruino_build_dir}")
    endif()
    if(JAPIC_ESPRUINO_PREGENERATED_DIR)
        set(_japic_espruino_generated_c "${_japic_espruino_generated_dir}/bin/espruino_embedded.c")
        set(_japic_espruino_generated_h "${_japic_espruino_generated_dir}/bin/espruino_embedded.h")
        set(_japic_espruino_generated_types "${_japic_espruino_generated_dir}/bin/jstypes.h")
    else()
        set(_japic_espruino_generated_c "${_japic_espruino_generated_dir}/espruino_embedded.c")
        set(_japic_espruino_generated_h "${_japic_espruino_generated_dir}/espruino_embedded.h")
        set(_japic_espruino_generated_types "${_japic_espruino_generated_dir}/jstypes.h")
    endif()
    set(_japic_espruino_main_c "${_japic_espruino_build_dir}/espruino_main.c")
    if(JAPIC_ESPRUINO_PREGENERATED_DIR)
        set(_japic_espruino_wrapper_c "${_japic_espruino_generated_dir}/gen/jswrapper.c")
        set(_japic_espruino_pininfo_c "${_japic_espruino_generated_dir}/gen/jspininfo.c")
        foreach(_japic_espruino_required IN ITEMS
                "${_japic_espruino_generated_c}"
                "${_japic_espruino_generated_h}"
                "${_japic_espruino_generated_types}"
                "${_japic_espruino_wrapper_c}"
                "${_japic_espruino_pininfo_c}")
            if(NOT EXISTS "${_japic_espruino_required}")
                message(FATAL_ERROR
                    "JAPIC_ESPRUINO_PREGENERATED_DIR is missing ${_japic_espruino_required}")
            endif()
        endforeach()
    else()
        set(_japic_espruino_raw_c "${_japic_espruino_build_dir}/espruino_embedded.raw.c")
        set(_japic_espruino_wrapper_c "${_japic_espruino_source_dir}/gen/jswrapper.c")
        set(_japic_espruino_pininfo_c "${_japic_espruino_source_dir}/gen/jspininfo.c")
        file(MAKE_DIRECTORY "${_japic_espruino_build_dir}")
    endif()
    file(READ "${_japic_espruino_source_dir}/targets/embed/main.c" _japic_espruino_main)
    string(REPLACE
        "ejs_create_instance(unsigned int varCount)"
        "ejs_create_instance()"
        _japic_espruino_main "${_japic_espruino_main}")
    string(REGEX REPLACE
        "JsVar \\*jsvFindOrCreateRoot\\(\\) \\{[^}]*\\}"
        ""
        _japic_espruino_main "${_japic_espruino_main}")
    file(WRITE "${_japic_espruino_main_c}" "${_japic_espruino_main}")
    if(NOT JAPIC_ESPRUINO_PREGENERATED_DIR)
        add_custom_command(
        OUTPUT "${_japic_espruino_generated_c}"
               "${_japic_espruino_generated_h}"
               "${_japic_espruino_generated_types}"
               "${_japic_espruino_wrapper_c}"
               "${_japic_espruino_pininfo_c}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${_japic_espruino_generated_dir}"
        COMMAND "${CMAKE_COMMAND}" -E chdir "${_japic_espruino_source_dir}"
                "${CMAKE_COMMAND}" -E env PYTHONUTF8=1
                "${JAPIC_ESPRUINO_MAKE}" -B BOARD=EMBED RELEASE=1
                "DEFINES+=-DJSVAR_FORCE_16_BYTE=1"
                "DEFINES+=-DjsvNewFromPin=jsvNewFromInteger"
                "DEFINES+=-DJSV_PIN=JSV_INTEGER"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${_japic_espruino_source_dir}/bin/espruino_embedded.c"
                "${_japic_espruino_raw_c}"
        COMMAND "${CMAKE_COMMAND}" "-DINPUT=${_japic_espruino_raw_c}"
                "-DOUTPUT=${_japic_espruino_generated_c}"
                -P "${JAPIC_CMAKE_DIR}/espruino_fixup.cmake"
        COMMAND "${CMAKE_COMMAND}"
                "-DWRAPPER=${_japic_espruino_source_dir}/gen/jswrapper.c"
                "-DINPUT=${_japic_espruino_raw_c}"
                "-DOUTPUT=${_japic_espruino_generated_c}"
                -P "${JAPIC_CMAKE_DIR}/espruino_fixup.cmake"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${_japic_espruino_source_dir}/bin/espruino_embedded.h"
                "${_japic_espruino_generated_h}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${_japic_espruino_source_dir}/bin/jstypes.h"
                "${_japic_espruino_generated_types}"
        DEPENDS "${_japic_espruino_source_dir}/Makefile"
                "${_japic_espruino_source_dir}/boards/EMBED.py"
                "${_japic_espruino_source_dir}/targets/embed/embed.h"
                "${JAPIC_CMAKE_DIR}/espruino_fixup.cmake"
            VERBATIM)
        set_source_files_properties(
            "${_japic_espruino_wrapper_c}"
            "${_japic_espruino_pininfo_c}"
            PROPERTIES GENERATED TRUE)
    endif()
    add_custom_target(japic_espruino_generate
        DEPENDS "${_japic_espruino_generated_c}"
                "${_japic_espruino_generated_h}"
                "${_japic_espruino_generated_types}"
                "${_japic_espruino_wrapper_c}"
                "${_japic_espruino_pininfo_c}")

    add_library(japic_espruino STATIC
        "${_japic_espruino_source_dir}/src/jslex.c"
        "${_japic_espruino_source_dir}/src/jsflags.c"
        "${_japic_espruino_source_dir}/src/jsvar.c"
        "${_japic_espruino_source_dir}/src/jsvariterator.c"
        "${_japic_espruino_source_dir}/src/jsutils.c"
        "${_japic_espruino_source_dir}/src/jsnative.c"
        "${_japic_espruino_source_dir}/src/jsparse.c"
        "${JAPIC_CMAKE_DIR}/espruino_host_stubs.c"
        "${_japic_espruino_wrapper_c}"
        "${_japic_espruino_source_dir}/libs/compression/heatshrink/heatshrink_encoder.c"
        "${_japic_espruino_source_dir}/libs/compression/heatshrink/heatshrink_decoder.c"
        "${_japic_espruino_source_dir}/libs/compression/compress_heatshrink.c"
        "${_japic_espruino_main_c}"
        "${_japic_espruino_pininfo_c}"
        "${_japic_espruino_source_dir}/src/jswrap_array.c"
        "${_japic_espruino_source_dir}/src/jswrap_arraybuffer.c"
        "${_japic_espruino_source_dir}/src/jswrap_dataview.c"
        "${_japic_espruino_source_dir}/src/jswrap_date.c"
        "${_japic_espruino_source_dir}/src/jswrap_error.c"
        "${_japic_espruino_source_dir}/src/jswrap_functions.c"
        "${_japic_espruino_source_dir}/src/jswrap_json.c"
        "${_japic_espruino_source_dir}/src/jswrap_number.c"
        "${_japic_espruino_source_dir}/src/jswrap_object.c"
        "${_japic_espruino_source_dir}/src/jswrap_regexp.c"
        "${_japic_espruino_source_dir}/src/jswrap_string.c"
        "${_japic_espruino_source_dir}/src/jswrap_modules.c"
        "${_japic_espruino_source_dir}/src/jswrap_math.c"
        "${_japic_espruino_source_dir}/libs/compression/jswrap_heatshrink.c"
        "${JAPIC_SOURCE_DIR}/engines/adapter_espruino.cpp")
    add_dependencies(japic_espruino japic_espruino_generate)
    target_include_directories(japic_espruino PUBLIC
        "${JAPIC_SOURCE_DIR}/include"
        "${_japic_espruino_generated_dir}"
        "${_japic_espruino_generated_dir}/bin"
        "${_japic_espruino_generated_dir}/gen"
        "${_japic_espruino_source_dir}"
        "${_japic_espruino_source_dir}/gen"
        "${_japic_espruino_source_dir}/src"
        "${_japic_espruino_source_dir}/targets/embed")
    target_include_directories(japic_espruino PUBLIC
        "${_japic_espruino_source_dir}/libs/compression/heatshrink")
    target_include_directories(japic_espruino PUBLIC
        "${_japic_espruino_source_dir}/libs/compression")
    target_link_libraries(japic_espruino PUBLIC japic_direct japic_loader)
    target_compile_features(japic_espruino PUBLIC cxx_std_17)
    target_compile_definitions(japic_espruino PRIVATE
        ESPR_EMBED=1 EMBEDDED=1 JSVAR_FORCE_16_BYTE=1
        USE_CALLFUNCTION_HACK=1 JSVAR_MALLOC=1 USE_TAB_COMPLETE=1
        USE_HEATSHRINK=1 jsvNewFromPin=jsvNewFromInteger JSV_PIN=JSV_INTEGER)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(japic_espruino PRIVATE
            "-include${_japic_espruino_generated_h}")
    endif()
    if(WIN32)
        target_compile_definitions(japic_espruino PRIVATE __WORDSIZE=64)
    endif()
    if(UNIX)
        target_link_libraries(japic_espruino PUBLIC m)
    endif()

    if(JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
        add_executable(japic_ipc_worker_espruino
            "${JAPIC_SOURCE_DIR}/examples/japic_ipc_worker_espruino.cpp")
        target_include_directories(japic_ipc_worker_espruino PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_espruino_generated_dir}"
            "${_japic_espruino_source_dir}"
            "${_japic_espruino_source_dir}/gen"
            "${_japic_espruino_source_dir}/src"
            "${_japic_espruino_source_dir}/targets/embed")
        target_link_libraries(japic_ipc_worker_espruino PRIVATE
            japic_ipc_worker_runtime japic_espruino)
        target_compile_features(japic_ipc_worker_espruino PRIVATE cxx_std_17)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_CLI)
        add_executable(japic_espruino_cli
            "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c"
            "${JAPIC_SOURCE_DIR}/examples/japic_espruino_cli.cpp")
        target_include_directories(japic_espruino_cli PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/cli"
            "${_japic_espruino_generated_dir}")
        target_link_libraries(japic_espruino_cli PRIVATE japic_espruino)
        if(JAPIC_STD_LIBRARIES)
            target_link_libraries(japic_espruino_cli PRIVATE ${JAPIC_STD_LIBRARIES})
        endif()
        if(JAPIC_BUNDLE_STD_FS)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_FS)
        endif()
        if(JAPIC_BUNDLE_STD_PATH)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_PATH)
        endif()
        if(JAPIC_BUNDLE_STD_NET)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_NET)
        endif()
        if(JAPIC_BUNDLE_STD_ENV)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_ENV)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_BASE64)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_PROCESS)
        endif()
        if(JAPIC_BUNDLE_STD_TIME)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_TIME)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING)
            target_compile_definitions(japic_espruino_cli PRIVATE JAPIC_CLI_HAS_STD_ENCODING)
        endif()
        target_compile_features(japic_espruino_cli PRIVATE c_std_99 cxx_std_17)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_EXAMPLES)
        add_executable(japic_espruino_smoke
            "${JAPIC_SOURCE_DIR}/tests/test_espruino_init.cpp")
        target_include_directories(japic_espruino_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_espruino_generated_dir}")
        target_link_libraries(japic_espruino_smoke PRIVATE japic_espruino)
        target_compile_features(japic_espruino_smoke PRIVATE cxx_std_17)
        if(JAPIC_BUNDLE_STD_NET AND TARGET japic_std_net)
            add_executable(japic_espruino_std_net_smoke
                "${JAPIC_SOURCE_DIR}/examples/espruino_std_net_smoke.cpp")
            target_include_directories(japic_espruino_std_net_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include"
                "${_japic_espruino_generated_dir}")
            target_link_libraries(japic_espruino_std_net_smoke PRIVATE
                japic_espruino japic_std_net)
            target_compile_features(japic_espruino_std_net_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_std_base64)
            add_executable(japic_espruino_std_base64_smoke
                "${JAPIC_SOURCE_DIR}/examples/espruino_std_base64_smoke.cpp")
            target_include_directories(japic_espruino_std_base64_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${_japic_espruino_generated_dir}")
            target_link_libraries(japic_espruino_std_base64_smoke PRIVATE japic_espruino japic_std_base64)
            target_compile_features(japic_espruino_std_base64_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_std_process)
            add_executable(japic_espruino_std_process_smoke
                "${JAPIC_SOURCE_DIR}/examples/espruino_std_process_smoke.cpp")
            target_include_directories(japic_espruino_std_process_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${_japic_espruino_generated_dir}")
            target_link_libraries(japic_espruino_std_process_smoke PRIVATE japic_espruino japic_std_process)
            target_compile_features(japic_espruino_std_process_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_std_encoding)
            add_executable(japic_espruino_std_encoding_smoke
                "${JAPIC_SOURCE_DIR}/examples/espruino_std_encoding_smoke.cpp")
            target_include_directories(japic_espruino_std_encoding_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${_japic_espruino_generated_dir}")
            target_link_libraries(japic_espruino_std_encoding_smoke PRIVATE japic_espruino japic_std_encoding)
            target_compile_features(japic_espruino_std_encoding_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_std_time)
            add_executable(japic_espruino_std_time_smoke "${JAPIC_SOURCE_DIR}/examples/espruino_std_time_smoke.cpp")
            target_include_directories(japic_espruino_std_time_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${_japic_espruino_generated_dir}")
            target_link_libraries(japic_espruino_std_time_smoke PRIVATE japic_espruino japic_std_time)
            target_compile_features(japic_espruino_std_time_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_std_env)
            add_executable(japic_espruino_std_env_smoke
                "${JAPIC_SOURCE_DIR}/examples/espruino_std_env_smoke.cpp")
            target_include_directories(japic_espruino_std_env_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include"
                "${_japic_espruino_generated_dir}")
            target_link_libraries(japic_espruino_std_env_smoke PRIVATE
                japic_espruino japic_std_env)
            target_compile_features(japic_espruino_std_env_smoke PRIVATE cxx_std_17)
        endif()
    endif()
endif()
