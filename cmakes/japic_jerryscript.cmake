option(JAPIC_ENABLE_JERRYSCRIPT "Build and bundle JerryScript" OFF)
option(JAPIC_FETCH_JERRYSCRIPT "Fetch JerryScript from GitHub when no source dir is supplied" OFF)
set(JAPIC_JERRYSCRIPT_SOURCE_DIR "" CACHE PATH
    "Path to a JerryScript source tree containing CMakeLists.txt")
set(JAPIC_JERRYSCRIPT_GIT_REPOSITORY
    "https://github.com/jerryscript-project/jerryscript.git" CACHE STRING
    "JerryScript Git repository used by JAPIC_FETCH_JERRYSCRIPT")
set(JAPIC_JERRYSCRIPT_GIT_TAG "master" CACHE STRING
    "JerryScript Git ref used by JAPIC_FETCH_JERRYSCRIPT")

if(JAPIC_ENABLE_JERRYSCRIPT)
    set(_japic_jerryscript_source_dir "${JAPIC_JERRYSCRIPT_SOURCE_DIR}")
    if(NOT _japic_jerryscript_source_dir AND JAPIC_FETCH_JERRYSCRIPT)
        include(FetchContent)
        FetchContent_Declare(japic_jerryscript_src
            GIT_REPOSITORY "${JAPIC_JERRYSCRIPT_GIT_REPOSITORY}"
            GIT_TAG "${JAPIC_JERRYSCRIPT_GIT_TAG}"
            GIT_SHALLOW TRUE)
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_jerryscript_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_jerryscript_source_dir "${japic_jerryscript_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_jerryscript_source_dir)
        message(FATAL_ERROR
            "JAPIC_ENABLE_JERRYSCRIPT=ON requires JAPIC_JERRYSCRIPT_SOURCE_DIR or JAPIC_FETCH_JERRYSCRIPT=ON")
    endif()

    set(JERRY_CMDLINE OFF CACHE BOOL "" FORCE)
    set(JERRY_CMDLINE_TEST OFF CACHE BOOL "" FORCE)
    set(JERRY_CMDLINE_SNAPSHOT OFF CACHE BOOL "" FORCE)
    set(JERRY_LIBFUZZER OFF CACHE BOOL "" FORCE)
    set(JERRY_EXT OFF CACHE BOOL "" FORCE)
    set(JERRY_MATH OFF CACHE BOOL "" FORCE)
    set(JERRY_PORT ON CACHE BOOL "" FORCE)
    set(UNITTESTS OFF CACHE BOOL "" FORCE)
    set(DOCTESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory("${_japic_jerryscript_source_dir}"
                     "${CMAKE_BINARY_DIR}/jerryscript" EXCLUDE_FROM_ALL)

    if(TARGET jerry-core AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
        target_compile_options(jerry-core PRIVATE
            -Wno-error=unterminated-string-initialization)
    endif()

    if(NOT TARGET jerry-core)
        message(FATAL_ERROR "JerryScript build did not define the jerry-core target")
    endif()
    add_library(japic_jerryscript STATIC
        "${JAPIC_SOURCE_DIR}/engines/adapter_jerryscript.c")
    target_include_directories(japic_jerryscript PUBLIC
        "${JAPIC_SOURCE_DIR}/include"
        "${_japic_jerryscript_source_dir}/jerry-core/include")
    target_link_libraries(japic_jerryscript PUBLIC jerry-core japic_loader)
    if(TARGET jerry-port)
        target_link_libraries(japic_jerryscript PUBLIC jerry-port)
    endif()
    if(JAPIC_BUILD_EXAMPLES)
        target_link_libraries(japic_jerryscript PUBLIC japic_demo_plugin)
    endif()
    target_compile_features(japic_jerryscript PUBLIC c_std_99)

    if(JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
        add_executable(japic_ipc_worker_jerryscript
            "${JAPIC_SOURCE_DIR}/examples/japic_ipc_worker_jerryscript.c")
        target_include_directories(japic_ipc_worker_jerryscript PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_jerryscript_source_dir}/jerry-core/include")
        target_link_libraries(japic_ipc_worker_jerryscript PRIVATE
            japic_ipc_worker_runtime japic_jerryscript)
        target_compile_features(japic_ipc_worker_jerryscript PRIVATE c_std_99)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_CLI)
        add_executable(japic_jerryscript_cli
            "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c"
            "${JAPIC_SOURCE_DIR}/examples/japic_jerryscript_cli.c")
        target_include_directories(japic_jerryscript_cli PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/cli"
            "${_japic_jerryscript_source_dir}/jerry-core/include")
        target_link_libraries(japic_jerryscript_cli PRIVATE japic_jerryscript
            ${JAPIC_STD_LIBRARIES})
        if(JAPIC_BUNDLE_STD_FS)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_FS)
        endif()
        if(JAPIC_BUNDLE_STD_PATH)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_PATH)
        endif()
        if(JAPIC_BUNDLE_STD_NET)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_NET)
        endif()
        if(JAPIC_BUNDLE_STD_ENV)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_ENV)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_BASE64)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_PROCESS)
        endif()
        if(JAPIC_BUNDLE_STD_TIME)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_TIME)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING)
            target_compile_definitions(japic_jerryscript_cli PRIVATE JAPIC_CLI_HAS_STD_ENCODING)
        endif()
        target_compile_features(japic_jerryscript_cli PRIVATE c_std_99)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_EXAMPLES)
        add_executable(japic_jerryscript_smoke
            "${JAPIC_SOURCE_DIR}/examples/jerryscript_smoke.c")
        target_include_directories(japic_jerryscript_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_jerryscript_source_dir}/jerry-core/include")
        target_link_libraries(japic_jerryscript_smoke PRIVATE japic_jerryscript)
        target_compile_features(japic_jerryscript_smoke PRIVATE c_std_99)
        add_executable(japic_jerryscript_fs_smoke
            "${JAPIC_SOURCE_DIR}/examples/jerryscript_fs_smoke.c")
        target_include_directories(japic_jerryscript_fs_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_jerryscript_source_dir}/jerry-core/include")
        target_link_libraries(japic_jerryscript_fs_smoke PRIVATE japic_jerryscript)
        target_compile_features(japic_jerryscript_fs_smoke PRIVATE c_std_99)
        add_executable(japic_jerryscript_net_smoke "${JAPIC_SOURCE_DIR}/examples/jerryscript_net_smoke.c")
        target_include_directories(japic_jerryscript_net_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${_japic_jerryscript_source_dir}/jerry-core/include")
        target_link_libraries(japic_jerryscript_net_smoke PRIVATE japic_jerryscript)
        target_compile_features(japic_jerryscript_net_smoke PRIVATE c_std_99)
        if(JAPIC_BUNDLE_STD_FS AND TARGET japic_std_fs)
            add_executable(japic_jerryscript_std_fs_smoke
                "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_fs_smoke.c")
            target_include_directories(japic_jerryscript_std_fs_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_jerryscript_std_fs_smoke PRIVATE
                japic_jerryscript japic_std_fs)
            target_compile_features(japic_jerryscript_std_fs_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_std_path)
            add_executable(japic_jerryscript_std_path_smoke
                "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_path_smoke.c")
            target_include_directories(japic_jerryscript_std_path_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_jerryscript_std_path_smoke PRIVATE japic_jerryscript japic_std_path)
            target_compile_features(japic_jerryscript_std_path_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_NET AND TARGET japic_std_net)
            add_executable(japic_jerryscript_std_net_smoke
                "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_net_smoke.c")
            target_include_directories(japic_jerryscript_std_net_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${_japic_jerryscript_source_dir}/jerry-core/include")
            target_link_libraries(japic_jerryscript_std_net_smoke PRIVATE japic_jerryscript japic_std_net)
            target_compile_features(japic_jerryscript_std_net_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_std_env)
            add_executable(japic_jerryscript_std_env_smoke "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_env_smoke.c")
            target_include_directories(japic_jerryscript_std_env_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${_japic_jerryscript_source_dir}/jerry-core/include")
            target_link_libraries(japic_jerryscript_std_env_smoke PRIVATE japic_jerryscript japic_std_env)
            target_compile_features(japic_jerryscript_std_env_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_std_base64)
            add_executable(japic_jerryscript_std_base64_smoke "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_base64_smoke.c")
            target_include_directories(japic_jerryscript_std_base64_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${_japic_jerryscript_source_dir}/jerry-core/include")
            target_link_libraries(japic_jerryscript_std_base64_smoke PRIVATE japic_jerryscript japic_std_base64)
            target_compile_features(japic_jerryscript_std_base64_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_std_process)
            add_executable(japic_jerryscript_std_process_smoke
                "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_process_smoke.c")
            target_include_directories(japic_jerryscript_std_process_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${_japic_jerryscript_source_dir}/jerry-core/include")
            target_link_libraries(japic_jerryscript_std_process_smoke PRIVATE japic_jerryscript japic_std_process)
            target_compile_features(japic_jerryscript_std_process_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_std_encoding)
            add_executable(japic_jerryscript_std_encoding_smoke
                "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_encoding_smoke.c")
            target_include_directories(japic_jerryscript_std_encoding_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${_japic_jerryscript_source_dir}/jerry-core/include")
            target_link_libraries(japic_jerryscript_std_encoding_smoke PRIVATE japic_jerryscript japic_std_encoding)
            target_compile_features(japic_jerryscript_std_encoding_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_std_time)
            add_executable(japic_jerryscript_std_time_smoke "${JAPIC_SOURCE_DIR}/examples/jerryscript_std_time_smoke.c")
            target_include_directories(japic_jerryscript_std_time_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${_japic_jerryscript_source_dir}/jerry-core/include")
            target_link_libraries(japic_jerryscript_std_time_smoke PRIVATE japic_jerryscript japic_std_time)
            target_compile_features(japic_jerryscript_std_time_smoke PRIVATE c_std_99)
        endif()
    endif()
endif()
