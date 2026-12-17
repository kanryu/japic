option(JAPIC_ENABLE_DUKTAPE "Build and bundle Duktape" OFF)
option(JAPIC_FETCH_DUKTAPE "Fetch Duktape from GitHub when no source dir is supplied" OFF)
set(JAPIC_DUKTAPE_SOURCE_DIR "" CACHE PATH
    "Path to a Duktape source tree containing src/duktape.c and src/duktape.h")
set(JAPIC_DUKTAPE_GIT_REPOSITORY "https://github.com/svaarala/duktape.git" CACHE STRING
    "Duktape Git repository used by JAPIC_FETCH_DUKTAPE")
set(JAPIC_DUKTAPE_GIT_TAG "v2.7.0" CACHE STRING
    "Duktape Git ref used by JAPIC_FETCH_DUKTAPE")
set(JAPIC_DUKTAPE_URL "https://github.com/svaarala/duktape/releases/download/v2.7.0/duktape-2.7.0.tar.xz" CACHE STRING
    "Duktape release archive used by JAPIC_FETCH_DUKTAPE")

if(JAPIC_ENABLE_DUKTAPE)
    set(_japic_duktape_source_dir "${JAPIC_DUKTAPE_SOURCE_DIR}")
    if(NOT _japic_duktape_source_dir AND JAPIC_FETCH_DUKTAPE)
        include(FetchContent)
        FetchContent_Declare(japic_duktape_src
            URL "${JAPIC_DUKTAPE_URL}")
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_duktape_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_duktape_source_dir "${japic_duktape_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_duktape_source_dir)
        message(FATAL_ERROR
            "JAPIC_ENABLE_DUKTAPE=ON requires JAPIC_DUKTAPE_SOURCE_DIR or JAPIC_FETCH_DUKTAPE=ON")
    endif()
    if(NOT EXISTS "${_japic_duktape_source_dir}/src/duktape.c" OR
       NOT EXISTS "${_japic_duktape_source_dir}/src/duktape.h")
        message(FATAL_ERROR "Duktape source tree must contain src/duktape.c and src/duktape.h")
    endif()

    add_library(japic_duktape STATIC
        "${_japic_duktape_source_dir}/src/duktape.c"
        "${JAPIC_SOURCE_DIR}/engines/adapter_duktape.c")
    target_include_directories(japic_duktape PUBLIC
        "${JAPIC_SOURCE_DIR}/include"
        "${_japic_duktape_source_dir}/src")
    target_link_libraries(japic_duktape PUBLIC japic_direct japic_loader)
    if(UNIX)
        find_library(JAPIC_DUKTAPE_MATH_LIBRARY m)
        if(JAPIC_DUKTAPE_MATH_LIBRARY)
            target_link_libraries(japic_duktape PUBLIC
                "${JAPIC_DUKTAPE_MATH_LIBRARY}")
        endif()
    endif()
    if(JAPIC_BUILD_EXAMPLES)
        target_link_libraries(japic_duktape PUBLIC japic_demo_plugin)
    endif()
    target_compile_features(japic_duktape PUBLIC c_std_99)

    if(JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
        add_executable(japic_ipc_worker_duktape
            "${JAPIC_SOURCE_DIR}/examples/japic_ipc_worker_duktape.c")
        target_include_directories(japic_ipc_worker_duktape PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${_japic_duktape_source_dir}/src")
        target_link_libraries(japic_ipc_worker_duktape PRIVATE
            japic_ipc_worker_runtime japic_duktape)
        target_compile_features(japic_ipc_worker_duktape PRIVATE c_std_99)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_CLI)
        add_executable(japic_duktape_cli
            "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c"
            "${JAPIC_SOURCE_DIR}/examples/japic_duktape_cli.c")
        target_include_directories(japic_duktape_cli PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/cli")
        target_link_libraries(japic_duktape_cli PRIVATE japic_duktape
            ${JAPIC_STD_LIBRARIES})
        if(JAPIC_BUNDLE_STD_FS)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_FS)
        endif()
        if(JAPIC_BUNDLE_STD_PATH)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_PATH)
        endif()
        if(JAPIC_BUNDLE_STD_NET)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_NET)
        endif()
        if(JAPIC_BUNDLE_STD_ENV)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_ENV)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_BASE64)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_PROCESS)
        endif()
        if(JAPIC_BUNDLE_STD_TIME)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_TIME)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING)
            target_compile_definitions(japic_duktape_cli PRIVATE JAPIC_CLI_HAS_STD_ENCODING)
        endif()
        target_compile_features(japic_duktape_cli PRIVATE c_std_99)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_EXAMPLES)
        add_executable(japic_duktape_smoke
            "${JAPIC_SOURCE_DIR}/examples/duktape_smoke.c")
        target_include_directories(japic_duktape_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_duktape_smoke PRIVATE japic_duktape)
        target_compile_features(japic_duktape_smoke PRIVATE c_std_99)
        add_executable(japic_duktape_fs_smoke
            "${JAPIC_SOURCE_DIR}/examples/duktape_fs_smoke.c")
        target_include_directories(japic_duktape_fs_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_duktape_fs_smoke PRIVATE japic_duktape)
        target_compile_features(japic_duktape_fs_smoke PRIVATE c_std_99)
        add_executable(japic_duktape_net_smoke "${JAPIC_SOURCE_DIR}/examples/duktape_net_smoke.c")
        target_include_directories(japic_duktape_net_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_duktape_net_smoke PRIVATE japic_duktape)
        target_compile_features(japic_duktape_net_smoke PRIVATE c_std_99)
        if(JAPIC_BUNDLE_STD_FS AND TARGET japic_std_fs)
            add_executable(japic_duktape_std_fs_smoke
                "${JAPIC_SOURCE_DIR}/examples/duktape_std_fs_smoke.c")
            target_include_directories(japic_duktape_std_fs_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_fs_smoke PRIVATE
                japic_duktape japic_std_fs)
            target_compile_features(japic_duktape_std_fs_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_std_path)
            add_executable(japic_duktape_std_path_smoke
                "${JAPIC_SOURCE_DIR}/examples/duktape_std_path_smoke.c")
            target_include_directories(japic_duktape_std_path_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_path_smoke PRIVATE japic_duktape japic_std_path)
            target_compile_features(japic_duktape_std_path_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_NET AND TARGET japic_std_net)
            add_executable(japic_duktape_std_net_smoke
                "${JAPIC_SOURCE_DIR}/examples/duktape_std_net_smoke.c")
            target_include_directories(japic_duktape_std_net_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_net_smoke PRIVATE japic_duktape japic_std_net)
            target_compile_features(japic_duktape_std_net_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_std_env)
            add_executable(japic_duktape_std_env_smoke "${JAPIC_SOURCE_DIR}/examples/duktape_std_env_smoke.c")
            target_include_directories(japic_duktape_std_env_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_env_smoke PRIVATE japic_duktape japic_std_env)
            target_compile_features(japic_duktape_std_env_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_std_base64)
            add_executable(japic_duktape_std_base64_smoke "${JAPIC_SOURCE_DIR}/examples/duktape_std_base64_smoke.c")
            target_include_directories(japic_duktape_std_base64_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_base64_smoke PRIVATE japic_duktape japic_std_base64)
            target_compile_features(japic_duktape_std_base64_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_std_process)
            add_executable(japic_duktape_std_process_smoke
                "${JAPIC_SOURCE_DIR}/examples/duktape_std_process_smoke.c")
            target_include_directories(japic_duktape_std_process_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_process_smoke PRIVATE japic_duktape japic_std_process)
            target_compile_features(japic_duktape_std_process_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_std_encoding)
            add_executable(japic_duktape_std_encoding_smoke
                "${JAPIC_SOURCE_DIR}/examples/duktape_std_encoding_smoke.c")
            target_include_directories(japic_duktape_std_encoding_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_encoding_smoke PRIVATE japic_duktape japic_std_encoding)
            target_compile_features(japic_duktape_std_encoding_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_std_time)
            add_executable(japic_duktape_std_time_smoke "${JAPIC_SOURCE_DIR}/examples/duktape_std_time_smoke.c")
            target_include_directories(japic_duktape_std_time_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_duktape_std_time_smoke PRIVATE japic_duktape japic_std_time)
            target_compile_features(japic_duktape_std_time_smoke PRIVATE c_std_99)
        endif()
    endif()
endif()
