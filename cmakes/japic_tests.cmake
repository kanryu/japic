if(BUILD_TESTING)
    add_executable(japic_abi_test "${JAPIC_SOURCE_DIR}/tests/test_abi.c")
    target_include_directories(japic_abi_test PRIVATE "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_abi_test PRIVATE japic_direct)
    target_compile_features(japic_abi_test PRIVATE c_std_99)
    add_test(NAME japic.abi COMMAND japic_abi_test)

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
        if(JAPIC_ENABLE_QUICKJS)
            add_test(NAME japic.quickjs_smoke COMMAND japic_quickjs_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.quickjs_fs_smoke COMMAND japic_quickjs_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.quickjs_net_smoke COMMAND japic_quickjs_net_smoke "$<TARGET_FILE:japic_net_shared>")
        endif()
        if(JAPIC_ENABLE_HERMES)
            add_test(NAME japic.hermes_smoke COMMAND japic_hermes_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.hermes_fs_smoke COMMAND japic_hermes_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.hermes_net_smoke COMMAND japic_hermes_net_smoke "$<TARGET_FILE:japic_net_shared>")
        endif()
        if(JAPIC_ENABLE_JERRYSCRIPT)
            add_test(NAME japic.jerryscript_smoke COMMAND japic_jerryscript_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.jerryscript_fs_smoke COMMAND japic_jerryscript_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.jerryscript_net_smoke COMMAND japic_jerryscript_net_smoke "$<TARGET_FILE:japic_net_shared>")
        endif()
        if(JAPIC_ENABLE_DUKTAPE)
            add_test(NAME japic.duktape_smoke COMMAND japic_duktape_smoke
                     "$<TARGET_FILE:japic_demo_shared>")
            add_test(NAME japic.duktape_gc_smoke COMMAND japic_duktape_smoke)
            add_test(NAME japic.duktape_fs_smoke COMMAND japic_duktape_fs_smoke
                     "$<TARGET_FILE:japic_fs_shared>"
                     "${JAPIC_SOURCE_DIR}/examples/japic_fs_fixture.txt")
            add_test(NAME japic.duktape_net_smoke COMMAND japic_duktape_net_smoke "$<TARGET_FILE:japic_net_shared>")
        endif()
    endif()
endif()
