if(BUILD_TESTING)
    add_executable(japic_ipc_protocol_test "${JAPIC_SOURCE_DIR}/tests/test_ipc_protocol.c")
    target_include_directories(japic_ipc_protocol_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_ipc_protocol_test PRIVATE japic_ipc)
    target_compile_features(japic_ipc_protocol_test PRIVATE c_std_99)
    add_test(NAME japic.ipc_protocol COMMAND japic_ipc_protocol_test)

    add_executable(japic_ipc_transport_test "${JAPIC_SOURCE_DIR}/tests/test_ipc_transport.c")
    target_include_directories(japic_ipc_transport_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_ipc_transport_test PRIVATE japic_ipc)
    target_compile_features(japic_ipc_transport_test PRIVATE c_std_99)
    add_test(NAME japic.ipc_transport COMMAND japic_ipc_transport_test)

    add_executable(japic_ipc_rpc_test "${JAPIC_SOURCE_DIR}/tests/test_ipc_rpc.c")
    target_include_directories(japic_ipc_rpc_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_ipc_rpc_test PRIVATE japic_ipc)
    target_compile_features(japic_ipc_rpc_test PRIVATE c_std_99)
    add_test(NAME japic.ipc_rpc COMMAND japic_ipc_rpc_test)

    add_executable(japic_ipc_rpc_codec_test "${JAPIC_SOURCE_DIR}/tests/test_ipc_rpc_codec.c")
    target_include_directories(japic_ipc_rpc_codec_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_ipc_rpc_codec_test PRIVATE japic_ipc)
    target_compile_features(japic_ipc_rpc_codec_test PRIVATE c_std_99)
    add_test(NAME japic.ipc_rpc_codec COMMAND japic_ipc_rpc_codec_test)

    add_executable(japic_ipc_backend_test "${JAPIC_SOURCE_DIR}/tests/test_ipc_backend.c")
    target_include_directories(japic_ipc_backend_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_ipc_backend_test PRIVATE japic_ipc japic_direct)
    target_compile_features(japic_ipc_backend_test PRIVATE c_std_99)
    add_test(NAME japic.ipc_backend COMMAND japic_ipc_backend_test
             "$<TARGET_FILE:japic_ipc_worker>")

    add_executable(japic_ipc_process_test "${JAPIC_SOURCE_DIR}/tests/test_ipc_process.c")
    target_include_directories(japic_ipc_process_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_ipc_process_test PRIVATE japic_ipc)
    target_compile_features(japic_ipc_process_test PRIVATE c_std_99)
    add_test(NAME japic.ipc_process COMMAND japic_ipc_process_test
             "$<TARGET_FILE:japic_ipc_worker>")
    if(TARGET japic_ipc_worker_quickjs)
        add_test(NAME japic.ipc_quickjs_worker_control
                 COMMAND japic_ipc_process_test
                         "$<TARGET_FILE:japic_ipc_worker_quickjs>")
        add_executable(japic_ipc_quickjs_eval_test "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_eval.c")
        target_include_directories(japic_ipc_quickjs_eval_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_ipc_quickjs_eval_test PRIVATE japic_ipc japic_direct)
        target_compile_features(japic_ipc_quickjs_eval_test PRIVATE c_std_99)
        add_test(NAME japic.ipc_quickjs_eval COMMAND japic_ipc_quickjs_eval_test
                 "$<TARGET_FILE:japic_ipc_worker_quickjs>")
        if(TARGET japic_demo_shared)
            add_executable(japic_ipc_quickjs_plugin_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_plugin.c")
            target_include_directories(japic_ipc_quickjs_plugin_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_quickjs_plugin_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_quickjs_plugin_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_quickjs_plugin
                     COMMAND japic_ipc_quickjs_plugin_test
                             "$<TARGET_FILE:japic_ipc_worker_quickjs>"
                             "$<TARGET_FILE:japic_demo_shared>")
        endif()
        if(TARGET japic_fs_shared AND TARGET japic_net_shared)
            add_executable(japic_ipc_quickjs_permissions_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_permissions.c")
            target_include_directories(japic_ipc_quickjs_permissions_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_quickjs_permissions_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_quickjs_permissions_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_quickjs_permissions
                     COMMAND japic_ipc_quickjs_permissions_test
                             "$<TARGET_FILE:japic_ipc_worker_quickjs>"
                             "$<TARGET_FILE:japic_fs_shared>"
                             "${JAPIC_SOURCE_DIR}/examples"
                             "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt"
                             "${JAPIC_SOURCE_DIR}/CMakeLists.txt"
                             "$<TARGET_FILE:japic_net_shared>")
        endif()
    endif()
    if(TARGET japic_ipc_worker_duktape)
        add_test(NAME japic.ipc_duktape_worker_control
                 COMMAND japic_ipc_process_test
                         "$<TARGET_FILE:japic_ipc_worker_duktape>")

        add_executable(japic_ipc_duktape_eval_test
            "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_eval.c")
        target_include_directories(japic_ipc_duktape_eval_test PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_ipc_duktape_eval_test PRIVATE
            japic_ipc japic_direct)
        target_compile_features(japic_ipc_duktape_eval_test PRIVATE c_std_99)
        add_test(NAME japic.ipc_duktape_eval
                 COMMAND japic_ipc_duktape_eval_test
                         "$<TARGET_FILE:japic_ipc_worker_duktape>")

        if(TARGET japic_demo_shared)
            add_executable(japic_ipc_duktape_plugin_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_plugin.c")
            target_include_directories(japic_ipc_duktape_plugin_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_duktape_plugin_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_duktape_plugin_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_duktape_plugin
                     COMMAND japic_ipc_duktape_plugin_test
                             "$<TARGET_FILE:japic_ipc_worker_duktape>"
                             "$<TARGET_FILE:japic_demo_shared>")
        endif()

        if(TARGET japic_fs_shared AND TARGET japic_net_shared)
            add_executable(japic_ipc_duktape_permissions_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_permissions.c")
            target_include_directories(japic_ipc_duktape_permissions_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_duktape_permissions_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_duktape_permissions_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_duktape_permissions
                     COMMAND japic_ipc_duktape_permissions_test
                             "$<TARGET_FILE:japic_ipc_worker_duktape>"
                             "$<TARGET_FILE:japic_fs_shared>"
                             "${JAPIC_SOURCE_DIR}/examples"
                             "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt"
                             "${JAPIC_SOURCE_DIR}/CMakeLists.txt"
                             "$<TARGET_FILE:japic_net_shared>")
        endif()
    endif()
    if(TARGET japic_ipc_worker_jerryscript)
        add_test(NAME japic.ipc_jerryscript_worker_control
                 COMMAND japic_ipc_process_test
                         "$<TARGET_FILE:japic_ipc_worker_jerryscript>")

        add_executable(japic_ipc_jerryscript_eval_test
            "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_eval.c")
        target_include_directories(japic_ipc_jerryscript_eval_test PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_ipc_jerryscript_eval_test PRIVATE
            japic_ipc japic_direct)
        target_compile_features(japic_ipc_jerryscript_eval_test PRIVATE c_std_99)
        add_test(NAME japic.ipc_jerryscript_eval
                 COMMAND japic_ipc_jerryscript_eval_test
                         "$<TARGET_FILE:japic_ipc_worker_jerryscript>")

        if(TARGET japic_demo_shared)
            add_executable(japic_ipc_jerryscript_plugin_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_plugin.c")
            target_include_directories(japic_ipc_jerryscript_plugin_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_jerryscript_plugin_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_jerryscript_plugin_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_jerryscript_plugin
                     COMMAND japic_ipc_jerryscript_plugin_test
                             "$<TARGET_FILE:japic_ipc_worker_jerryscript>"
                             "$<TARGET_FILE:japic_demo_shared>")
        endif()

        if(TARGET japic_fs_shared AND TARGET japic_net_shared)
            add_executable(japic_ipc_jerryscript_permissions_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_permissions.c")
            target_include_directories(japic_ipc_jerryscript_permissions_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_jerryscript_permissions_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_jerryscript_permissions_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_jerryscript_permissions
                     COMMAND japic_ipc_jerryscript_permissions_test
                             "$<TARGET_FILE:japic_ipc_worker_jerryscript>"
                             "$<TARGET_FILE:japic_fs_shared>"
                             "${JAPIC_SOURCE_DIR}/examples"
                             "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt"
                             "${JAPIC_SOURCE_DIR}/CMakeLists.txt"
                             "$<TARGET_FILE:japic_net_shared>")
        endif()
    endif()
    if(TARGET japic_ipc_worker_hermes)
        add_test(NAME japic.ipc_hermes_worker_control
                 COMMAND japic_ipc_process_test
                         "$<TARGET_FILE:japic_ipc_worker_hermes>")

        add_executable(japic_ipc_hermes_eval_test
            "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_eval.c")
        target_include_directories(japic_ipc_hermes_eval_test PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_ipc_hermes_eval_test PRIVATE
            japic_ipc japic_direct)
        target_compile_features(japic_ipc_hermes_eval_test PRIVATE c_std_99)
        add_test(NAME japic.ipc_hermes_eval
                 COMMAND japic_ipc_hermes_eval_test
                         "$<TARGET_FILE:japic_ipc_worker_hermes>")

        if(TARGET japic_demo_shared)
            add_executable(japic_ipc_hermes_plugin_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_plugin.c")
            target_include_directories(japic_ipc_hermes_plugin_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_hermes_plugin_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_hermes_plugin_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_hermes_plugin
                     COMMAND japic_ipc_hermes_plugin_test
                             "$<TARGET_FILE:japic_ipc_worker_hermes>"
                             "$<TARGET_FILE:japic_demo_shared>")
        endif()

        if(TARGET japic_fs_shared AND TARGET japic_net_shared)
            add_executable(japic_ipc_hermes_permissions_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_permissions.c")
            target_include_directories(japic_ipc_hermes_permissions_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_hermes_permissions_test PRIVATE
                japic_ipc japic_direct)
            target_compile_features(japic_ipc_hermes_permissions_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_hermes_permissions
                     COMMAND japic_ipc_hermes_permissions_test
                             "$<TARGET_FILE:japic_ipc_worker_hermes>"
                             "$<TARGET_FILE:japic_fs_shared>"
                             "${JAPIC_SOURCE_DIR}/examples"
                             "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt"
                             "${JAPIC_SOURCE_DIR}/CMakeLists.txt"
                             "$<TARGET_FILE:japic_net_shared>")
        endif()
    endif()
    if(TARGET japic_ipc_worker_xs)
        add_test(NAME japic.ipc_xs_worker_control
                 COMMAND japic_ipc_process_test
                         "$<TARGET_FILE:japic_ipc_worker_xs>")

        add_executable(japic_ipc_xs_eval_test
            "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_eval.c")
        target_include_directories(japic_ipc_xs_eval_test PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_ipc_xs_eval_test PRIVATE japic_ipc japic_direct)
        target_compile_features(japic_ipc_xs_eval_test PRIVATE c_std_99)
        add_test(NAME japic.ipc_xs_eval
                 COMMAND japic_ipc_xs_eval_test
                         "$<TARGET_FILE:japic_ipc_worker_xs>")

        if(TARGET japic_demo_shared)
            add_executable(japic_ipc_xs_plugin_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_plugin.c")
            target_include_directories(japic_ipc_xs_plugin_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_xs_plugin_test PRIVATE japic_ipc japic_direct)
            target_compile_features(japic_ipc_xs_plugin_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_xs_plugin
                     COMMAND japic_ipc_xs_plugin_test
                             "$<TARGET_FILE:japic_ipc_worker_xs>"
                             "$<TARGET_FILE:japic_demo_shared>")
        endif()

        if(TARGET japic_fs_shared AND TARGET japic_net_shared)
            add_executable(japic_ipc_xs_permissions_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_permissions.c")
            target_include_directories(japic_ipc_xs_permissions_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_xs_permissions_test PRIVATE japic_ipc japic_direct)
            target_compile_features(japic_ipc_xs_permissions_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_xs_permissions
                     COMMAND japic_ipc_xs_permissions_test
                             "$<TARGET_FILE:japic_ipc_worker_xs>"
                             "$<TARGET_FILE:japic_fs_shared>"
                             "${JAPIC_SOURCE_DIR}/examples"
                             "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt"
                             "${JAPIC_SOURCE_DIR}/CMakeLists.txt"
                             "$<TARGET_FILE:japic_net_shared>")
        endif()
    endif()
    if(TARGET japic_ipc_worker_libjs)
        add_test(NAME japic.ipc_libjs_worker_control
                 COMMAND japic_ipc_process_test
                         "$<TARGET_FILE:japic_ipc_worker_libjs>")

        add_executable(japic_ipc_libjs_eval_test
            "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_eval.c")
        target_include_directories(japic_ipc_libjs_eval_test PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_ipc_libjs_eval_test PRIVATE japic_ipc japic_direct)
        target_compile_features(japic_ipc_libjs_eval_test PRIVATE c_std_99)
        add_test(NAME japic.ipc_libjs_eval
                 COMMAND japic_ipc_libjs_eval_test
                         "$<TARGET_FILE:japic_ipc_worker_libjs>")

        if(TARGET japic_demo_shared)
            add_executable(japic_ipc_libjs_plugin_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_plugin.c")
            target_include_directories(japic_ipc_libjs_plugin_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_libjs_plugin_test PRIVATE japic_ipc japic_direct)
            target_compile_features(japic_ipc_libjs_plugin_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_libjs_plugin
                     COMMAND japic_ipc_libjs_plugin_test
                             "$<TARGET_FILE:japic_ipc_worker_libjs>"
                             "$<TARGET_FILE:japic_demo_shared>")
        endif()

        if(TARGET japic_fs_shared AND TARGET japic_net_shared)
            add_executable(japic_ipc_libjs_permissions_test
                "${JAPIC_SOURCE_DIR}/tests/test_ipc_quickjs_permissions.c")
            target_include_directories(japic_ipc_libjs_permissions_test PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_ipc_libjs_permissions_test PRIVATE japic_ipc japic_direct)
            target_compile_features(japic_ipc_libjs_permissions_test PRIVATE c_std_99)
            add_test(NAME japic.ipc_libjs_permissions
                     COMMAND japic_ipc_libjs_permissions_test
                             "$<TARGET_FILE:japic_ipc_worker_libjs>"
                             "$<TARGET_FILE:japic_fs_shared>"
                             "${JAPIC_SOURCE_DIR}/examples"
                             "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt"
                             "${JAPIC_SOURCE_DIR}/CMakeLists.txt"
                             "$<TARGET_FILE:japic_net_shared>")
        endif()
    endif()

    add_executable(japic_abi_test "${JAPIC_SOURCE_DIR}/tests/test_abi.c")
    target_include_directories(japic_abi_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_abi_test PRIVATE japic_direct)
    target_compile_features(japic_abi_test PRIVATE c_std_99)
    add_test(NAME japic.abi COMMAND japic_abi_test)

    if(JAPIC_BUILD_CLI)
        add_executable(japic_cli_test "${JAPIC_SOURCE_DIR}/tests/test_cli_common.c"
                       "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c")
        target_include_directories(japic_cli_test PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/cli")
        target_link_libraries(japic_cli_test PRIVATE japic_direct)
        target_compile_features(japic_cli_test PRIVATE c_std_99)
        add_test(NAME japic.cli_common COMMAND japic_cli_test)
    endif()

    add_executable(japic_permissions_test "${JAPIC_SOURCE_DIR}/tests/test_permissions.c")
    target_include_directories(japic_permissions_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_permissions_test PRIVATE japic_direct)
    target_compile_features(japic_permissions_test PRIVATE c_std_99)
    add_test(NAME japic.permissions COMMAND japic_permissions_test)

    if(JAPIC_BUILD_EXAMPLES)
        add_executable(japic_plugin_test "${JAPIC_SOURCE_DIR}/tests/test_plugin.c")
        target_include_directories(japic_plugin_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_plugin_test PRIVATE japic_minimal_plugin)
        target_compile_features(japic_plugin_test PRIVATE c_std_99)
        add_test(NAME japic.plugin COMMAND japic_plugin_test)
        add_executable(japic_loader_test "${JAPIC_SOURCE_DIR}/tests/test_loader.c")
        target_include_directories(japic_loader_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_loader_test PRIVATE japic_loader)
        target_compile_features(japic_loader_test PRIVATE c_std_99)
        add_test(NAME japic.loader COMMAND japic_loader_test
                 "$<TARGET_FILE:japic_demo_shared>")
        if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_ENABLE_QUICKJS)
            if(JAPIC_BUILD_CLI AND TARGET japic_quickjs_cli)
                add_test(NAME japic.quickjs_cli
                         COMMAND japic_quickjs_cli --eval "1 + 1")
                add_test(NAME japic.quickjs_cli_permissions
                         COMMAND japic_quickjs_cli
                                 --allow-fs "${JAPIC_SOURCE_DIR}"
                                 --allow-net "example.com:443"
                                 --eval "1 + 1")
                add_test(NAME japic.quickjs_cli_plugin
                         COMMAND japic_quickjs_cli --plugin
                                 "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "typeof japicPlugin === 'object' && typeof japicPlugins === 'object'")
                add_test(NAME japic.quickjs_cli_plugins_multiple
                         COMMAND japic_quickjs_cli
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_fs_shared>"
                                 --eval "typeof japicPlugins['japic-demo'] === 'object' && typeof japicPlugins['japic-fs'] === 'object' && typeof japicPlugin === 'object'")
                add_test(NAME japic.quickjs_cli_plugin_missing
                         COMMAND japic_quickjs_cli --plugin
                                 "${JAPIC_BINARY_DIR}/missing-plugin.dll"
                                 --eval "1 + 1")
                set_tests_properties(japic.quickjs_cli_plugin_missing
                    PROPERTIES WILL_FAIL TRUE)
                add_test(NAME japic.quickjs_cli_plugin_partial_failure
                         COMMAND japic_quickjs_cli
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "${JAPIC_BINARY_DIR}/missing-plugin.dll"
                                 --eval "1 + 1")
                set_tests_properties(japic.quickjs_cli_plugin_partial_failure
                    PROPERTIES WILL_FAIL TRUE)
                add_test(NAME japic.quickjs_cli_plugin_limit
                         COMMAND japic_quickjs_cli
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
                set_tests_properties(japic.quickjs_cli_plugin_limit
                    PROPERTIES WILL_FAIL TRUE)
                if(JAPIC_BUNDLE_STD_FS)
                    add_test(NAME japic.quickjs_cli_bundle_fs
                             COMMAND japic_quickjs_cli --bundle std/fs
                                     --eval "typeof japicStdFs === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.quickjs_cli_bundle_path
                             COMMAND japic_quickjs_cli --bundle std/path
                                     --eval "typeof japicStdPath === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_NET)
                    add_test(NAME japic.quickjs_cli_bundle_net
                             COMMAND japic_quickjs_cli --bundle std/net
                                     --eval "typeof japicStdNet === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENV)
                    add_test(NAME japic.quickjs_cli_bundle_env
                             COMMAND japic_quickjs_cli --bundle std/env
                                     --eval "typeof japicStdEnv === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_BASE64)
                    add_test(NAME japic.quickjs_cli_bundle_base64
                             COMMAND japic_quickjs_cli --bundle std/base64
                                     --eval "typeof japicStdBase64 === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PROCESS)
                    add_test(NAME japic.quickjs_cli_bundle_process
                             COMMAND japic_quickjs_cli --bundle std/process
                                     --eval "typeof japicStdProcess === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_TIME)
                    add_test(NAME japic.quickjs_cli_bundle_time
                             COMMAND japic_quickjs_cli --bundle std/time
                                     --eval "typeof japicStdTime === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENCODING)
                    add_test(NAME japic.quickjs_cli_bundle_encoding
                             COMMAND japic_quickjs_cli --bundle std/encoding
                                     --eval "typeof japicStdEncoding === 'object'")
                endif()
                add_test(NAME japic.quickjs_cli_unknown_bundle
                         COMMAND japic_quickjs_cli --bundle std/unknown
                                 --eval "1 + 1")
                set_tests_properties(japic.quickjs_cli_unknown_bundle
                    PROPERTIES WILL_FAIL TRUE)
                if(NOT JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.quickjs_cli_disabled_bundle
                             COMMAND japic_quickjs_cli --bundle std/path
                                     --eval "1 + 1")
                    set_tests_properties(japic.quickjs_cli_disabled_bundle
                        PROPERTIES WILL_FAIL TRUE)
                endif()
                add_test(NAME japic.quickjs_cli_file
                         COMMAND japic_quickjs_cli --file
                                 "${JAPIC_SOURCE_DIR}/tests/japic_cli_fixture.js")
                add_test(NAME japic.quickjs_cli_missing_file
                         COMMAND japic_quickjs_cli --file
                                 "${JAPIC_BINARY_DIR}/japic-cli-missing.js")
                set_tests_properties(japic.quickjs_cli_missing_file
                    PROPERTIES WILL_FAIL TRUE)
                add_test(NAME japic.quickjs_cli_invalid_arguments
                         COMMAND japic_quickjs_cli --unknown)
                set_tests_properties(japic.quickjs_cli_invalid_arguments
                    PROPERTIES WILL_FAIL TRUE)
                add_test(NAME japic.quickjs_cli_eval_failure
                         COMMAND japic_quickjs_cli --eval "(")
                set_tests_properties(japic.quickjs_cli_eval_failure
                    PROPERTIES WILL_FAIL TRUE)
            endif()
            add_test(NAME japic.quickjs_smoke COMMAND japic_quickjs_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.quickjs_fs_smoke COMMAND japic_quickjs_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.quickjs_net_smoke COMMAND japic_quickjs_net_smoke "$<TARGET_FILE:japic_net_shared>")
            if(JAPIC_BUNDLE_STD_FS AND TARGET japic_quickjs_std_fs_smoke)
                add_test(NAME japic.quickjs_std_fs_smoke
                         COMMAND japic_quickjs_std_fs_smoke
                                 "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            endif()
            if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_quickjs_std_path_smoke)
                add_test(NAME japic.quickjs_std_path_smoke
                         COMMAND japic_quickjs_std_path_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_NET AND TARGET japic_quickjs_std_net_smoke)
                add_test(NAME japic.quickjs_std_net_smoke
                         COMMAND japic_quickjs_std_net_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_quickjs_std_env_smoke)
                add_test(NAME japic.quickjs_std_env_smoke
                         COMMAND japic_quickjs_std_env_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_quickjs_std_base64_smoke)
                add_test(NAME japic.quickjs_std_base64_smoke
                         COMMAND japic_quickjs_std_base64_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_quickjs_std_process_smoke)
                add_test(NAME japic.quickjs_std_process_smoke
                         COMMAND japic_quickjs_std_process_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_quickjs_std_time_smoke)
                add_test(NAME japic.quickjs_std_time_smoke
                         COMMAND japic_quickjs_std_time_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_quickjs_std_encoding_smoke)
                add_test(NAME japic.quickjs_std_encoding_smoke
                         COMMAND japic_quickjs_std_encoding_smoke)
            endif()
        endif()
        if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_ENABLE_HERMES)
            if(JAPIC_BUILD_CLI AND TARGET japic_hermes_cli)
                add_test(NAME japic.hermes_cli
                         COMMAND japic_hermes_cli --eval "1 + 1")
                add_test(NAME japic.hermes_cli_plugin
                         COMMAND japic_hermes_cli --plugin
                                 "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "typeof japicPlugin === 'object' && typeof japicPlugins === 'object'")
                if(TARGET japic_fs_shared)
                    add_test(NAME japic.hermes_cli_multi_plugin
                             COMMAND japic_hermes_cli
                                     --plugin "$<TARGET_FILE:japic_demo_shared>"
                                     --plugin "$<TARGET_FILE:japic_fs_shared>"
                                     --eval "typeof japicPlugins['japic-demo'] === 'object' && typeof japicPlugins['japic-fs'] === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_FS)
                    add_test(NAME japic.hermes_cli_bundle_fs
                             COMMAND japic_hermes_cli --bundle std/fs
                                     --eval "typeof japicStdFs === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.hermes_cli_bundle_path
                             COMMAND japic_hermes_cli --bundle std/path
                                     --eval "typeof japicStdPath === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_NET)
                    add_test(NAME japic.hermes_cli_bundle_net
                             COMMAND japic_hermes_cli --bundle std/net
                                     --eval "typeof japicStdNet === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENV)
                    add_test(NAME japic.hermes_cli_bundle_env
                             COMMAND japic_hermes_cli --bundle std/env
                                     --eval "typeof japicStdEnv === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_BASE64)
                    add_test(NAME japic.hermes_cli_bundle_base64
                             COMMAND japic_hermes_cli --bundle std/base64
                                     --eval "typeof japicStdBase64 === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PROCESS)
                    add_test(NAME japic.hermes_cli_bundle_process
                             COMMAND japic_hermes_cli --bundle std/process
                                     --eval "typeof japicStdProcess === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_TIME)
                    add_test(NAME japic.hermes_cli_bundle_time
                             COMMAND japic_hermes_cli --bundle std/time
                                     --eval "typeof japicStdTime === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENCODING)
                    add_test(NAME japic.hermes_cli_bundle_encoding
                             COMMAND japic_hermes_cli --bundle std/encoding
                                     --eval "typeof japicStdEncoding === 'object'")
                endif()
                add_test(NAME japic.hermes_cli_unknown_bundle
                         COMMAND japic_hermes_cli --bundle std/unknown
                                 --eval "1 + 1")
                set_tests_properties(japic.hermes_cli_unknown_bundle
                    PROPERTIES WILL_FAIL TRUE)
                add_test(NAME japic.hermes_cli_missing_plugin
                         COMMAND japic_hermes_cli --plugin
                                 "${CMAKE_CURRENT_BINARY_DIR}/missing-hermes-plugin.dll"
                                 --eval "1 + 1")
                set_tests_properties(japic.hermes_cli_missing_plugin
                    PROPERTIES WILL_FAIL TRUE)
                if(TARGET japic_demo_shared)
                    add_test(NAME japic.hermes_cli_plugin_limit
                             COMMAND japic_hermes_cli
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
                    set_tests_properties(japic.hermes_cli_plugin_limit
                        PROPERTIES WILL_FAIL TRUE)
                endif()
            endif()
            add_test(NAME japic.hermes_smoke COMMAND japic_hermes_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.hermes_fs_smoke COMMAND japic_hermes_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.hermes_net_smoke COMMAND japic_hermes_net_smoke "$<TARGET_FILE:japic_net_shared>")
            if(JAPIC_BUNDLE_STD_FS AND TARGET japic_hermes_std_fs_smoke)
                add_test(NAME japic.hermes_std_fs_smoke
                         COMMAND japic_hermes_std_fs_smoke
                                 "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            endif()
            if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_hermes_std_path_smoke)
                add_test(NAME japic.hermes_std_path_smoke
                         COMMAND japic_hermes_std_path_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_NET AND TARGET japic_hermes_std_net_smoke)
                add_test(NAME japic.hermes_std_net_smoke
                         COMMAND japic_hermes_std_net_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_hermes_std_env_smoke)
                add_test(NAME japic.hermes_std_env_smoke COMMAND japic_hermes_std_env_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_hermes_std_base64_smoke)
                add_test(NAME japic.hermes_std_base64_smoke COMMAND japic_hermes_std_base64_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_hermes_std_process_smoke)
                add_test(NAME japic.hermes_std_process_smoke COMMAND japic_hermes_std_process_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_hermes_std_time_smoke)
                add_test(NAME japic.hermes_std_time_smoke COMMAND japic_hermes_std_time_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_hermes_std_encoding_smoke)
                add_test(NAME japic.hermes_std_encoding_smoke COMMAND japic_hermes_std_encoding_smoke)
            endif()
        endif()
        if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_ENABLE_JERRYSCRIPT)
            if(JAPIC_BUILD_CLI AND TARGET japic_jerryscript_cli)
                add_test(NAME japic.jerryscript_cli
                         COMMAND japic_jerryscript_cli --eval "1 + 1")
                add_test(NAME japic.jerryscript_cli_permissions
                         COMMAND japic_jerryscript_cli
                                 --allow-fs "${JAPIC_SOURCE_DIR}"
                                 --allow-net "example.com:443"
                                 --eval "1 + 1")
                add_test(NAME japic.jerryscript_cli_plugin
                         COMMAND japic_jerryscript_cli --plugin
                                 "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "typeof japicPlugin === 'object' && typeof japicPlugins === 'object'")
                add_test(NAME japic.jerryscript_cli_plugins_multiple
                         COMMAND japic_jerryscript_cli
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_fs_shared>"
                                 --eval "typeof japicPlugins['japic-demo'] === 'object' && typeof japicPlugins['japic-fs'] === 'object' && typeof japicPlugin === 'object'")
                add_test(NAME japic.jerryscript_cli_plugin_missing
                         COMMAND japic_jerryscript_cli --plugin
                                 "${JAPIC_BINARY_DIR}/missing-plugin.dll"
                                 --eval "1 + 1")
                set_tests_properties(japic.jerryscript_cli_plugin_missing
                    PROPERTIES WILL_FAIL TRUE)
                if(JAPIC_BUNDLE_STD_FS)
                    add_test(NAME japic.jerryscript_cli_bundle_fs
                             COMMAND japic_jerryscript_cli --bundle std/fs
                                     --eval "typeof japicStdFs === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.jerryscript_cli_bundle_path
                             COMMAND japic_jerryscript_cli --bundle std/path
                                     --eval "typeof japicStdPath === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_NET)
                    add_test(NAME japic.jerryscript_cli_bundle_net
                             COMMAND japic_jerryscript_cli --bundle std/net
                                     --eval "typeof japicStdNet === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENV)
                    add_test(NAME japic.jerryscript_cli_bundle_env
                             COMMAND japic_jerryscript_cli --bundle std/env
                                     --eval "typeof japicStdEnv === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_BASE64)
                    add_test(NAME japic.jerryscript_cli_bundle_base64
                             COMMAND japic_jerryscript_cli --bundle std/base64
                                     --eval "typeof japicStdBase64 === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PROCESS)
                    add_test(NAME japic.jerryscript_cli_bundle_process
                             COMMAND japic_jerryscript_cli --bundle std/process
                                     --eval "typeof japicStdProcess === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_TIME)
                    add_test(NAME japic.jerryscript_cli_bundle_time
                             COMMAND japic_jerryscript_cli --bundle std/time
                                     --eval "typeof japicStdTime === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENCODING)
                    add_test(NAME japic.jerryscript_cli_bundle_encoding
                             COMMAND japic_jerryscript_cli --bundle std/encoding
                                     --eval "typeof japicStdEncoding === 'object'")
                endif()
                add_test(NAME japic.jerryscript_cli_unknown_bundle
                         COMMAND japic_jerryscript_cli --bundle std/unknown
                                 --eval "1 + 1")
                set_tests_properties(japic.jerryscript_cli_unknown_bundle
                    PROPERTIES WILL_FAIL TRUE)
            endif()
            add_test(NAME japic.jerryscript_smoke COMMAND japic_jerryscript_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.jerryscript_fs_smoke COMMAND japic_jerryscript_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.jerryscript_net_smoke COMMAND japic_jerryscript_net_smoke "$<TARGET_FILE:japic_net_shared>")
            if(JAPIC_BUNDLE_STD_FS AND TARGET japic_jerryscript_std_fs_smoke)
                add_test(NAME japic.jerryscript_std_fs_smoke
                         COMMAND japic_jerryscript_std_fs_smoke
                                 "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            endif()
            if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_jerryscript_std_path_smoke)
                add_test(NAME japic.jerryscript_std_path_smoke
                         COMMAND japic_jerryscript_std_path_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_NET AND TARGET japic_jerryscript_std_net_smoke)
                add_test(NAME japic.jerryscript_std_net_smoke
                         COMMAND japic_jerryscript_std_net_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_jerryscript_std_env_smoke)
                add_test(NAME japic.jerryscript_std_env_smoke COMMAND japic_jerryscript_std_env_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_jerryscript_std_base64_smoke)
                add_test(NAME japic.jerryscript_std_base64_smoke COMMAND japic_jerryscript_std_base64_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_jerryscript_std_process_smoke)
                add_test(NAME japic.jerryscript_std_process_smoke COMMAND japic_jerryscript_std_process_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_jerryscript_std_time_smoke)
                add_test(NAME japic.jerryscript_std_time_smoke COMMAND japic_jerryscript_std_time_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_jerryscript_std_encoding_smoke)
                add_test(NAME japic.jerryscript_std_encoding_smoke COMMAND japic_jerryscript_std_encoding_smoke)
            endif()
        endif()
        if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_ENABLE_DUKTAPE)
            if(JAPIC_BUILD_CLI AND TARGET japic_duktape_cli)
                add_test(NAME japic.duktape_cli
                         COMMAND japic_duktape_cli --eval "1 + 1")
                add_test(NAME japic.duktape_cli_permissions
                         COMMAND japic_duktape_cli
                                 --allow-fs "${JAPIC_SOURCE_DIR}"
                                 --allow-net "example.com:443"
                                 --eval "1 + 1")
                add_test(NAME japic.duktape_cli_plugin
                         COMMAND japic_duktape_cli --plugin
                                 "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "typeof japicPlugin === 'object' && typeof japicPlugins === 'object'")
                add_test(NAME japic.duktape_cli_plugins_multiple
                         COMMAND japic_duktape_cli
                                 --plugin "$<TARGET_FILE:japic_demo_shared>"
                                 --plugin "$<TARGET_FILE:japic_fs_shared>"
                                 --eval "typeof japicPlugins['japic-demo'] === 'object' && typeof japicPlugins['japic-fs'] === 'object' && typeof japicPlugin === 'object'")
                add_test(NAME japic.duktape_cli_plugin_missing
                         COMMAND japic_duktape_cli --plugin
                                 "${JAPIC_BINARY_DIR}/missing-plugin.dll"
                                 --eval "1 + 1")
                set_tests_properties(japic.duktape_cli_plugin_missing
                    PROPERTIES WILL_FAIL TRUE)
                if(JAPIC_BUNDLE_STD_FS)
                    add_test(NAME japic.duktape_cli_bundle_fs
                             COMMAND japic_duktape_cli --bundle std/fs
                                     --eval "typeof japicStdFs === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.duktape_cli_bundle_path
                             COMMAND japic_duktape_cli --bundle std/path
                                     --eval "typeof japicStdPath === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_NET)
                    add_test(NAME japic.duktape_cli_bundle_net
                             COMMAND japic_duktape_cli --bundle std/net
                                     --eval "typeof japicStdNet === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENV)
                    add_test(NAME japic.duktape_cli_bundle_env
                             COMMAND japic_duktape_cli --bundle std/env
                                     --eval "typeof japicStdEnv === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_BASE64)
                    add_test(NAME japic.duktape_cli_bundle_base64
                             COMMAND japic_duktape_cli --bundle std/base64
                                     --eval "typeof japicStdBase64 === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PROCESS)
                    add_test(NAME japic.duktape_cli_bundle_process
                             COMMAND japic_duktape_cli --bundle std/process
                                     --eval "typeof japicStdProcess === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_TIME)
                    add_test(NAME japic.duktape_cli_bundle_time
                             COMMAND japic_duktape_cli --bundle std/time
                                     --eval "typeof japicStdTime === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENCODING)
                    add_test(NAME japic.duktape_cli_bundle_encoding
                             COMMAND japic_duktape_cli --bundle std/encoding
                                     --eval "typeof japicStdEncoding === 'object'")
                endif()
                add_test(NAME japic.duktape_cli_unknown_bundle
                         COMMAND japic_duktape_cli --bundle std/unknown
                                 --eval "1 + 1")
                set_tests_properties(japic.duktape_cli_unknown_bundle
                    PROPERTIES WILL_FAIL TRUE)
            endif()
            add_test(NAME japic.duktape_smoke COMMAND japic_duktape_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.duktape_gc_smoke COMMAND japic_duktape_smoke)
            add_test(NAME japic.duktape_fs_smoke COMMAND japic_duktape_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.duktape_net_smoke COMMAND japic_duktape_net_smoke "$<TARGET_FILE:japic_net_shared>")
            if(JAPIC_BUNDLE_STD_FS AND TARGET japic_duktape_std_fs_smoke)
                add_test(NAME japic.duktape_std_fs_smoke
                         COMMAND japic_duktape_std_fs_smoke
                                 "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            endif()
            if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_duktape_std_path_smoke)
                add_test(NAME japic.duktape_std_path_smoke
                         COMMAND japic_duktape_std_path_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_NET AND TARGET japic_duktape_std_net_smoke)
                add_test(NAME japic.duktape_std_net_smoke
                         COMMAND japic_duktape_std_net_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_duktape_std_env_smoke)
                add_test(NAME japic.duktape_std_env_smoke COMMAND japic_duktape_std_env_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_duktape_std_base64_smoke)
                add_test(NAME japic.duktape_std_base64_smoke COMMAND japic_duktape_std_base64_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_duktape_std_process_smoke)
                add_test(NAME japic.duktape_std_process_smoke COMMAND japic_duktape_std_process_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_duktape_std_time_smoke)
                add_test(NAME japic.duktape_std_time_smoke COMMAND japic_duktape_std_time_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_duktape_std_encoding_smoke)
                add_test(NAME japic.duktape_std_encoding_smoke COMMAND japic_duktape_std_encoding_smoke)
            endif()
        endif()
        if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_ENABLE_ESPRUINO)
            if(JAPIC_BUILD_CLI AND TARGET japic_espruino_cli)
                add_test(NAME japic.espruino_cli
                         COMMAND japic_espruino_cli --eval "1 + 1")
                add_test(NAME japic.espruino_cli_permissions
                         COMMAND japic_espruino_cli
                                 --allow-fs "${JAPIC_SOURCE_DIR}"
                                 --allow-net "example.com:443"
                                 --eval "1 + 1")
                if(JAPIC_BUNDLE_STD_NET)
                    add_test(NAME japic.espruino_cli_bundle_net
                             COMMAND japic_espruino_cli --bundle std/net
                                     --eval "typeof japicStdNet === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_FS)
                    add_test(NAME japic.espruino_cli_bundle_fs
                             COMMAND japic_espruino_cli --bundle std/fs
                                     --eval "typeof japicStdFs === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.espruino_cli_bundle_path
                             COMMAND japic_espruino_cli --bundle std/path
                                     --eval "typeof japicStdPath === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENV)
                    add_test(NAME japic.espruino_cli_bundle_env
                             COMMAND japic_espruino_cli --bundle std/env
                                     --eval "typeof japicStdEnv === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_BASE64)
                    add_test(NAME japic.espruino_cli_bundle_base64
                             COMMAND japic_espruino_cli --bundle std/base64
                                     --eval "typeof japicStdBase64 === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PROCESS)
                    add_test(NAME japic.espruino_cli_bundle_process
                             COMMAND japic_espruino_cli --bundle std/process
                                     --eval "typeof japicStdProcess === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_TIME)
                    add_test(NAME japic.espruino_cli_bundle_time
                             COMMAND japic_espruino_cli --bundle std/time
                                     --eval "typeof japicStdTime === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENCODING)
                    add_test(NAME japic.espruino_cli_bundle_encoding
                             COMMAND japic_espruino_cli --bundle std/encoding
                                     --eval "typeof japicStdEncoding === 'object'")
                endif()
                add_test(NAME japic.espruino_cli_plugin
                         COMMAND japic_espruino_cli --plugin
                                 "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "typeof japicPlugin === 'object' && typeof japicPlugins === 'object'")
                if(TARGET japic_fs_shared)
                    add_test(NAME japic.espruino_cli_multi_plugin
                             COMMAND japic_espruino_cli
                                     --plugin "$<TARGET_FILE:japic_demo_shared>"
                                     --plugin "$<TARGET_FILE:japic_fs_shared>"
                                     --eval "typeof japicPlugins['japic-demo'] === 'object' && typeof japicPlugins['japic-fs'] === 'object'")
                endif()
                add_test(NAME japic.espruino_cli_unknown_bundle
                         COMMAND japic_espruino_cli --bundle std/unknown
                                 --eval "1 + 1")
                set_tests_properties(japic.espruino_cli_unknown_bundle
                    PROPERTIES WILL_FAIL TRUE)
                if(NOT JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.espruino_cli_disabled_bundle
                             COMMAND japic_espruino_cli --bundle std/path
                                     --eval "1 + 1")
                    set_tests_properties(japic.espruino_cli_disabled_bundle
                        PROPERTIES WILL_FAIL TRUE)
                endif()
                add_test(NAME japic.espruino_cli_missing_plugin
                         COMMAND japic_espruino_cli --plugin
                                 "${CMAKE_CURRENT_BINARY_DIR}/missing-espruino-plugin.dll"
                                 --eval "1 + 1")
                set_tests_properties(japic.espruino_cli_missing_plugin
                    PROPERTIES WILL_FAIL TRUE)
                add_test(NAME japic.espruino_cli_plugin_limit
                         COMMAND japic_espruino_cli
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
                set_tests_properties(japic.espruino_cli_plugin_limit
                    PROPERTIES WILL_FAIL TRUE)
            endif()
            add_test(NAME japic.espruino_smoke COMMAND japic_espruino_smoke)
            if(JAPIC_BUNDLE_STD_NET AND TARGET japic_espruino_std_net_smoke)
                add_test(NAME japic.espruino_std_net_smoke
                         COMMAND japic_espruino_std_net_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_espruino_std_env_smoke)
                add_test(NAME japic.espruino_std_env_smoke
                         COMMAND japic_espruino_std_env_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_espruino_std_base64_smoke)
                add_test(NAME japic.espruino_std_base64_smoke
                         COMMAND japic_espruino_std_base64_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_espruino_std_process_smoke)
                add_test(NAME japic.espruino_std_process_smoke
                         COMMAND japic_espruino_std_process_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_espruino_std_time_smoke)
                add_test(NAME japic.espruino_std_time_smoke
                         COMMAND japic_espruino_std_time_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_espruino_std_encoding_smoke)
                add_test(NAME japic.espruino_std_encoding_smoke
                         COMMAND japic_espruino_std_encoding_smoke)
            endif()
        endif()
        if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_ENABLE_LIBJS)
            if(JAPIC_BUILD_CLI AND TARGET japic_libjs_cli)
                add_test(NAME japic.libjs_cli
                         COMMAND japic_libjs_cli --eval "1 + 1")
                add_test(NAME japic.libjs_cli_plugin
                         COMMAND japic_libjs_cli --plugin
                                 "$<TARGET_FILE:japic_demo_shared>"
                                 --eval "typeof japicPlugin === 'object' && typeof japicPlugins === 'object'")
                if(TARGET japic_fs_shared)
                    add_test(NAME japic.libjs_cli_multi_plugin
                             COMMAND japic_libjs_cli
                                     --plugin "$<TARGET_FILE:japic_demo_shared>"
                                     --plugin "$<TARGET_FILE:japic_fs_shared>"
                                     --eval "typeof japicPlugins['japic-demo'] === 'object' && typeof japicPlugins['japic-fs'] === 'object' && typeof japicPlugin === 'object'")
                endif()
                add_test(NAME japic.libjs_cli_permissions
                         COMMAND japic_libjs_cli
                                 --allow-fs "${JAPIC_SOURCE_DIR}"
                                 --allow-net "example.com:443"
                                 --eval "1 + 1")
                if(JAPIC_BUNDLE_STD_FS)
                    add_test(NAME japic.libjs_cli_bundle_fs
                             COMMAND japic_libjs_cli --bundle std/fs
                                     --eval "typeof japicStdFs === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.libjs_cli_bundle_path
                             COMMAND japic_libjs_cli --bundle std/path
                                     --eval "typeof japicStdPath === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_NET)
                    add_test(NAME japic.libjs_cli_bundle_net
                             COMMAND japic_libjs_cli --bundle std/net
                                     --eval "typeof japicStdNet === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENV)
                    add_test(NAME japic.libjs_cli_bundle_env
                             COMMAND japic_libjs_cli --bundle std/env
                                     --eval "typeof japicStdEnv === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_BASE64)
                    add_test(NAME japic.libjs_cli_bundle_base64
                             COMMAND japic_libjs_cli --bundle std/base64
                                     --eval "typeof japicStdBase64 === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_PROCESS)
                    add_test(NAME japic.libjs_cli_bundle_process
                             COMMAND japic_libjs_cli --bundle std/process
                                     --eval "typeof japicStdProcess === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_TIME)
                    add_test(NAME japic.libjs_cli_bundle_time
                             COMMAND japic_libjs_cli --bundle std/time
                                     --eval "typeof japicStdTime === 'object'")
                endif()
                if(JAPIC_BUNDLE_STD_ENCODING)
                    add_test(NAME japic.libjs_cli_bundle_encoding
                             COMMAND japic_libjs_cli --bundle std/encoding
                                     --eval "typeof japicStdEncoding === 'object'")
                endif()
                add_test(NAME japic.libjs_cli_missing_plugin
                         COMMAND japic_libjs_cli --plugin
                                 "${JAPIC_BINARY_DIR}/missing-libjs-plugin.dll"
                                 --eval "1 + 1")
                set_tests_properties(japic.libjs_cli_missing_plugin
                    PROPERTIES WILL_FAIL TRUE)
                if(TARGET japic_demo_shared)
                    add_test(NAME japic.libjs_cli_plugin_limit
                             COMMAND japic_libjs_cli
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
                    set_tests_properties(japic.libjs_cli_plugin_limit
                        PROPERTIES WILL_FAIL TRUE)
                endif()
                if(NOT JAPIC_BUNDLE_STD_PATH)
                    add_test(NAME japic.libjs_cli_disabled_bundle
                             COMMAND japic_libjs_cli --bundle std/path
                                     --eval "1 + 1")
                    set_tests_properties(japic.libjs_cli_disabled_bundle
                        PROPERTIES WILL_FAIL TRUE)
                endif()
                add_test(NAME japic.libjs_cli_unknown_bundle
                         COMMAND japic_libjs_cli --bundle std/unknown
                                 --eval "1 + 1")
                set_tests_properties(japic.libjs_cli_unknown_bundle
                    PROPERTIES WILL_FAIL TRUE)
            endif()
            if(JAPIC_BUNDLE_STD_FS AND TARGET japic_libjs_std_fs_smoke)
                add_test(NAME japic.libjs_std_fs_smoke
                         COMMAND japic_libjs_std_fs_smoke
                                 "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            endif()
            if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_libjs_std_path_smoke)
                add_test(NAME japic.libjs_std_path_smoke
                         COMMAND japic_libjs_std_path_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_NET AND TARGET japic_libjs_std_net_smoke)
                add_test(NAME japic.libjs_std_net_smoke
                         COMMAND japic_libjs_std_net_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_libjs_std_env_smoke)
                add_test(NAME japic.libjs_std_env_smoke
                         COMMAND japic_libjs_std_env_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_libjs_std_base64_smoke)
                add_test(NAME japic.libjs_std_base64_smoke
                         COMMAND japic_libjs_std_base64_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_libjs_std_process_smoke)
                add_test(NAME japic.libjs_std_process_smoke
                         COMMAND japic_libjs_std_process_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_libjs_std_time_smoke)
                add_test(NAME japic.libjs_std_time_smoke
                         COMMAND japic_libjs_std_time_smoke)
            endif()
            if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_libjs_std_encoding_smoke)
                add_test(NAME japic.libjs_std_encoding_smoke
                         COMMAND japic_libjs_std_encoding_smoke)
            endif()
        endif()
    endif()
endif()

if(JAPIC_BACKEND STREQUAL "IPC_SANDBOX" AND TARGET japic_ipc_worker_espruino)
    add_executable(japic_ipc_espruino_eval_test
        "${JAPIC_SOURCE_DIR}/tests/test_ipc_espruino_eval.c")
    target_include_directories(japic_ipc_espruino_eval_test PRIVATE
        "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_ipc_espruino_eval_test PRIVATE japic_ipc japic_direct)
    target_compile_features(japic_ipc_espruino_eval_test PRIVATE c_std_99)
    add_test(NAME japic.ipc_espruino_worker_eval
             COMMAND japic_ipc_espruino_eval_test
                     "$<TARGET_FILE:japic_ipc_worker_espruino>")
endif()
