option(JAPIC_ENABLE_QUICKJS "Build and bundle QuickJS" OFF)
option(JAPIC_FETCH_QUICKJS "Fetch QuickJS from GitHub when no source dir is supplied" OFF)
set(JAPIC_QUICKJS_SOURCE_DIR "" CACHE PATH
    "Path to a QuickJS source tree containing quickjs.c and quickjs.h")
set(JAPIC_QUICKJS_GIT_REPOSITORY "https://github.com/bellard/quickjs.git" CACHE STRING
    "QuickJS Git repository used by JAPIC_FETCH_QUICKJS")
set(JAPIC_QUICKJS_GIT_TAG "master" CACHE STRING
    "QuickJS Git ref used by JAPIC_FETCH_QUICKJS; pin a commit for reproducible builds")

if(JAPIC_ENABLE_QUICKJS AND JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
    set(_japic_quickjs_source_dir "${JAPIC_QUICKJS_SOURCE_DIR}")
    if(NOT _japic_quickjs_source_dir AND JAPIC_FETCH_QUICKJS)
        include(FetchContent)
        FetchContent_Declare(japic_quickjs_src
            GIT_REPOSITORY "${JAPIC_QUICKJS_GIT_REPOSITORY}"
            GIT_TAG "${JAPIC_QUICKJS_GIT_TAG}" GIT_SHALLOW TRUE)
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_quickjs_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_quickjs_source_dir "${japic_quickjs_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_quickjs_source_dir)
        message(FATAL_ERROR "IPC_SANDBOX QuickJS requires JAPIC_QUICKJS_SOURCE_DIR or JAPIC_FETCH_QUICKJS=ON")
    endif()
    add_library(japic_quickjs_engine STATIC
        "${_japic_quickjs_source_dir}/quickjs.c"
        "${_japic_quickjs_source_dir}/dtoa.c"
        "${_japic_quickjs_source_dir}/libregexp.c"
        "${_japic_quickjs_source_dir}/libunicode.c"
        "${_japic_quickjs_source_dir}/cutils.c"
        "${JAPIC_SOURCE_DIR}/engines/adapter_quickjs.c"
        "${JAPIC_SOURCE_DIR}/engines/quickjs_bundle.c"
        "${JAPIC_SOURCE_DIR}/examples/japic_env_module.c")
    target_include_directories(japic_quickjs_engine PUBLIC
        "${JAPIC_SOURCE_DIR}/include" "${_japic_quickjs_source_dir}")
    target_compile_features(japic_quickjs_engine PUBLIC c_std_99)
    target_compile_definitions(japic_quickjs_engine PRIVATE CONFIG_VERSION="japic")
    if(UNIX)
        find_library(JAPIC_QUICKJS_MATH_LIBRARY m)
        if(JAPIC_QUICKJS_MATH_LIBRARY)
            target_link_libraries(japic_quickjs_engine PUBLIC
                "${JAPIC_QUICKJS_MATH_LIBRARY}")
        endif()
    endif()
    add_executable(japic_ipc_worker_quickjs
        "${JAPIC_SOURCE_DIR}/examples/japic_ipc_worker_quickjs.c")
    target_include_directories(japic_ipc_worker_quickjs PRIVATE
        "${JAPIC_SOURCE_DIR}/include" "${_japic_quickjs_source_dir}")
    target_link_libraries(japic_ipc_worker_quickjs PRIVATE japic_ipc_worker_runtime
        japic_quickjs_engine japic_direct japic_loader)
    target_compile_features(japic_ipc_worker_quickjs PRIVATE c_std_99)
    return()
endif()

if(JAPIC_ENABLE_QUICKJS)
    set(_japic_quickjs_source_dir "${JAPIC_QUICKJS_SOURCE_DIR}")
    if(NOT _japic_quickjs_source_dir AND JAPIC_FETCH_QUICKJS)
        include(FetchContent)
        FetchContent_Declare(japic_quickjs_src
            GIT_REPOSITORY "${JAPIC_QUICKJS_GIT_REPOSITORY}"
            GIT_TAG "${JAPIC_QUICKJS_GIT_TAG}"
            GIT_SHALLOW TRUE)
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_quickjs_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_quickjs_source_dir "${japic_quickjs_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_quickjs_source_dir)
        message(FATAL_ERROR
            "JAPIC_ENABLE_QUICKJS=ON requires JAPIC_QUICKJS_SOURCE_DIR or JAPIC_FETCH_QUICKJS=ON")
    endif()
    foreach(_japic_quickjs_file quickjs.c dtoa.c libregexp.c libunicode.c cutils.c)
        if(NOT EXISTS "${_japic_quickjs_source_dir}/${_japic_quickjs_file}")
            message(FATAL_ERROR
                "Missing QuickJS source: ${_japic_quickjs_source_dir}/${_japic_quickjs_file}")
        endif()
    endforeach()

    add_library(japic_quickjs STATIC
        "${_japic_quickjs_source_dir}/quickjs.c"
        "${_japic_quickjs_source_dir}/dtoa.c"
        "${_japic_quickjs_source_dir}/libregexp.c"
        "${_japic_quickjs_source_dir}/libunicode.c"
        "${_japic_quickjs_source_dir}/cutils.c"
        "${JAPIC_SOURCE_DIR}/examples/japic_env_module.c"
        "${JAPIC_SOURCE_DIR}/engines/quickjs_bundle.c"
        "${JAPIC_SOURCE_DIR}/engines/adapter_quickjs.c")
    target_include_directories(japic_quickjs PUBLIC
        "${JAPIC_SOURCE_DIR}/include"
        "${_japic_quickjs_source_dir}")
    target_link_libraries(japic_quickjs PUBLIC japic_direct japic_loader)
    if(UNIX)
        find_library(JAPIC_QUICKJS_MATH_LIBRARY m)
        if(JAPIC_QUICKJS_MATH_LIBRARY)
            target_link_libraries(japic_quickjs PUBLIC
                "${JAPIC_QUICKJS_MATH_LIBRARY}")
        endif()
    endif()
    if(JAPIC_BUILD_EXAMPLES)
        target_link_libraries(japic_quickjs PUBLIC japic_demo_plugin)
    endif()
    target_compile_features(japic_quickjs PUBLIC c_std_99)
    target_compile_definitions(japic_quickjs PRIVATE CONFIG_VERSION="japic")

    if(JAPIC_BUILD_CLI)
        add_executable(japic_quickjs_cli
            "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c"
            "${JAPIC_SOURCE_DIR}/examples/japic_quickjs_cli.c")
        target_include_directories(japic_quickjs_cli PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/cli")
        target_link_libraries(japic_quickjs_cli PRIVATE japic_quickjs
            ${JAPIC_STD_LIBRARIES})
        if(JAPIC_BUNDLE_STD_FS)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_FS)
        endif()
        if(JAPIC_BUNDLE_STD_PATH)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_PATH)
        endif()
        if(JAPIC_BUNDLE_STD_NET)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_NET)
        endif()
        if(JAPIC_BUNDLE_STD_ENV)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_ENV)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_BASE64)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_PROCESS)
        endif()
        if(JAPIC_BUNDLE_STD_TIME)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_TIME)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING)
            target_compile_definitions(japic_quickjs_cli PRIVATE JAPIC_CLI_HAS_STD_ENCODING)
        endif()
        target_compile_features(japic_quickjs_cli PRIVATE c_std_99)
    endif()

    if(JAPIC_BUILD_EXAMPLES)
        add_executable(japic_quickjs_smoke "${JAPIC_SOURCE_DIR}/examples/quickjs_smoke.c")
        target_include_directories(japic_quickjs_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_quickjs_smoke PRIVATE japic_quickjs)
        target_compile_features(japic_quickjs_smoke PRIVATE c_std_99)
        add_executable(japic_quickjs_fs_smoke
            "${JAPIC_SOURCE_DIR}/examples/quickjs_fs_smoke.c")
        target_include_directories(japic_quickjs_fs_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_quickjs_fs_smoke PRIVATE japic_quickjs)
        target_compile_features(japic_quickjs_fs_smoke PRIVATE c_std_99)
        add_executable(japic_quickjs_net_smoke "${JAPIC_SOURCE_DIR}/examples/quickjs_net_smoke.c")
        target_include_directories(japic_quickjs_net_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_quickjs_net_smoke PRIVATE japic_quickjs)
        target_compile_features(japic_quickjs_net_smoke PRIVATE c_std_99)
        if(JAPIC_BUNDLE_STD_FS AND TARGET japic_std_fs)
            add_executable(japic_quickjs_std_fs_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_fs_smoke.c")
            target_include_directories(japic_quickjs_std_fs_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_fs_smoke PRIVATE
                japic_quickjs japic_std_fs)
            target_compile_features(japic_quickjs_std_fs_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_std_path)
            add_executable(japic_quickjs_std_path_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_path_smoke.c")
            target_include_directories(japic_quickjs_std_path_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_path_smoke PRIVATE
                japic_quickjs japic_std_path)
            target_compile_features(japic_quickjs_std_path_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_NET AND TARGET japic_std_net)
            add_executable(japic_quickjs_std_net_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_net_smoke.c")
            target_include_directories(japic_quickjs_std_net_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_net_smoke PRIVATE
                japic_quickjs japic_std_net)
            target_compile_features(japic_quickjs_std_net_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_std_env)
            add_executable(japic_quickjs_std_env_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_env_smoke.c")
            target_include_directories(japic_quickjs_std_env_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_env_smoke PRIVATE
                japic_quickjs japic_std_env)
            target_compile_features(japic_quickjs_std_env_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_std_base64)
            add_executable(japic_quickjs_std_base64_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_base64_smoke.c")
            target_include_directories(japic_quickjs_std_base64_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_base64_smoke PRIVATE
                japic_quickjs japic_std_base64)
            target_compile_features(japic_quickjs_std_base64_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_std_process)
            add_executable(japic_quickjs_std_process_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_process_smoke.c")
            target_include_directories(japic_quickjs_std_process_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_process_smoke PRIVATE
                japic_quickjs japic_std_process)
            target_compile_features(japic_quickjs_std_process_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_std_time)
            add_executable(japic_quickjs_std_time_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_time_smoke.c")
            target_include_directories(japic_quickjs_std_time_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_time_smoke PRIVATE
                japic_quickjs japic_std_time)
            target_compile_features(japic_quickjs_std_time_smoke PRIVATE c_std_99)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_std_encoding)
            add_executable(japic_quickjs_std_encoding_smoke
                "${JAPIC_SOURCE_DIR}/examples/quickjs_std_encoding_smoke.c")
            target_include_directories(japic_quickjs_std_encoding_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_quickjs_std_encoding_smoke PRIVATE
                japic_quickjs japic_std_encoding)
            target_compile_features(japic_quickjs_std_encoding_smoke PRIVATE c_std_99)
        endif()
    endif()
endif()
