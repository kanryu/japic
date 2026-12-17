option(JAPIC_ENABLE_XS "Build and bundle Moddable XS" OFF)
option(JAPIC_FETCH_XS "Fetch Moddable XS from GitHub when no source dir is supplied" OFF)
set(JAPIC_XS_SOURCE_DIR "" CACHE PATH
    "Path to a Moddable repository containing xs/includes, xs/sources, and xs/platforms")
set(JAPIC_XS_GIT_REPOSITORY
    "https://github.com/Moddable-OpenSource/moddable.git" CACHE STRING
    "Moddable repository used by JAPIC_FETCH_XS")
set(JAPIC_XS_GIT_TAG "public" CACHE STRING
    "Moddable Git ref used by JAPIC_FETCH_XS")

if(JAPIC_ENABLE_XS)
    set(_japic_xs_source_dir "${JAPIC_XS_SOURCE_DIR}")
    if(NOT _japic_xs_source_dir AND JAPIC_FETCH_XS)
        include(FetchContent)
        FetchContent_Declare(japic_xs_src
            GIT_REPOSITORY "${JAPIC_XS_GIT_REPOSITORY}"
            GIT_TAG "${JAPIC_XS_GIT_TAG}"
            GIT_SHALLOW TRUE)
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_xs_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_xs_source_dir "${japic_xs_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_xs_source_dir)
        message(FATAL_ERROR
            "JAPIC_ENABLE_XS=ON requires JAPIC_XS_SOURCE_DIR or JAPIC_FETCH_XS=ON")
    endif()

    set(_japic_xs_include_dir "${_japic_xs_source_dir}/xs/includes")
    set(_japic_xs_source_dir_core "${_japic_xs_source_dir}/xs/sources")
    if(WIN32)
        set(_japic_xs_platform_source "${_japic_xs_source_dir}/xs/platforms/win_xs.c")
        set(_japic_xs_platform_header "win_xs.h")
    elseif(UNIX)
        set(_japic_xs_platform_source "${_japic_xs_source_dir}/xs/platforms/lin_xs.c")
        set(_japic_xs_platform_header "lin_xs.h")
    else()
        message(FATAL_ERROR "Moddable XS is not configured for this platform")
    endif()
    if(NOT EXISTS "${_japic_xs_include_dir}/xs.h" OR
       NOT EXISTS "${_japic_xs_source_dir_core}/xsAll.h" OR
       NOT EXISTS "${_japic_xs_platform_source}")
        message(FATAL_ERROR "JAPIC_XS_SOURCE_DIR does not contain a supported XS source tree")
    endif()

    file(GLOB _japic_xs_core_sources CONFIGURE_DEPENDS
        "${_japic_xs_source_dir_core}/*.c")
    add_library(japic_xs STATIC
        ${_japic_xs_core_sources}
        "${_japic_xs_platform_source}"
        "${JAPIC_SOURCE_DIR}/engines/adapter_xs.c")
    target_include_directories(japic_xs PUBLIC
        "${JAPIC_SOURCE_DIR}/include"
        "${_japic_xs_include_dir}"
        "${_japic_xs_source_dir_core}"
        "${_japic_xs_source_dir}/xs/platforms")
    target_compile_definitions(japic_xs PRIVATE
        INCLUDE_XSPLATFORM=1
        XSPLATFORM="${_japic_xs_platform_header}"
        mxUseDefaultAbort=1)
    if(WIN32 AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
        target_compile_definitions(japic_xs PRIVATE _MSC_VER=1900)
    endif()
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(japic_xs PRIVATE
            "-include${JAPIC_SOURCE_DIR}/include/japic_xs_mingw_compat.h")
    endif()
    target_compile_features(japic_xs PUBLIC c_std_99)
    target_link_libraries(japic_xs PUBLIC japic_direct japic_loader)
    if(WIN32)
        target_link_libraries(japic_xs PUBLIC ws2_32 user32 advapi32)
    elseif(UNIX)
        target_link_libraries(japic_xs PUBLIC m)
        if(CMAKE_DL_LIBS)
            target_link_libraries(japic_xs PUBLIC ${CMAKE_DL_LIBS})
        endif()
        find_package(PkgConfig QUIET)
        if(PkgConfig_FOUND)
            pkg_check_modules(JAPIC_XS_GLIB QUIET IMPORTED_TARGET gio-2.0)
        endif()
        if(TARGET PkgConfig::JAPIC_XS_GLIB)
            target_link_libraries(japic_xs PUBLIC PkgConfig::JAPIC_XS_GLIB)
        else()
            message(FATAL_ERROR "Moddable XS on Unix requires gio-2.0 development files")
        endif()
    endif()

    if(JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
        add_executable(japic_ipc_worker_xs
            "${JAPIC_SOURCE_DIR}/examples/japic_ipc_worker_xs.c")
        target_include_directories(japic_ipc_worker_xs PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_xs_include_dir}"
            "${_japic_xs_source_dir_core}"
            "${_japic_xs_source_dir}/xs/platforms")
        target_link_libraries(japic_ipc_worker_xs PRIVATE
            japic_ipc_worker_runtime japic_xs)
        target_compile_features(japic_ipc_worker_xs PRIVATE c_std_99)
    endif()
    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_CLI)
        add_executable(japic_xs_cli
            "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c"
            "${JAPIC_SOURCE_DIR}/examples/japic_xs_cli.c")
        target_include_directories(japic_xs_cli PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${JAPIC_SOURCE_DIR}/cli"
            "${_japic_xs_include_dir}"
            "${_japic_xs_source_dir_core}"
            "${_japic_xs_source_dir}/xs/platforms")
        target_link_libraries(japic_xs_cli PRIVATE japic_xs ${JAPIC_STD_LIBRARIES})
        target_compile_features(japic_xs_cli PRIVATE c_std_99)
        if(JAPIC_BUNDLE_STD_FS)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_FS)
        endif()
        if(JAPIC_BUNDLE_STD_PATH)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_PATH)
        endif()
        if(JAPIC_BUNDLE_STD_NET)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_NET)
        endif()
        if(JAPIC_BUNDLE_STD_ENV)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_ENV)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_BASE64)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_PROCESS)
        endif()
        if(JAPIC_BUNDLE_STD_TIME)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_TIME)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING)
            target_compile_definitions(japic_xs_cli PRIVATE JAPIC_CLI_HAS_STD_ENCODING)
        endif()
        if(BUILD_TESTING)
            add_test(NAME japic.xs_cli COMMAND japic_xs_cli --eval "1 + 1")
            if(JAPIC_BUNDLE_STD_NET)
                add_test(NAME japic.xs_cli_bundle_net
                         COMMAND japic_xs_cli --bundle std/net
                                 --eval "typeof japicStdNet === 'object'")
            endif()
            if(JAPIC_BUNDLE_STD_FS)
                add_test(NAME japic.xs_cli_bundle_fs
                         COMMAND japic_xs_cli --bundle std/fs
                                 --eval "typeof japicStdFs === 'object'")
            endif()
            if(JAPIC_BUNDLE_STD_PATH)
                add_test(NAME japic.xs_cli_bundle_path
                         COMMAND japic_xs_cli --bundle std/path
                                 --eval "typeof japicStdPath === 'object'")
            endif()
            if(JAPIC_BUNDLE_STD_ENV)
                add_test(NAME japic.xs_cli_bundle_env
                         COMMAND japic_xs_cli --bundle std/env
                                 --eval "typeof japicStdEnv === 'object'")
            endif()
            if(JAPIC_BUNDLE_STD_BASE64)
                add_test(NAME japic.xs_cli_bundle_base64
                         COMMAND japic_xs_cli --bundle std/base64
                                 --eval "typeof japicStdBase64 === 'object'")
            endif()
            if(JAPIC_BUNDLE_STD_PROCESS)
                add_test(NAME japic.xs_cli_bundle_process
                         COMMAND japic_xs_cli --bundle std/process
                                 --eval "typeof japicStdProcess === 'object'")
            endif()
            if(JAPIC_BUNDLE_STD_TIME)
                add_test(NAME japic.xs_cli_bundle_time
                         COMMAND japic_xs_cli --bundle std/time
                                 --eval "typeof japicStdTime === 'object'")
            endif()
            if(JAPIC_BUNDLE_STD_ENCODING)
                add_test(NAME japic.xs_cli_bundle_encoding
                         COMMAND japic_xs_cli --bundle std/encoding
                                 --eval "typeof japicStdEncoding === 'object'")
            endif()
            if(TARGET japic_demo_shared)
                add_test(NAME japic.xs_cli_plugin
                         COMMAND japic_xs_cli --plugin
                                 "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "typeof japicPlugin === 'object' && typeof japicPlugins === 'object'")
                if(TARGET japic_fs_shared)
                    add_test(NAME japic.xs_cli_multi_plugin
                             COMMAND japic_xs_cli
                                     --plugin "$<TARGET_FILE:japic_demo_shared>"
                                     --plugin "$<TARGET_FILE:japic_fs_shared>"
                                     --eval "typeof japicPlugins['japic-demo'] === 'object' && typeof japicPlugins['japic-fs'] === 'object'")
                endif()
            endif()
            add_test(NAME japic.xs_cli_unknown_bundle
                     COMMAND japic_xs_cli --bundle std/unknown
                             --eval "1 + 1")
            set_tests_properties(japic.xs_cli_unknown_bundle
                PROPERTIES WILL_FAIL TRUE)
            add_test(NAME japic.xs_cli_missing_plugin
                     COMMAND japic_xs_cli --plugin
                             "${CMAKE_CURRENT_BINARY_DIR}/missing-japic-plugin.dll"
                             --eval "1 + 1")
            set_tests_properties(japic.xs_cli_missing_plugin
                PROPERTIES WILL_FAIL TRUE)
            if(TARGET japic_demo_shared)
                add_test(NAME japic.xs_cli_plugin_limit
                         COMMAND japic_xs_cli
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "1 + 1")
                set_tests_properties(japic.xs_cli_plugin_limit
                    PROPERTIES WILL_FAIL TRUE)
            endif()
            if(NOT JAPIC_BUNDLE_STD_NET)
                add_test(NAME japic.xs_cli_disabled_bundle
                         COMMAND japic_xs_cli --bundle std/net
                                 --eval "1 + 1")
                set_tests_properties(japic.xs_cli_disabled_bundle
                    PROPERTIES WILL_FAIL TRUE)
            endif()
        endif()
    endif()
    if(JAPIC_BUILD_EXAMPLES)
        add_executable(japic_xs_init_test
            "${JAPIC_SOURCE_DIR}/tests/test_xs_init.c")
        target_include_directories(japic_xs_init_test PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_xs_include_dir}"
            "${_japic_xs_source_dir_core}"
            "${_japic_xs_source_dir}/xs/platforms")
        target_link_libraries(japic_xs_init_test PRIVATE japic_xs)
        target_compile_features(japic_xs_init_test PRIVATE c_std_99)
        if(BUILD_TESTING AND JAPIC_BACKEND STREQUAL "DIRECT")
            add_test(NAME japic.xs_smoke COMMAND japic_xs_init_test)
        endif()
    endif()
endif()
