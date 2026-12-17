option(JAPIC_ENABLE_LIBJS "Build and bundle SerenityOS LibJS through Lagom" OFF)
option(JAPIC_FETCH_LIBJS "Fetch SerenityOS when no LibJS source dir is supplied" OFF)
set(JAPIC_LIBJS_SOURCE_DIR "" CACHE PATH
    "Path to a SerenityOS source tree containing Meta/Lagom and Userland/Libraries/LibJS")
set(JAPIC_LIBJS_GIT_REPOSITORY
    "https://github.com/SerenityOS/serenity.git" CACHE STRING
    "SerenityOS repository used by JAPIC_FETCH_LIBJS")
set(JAPIC_LIBJS_GIT_TAG "master" CACHE STRING
    "SerenityOS Git ref used by JAPIC_FETCH_LIBJS")

if(JAPIC_ENABLE_LIBJS)
    if(CMAKE_VERSION VERSION_LESS 3.21)
        message(FATAL_ERROR "JAPIC_ENABLE_LIBJS requires CMake 3.21 or newer")
    endif()

    set(_japic_libjs_source_dir "${JAPIC_LIBJS_SOURCE_DIR}")
    if(NOT _japic_libjs_source_dir AND JAPIC_FETCH_LIBJS)
        include(FetchContent)
        FetchContent_Declare(japic_libjs_src
            GIT_REPOSITORY "${JAPIC_LIBJS_GIT_REPOSITORY}"
            GIT_TAG "${JAPIC_LIBJS_GIT_TAG}"
            GIT_SHALLOW TRUE)
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_libjs_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_libjs_source_dir "${japic_libjs_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_libjs_source_dir)
        message(FATAL_ERROR
            "JAPIC_ENABLE_LIBJS=ON requires JAPIC_LIBJS_SOURCE_DIR or JAPIC_FETCH_LIBJS=ON")
    endif()
    if(NOT EXISTS "${_japic_libjs_source_dir}/Meta/Lagom/CMakeLists.txt")
        message(FATAL_ERROR "JAPIC_LIBJS_SOURCE_DIR is not a SerenityOS source tree")
    endif()

    # LibJS is distributed as part of SerenityOS's host (Lagom) build.  Keep
    # the dependency inside the engine option so normal japic builds do not
    # acquire SerenityOS's large C++ dependency graph.
    set(BUILD_LAGOM ON CACHE BOOL "" FORCE)
    set(BUILD_LAGOM_TOOLS OFF CACHE BOOL "" FORCE)
    set(ENABLE_CACERT_DOWNLOAD ON CACHE BOOL "" FORCE)
    set(ENABLE_NETWORK_DOWNLOADS ON CACHE BOOL "" FORCE)
    set(ENABLE_LAGOM_LIBWEB OFF CACHE BOOL "" FORCE)
    set(ENABLE_LAGOM_LADYBIRD OFF CACHE BOOL "" FORCE)
    set(BUILD_LAGOM_TESTS OFF CACHE BOOL "" FORCE)
    set(ENABLE_LAGOM_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    # The SerenityOS top-level project rejects CMAKE_BUILD_TYPE, while japic
    # keeps using it for ordinary single-configuration builds.
    set(_japic_saved_build_type "${CMAKE_BUILD_TYPE}")
    set(_japic_saved_build_testing "${BUILD_TESTING}")
    set(CMAKE_BUILD_TYPE "")
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    add_subdirectory("${_japic_libjs_source_dir}/Meta/Lagom"
                     "${CMAKE_BINARY_DIR}/libjs-lagom" EXCLUDE_FROM_ALL)
    set(CMAKE_BUILD_TYPE "${_japic_saved_build_type}")
    set(BUILD_TESTING "${_japic_saved_build_testing}" CACHE BOOL "" FORCE)
    if(NOT TARGET LibJS)
        message(FATAL_ERROR "Lagom did not define the LibJS target")
    endif()

    add_library(japic_libjs STATIC
        "${JAPIC_SOURCE_DIR}/engines/adapter_libjs.cpp")
    set(_japic_libjs_include_dirs
        "${_japic_libjs_source_dir}"
        "${_japic_libjs_source_dir}/Userland/Libraries"
        "${CMAKE_BINARY_DIR}/libjs-lagom"
        "${CMAKE_BINARY_DIR}/libjs-lagom/Userland/Libraries")
    get_target_property(_japic_libjs_target_includes
        LibJS INTERFACE_INCLUDE_DIRECTORIES)
    if(_japic_libjs_target_includes AND
       NOT _japic_libjs_target_includes STREQUAL "_japic_libjs_target_includes-NOTFOUND")
        list(APPEND _japic_libjs_include_dirs ${_japic_libjs_target_includes})
    endif()
    target_include_directories(japic_libjs PUBLIC "${JAPIC_SOURCE_DIR}/include")
    target_include_directories(japic_libjs PUBLIC ${_japic_libjs_include_dirs})
    target_link_libraries(japic_libjs PUBLIC LibJS japic_loader japic_direct)
    target_compile_features(japic_libjs PUBLIC cxx_std_20)

    if(JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
        add_executable(japic_ipc_worker_libjs
            "${JAPIC_SOURCE_DIR}/examples/japic_ipc_worker_libjs.cpp")
        target_include_directories(japic_ipc_worker_libjs PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_ipc_worker_libjs PRIVATE
            japic_ipc_worker_runtime japic_libjs)
        target_compile_features(japic_ipc_worker_libjs PRIVATE cxx_std_20)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_CLI)
        add_executable(japic_libjs_cli
            "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c"
            "${JAPIC_SOURCE_DIR}/examples/japic_libjs_cli.cpp")
        target_include_directories(japic_libjs_cli PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/cli")
        target_link_libraries(japic_libjs_cli PRIVATE japic_libjs
            ${JAPIC_STD_LIBRARIES})
        if(JAPIC_BUNDLE_STD_FS)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_FS)
        endif()
        if(JAPIC_BUNDLE_STD_PATH)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_PATH)
        endif()
        if(JAPIC_BUNDLE_STD_NET)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_NET)
        endif()
        if(JAPIC_BUNDLE_STD_ENV)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_ENV)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_BASE64)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_PROCESS)
        endif()
        if(JAPIC_BUNDLE_STD_TIME)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_TIME)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING)
            target_compile_definitions(japic_libjs_cli PRIVATE JAPIC_CLI_HAS_STD_ENCODING)
        endif()
        target_compile_features(japic_libjs_cli PRIVATE c_std_99 cxx_std_20)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_EXAMPLES)
        add_executable(japic_libjs_smoke
            "${JAPIC_SOURCE_DIR}/tests/test_libjs_init.cpp")
        target_include_directories(japic_libjs_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include")
        target_link_libraries(japic_libjs_smoke PRIVATE japic_libjs)
        target_compile_features(japic_libjs_smoke PRIVATE cxx_std_20)
        if(BUILD_TESTING)
            add_test(NAME japic.libjs_smoke COMMAND japic_libjs_smoke)
        endif()
        if(JAPIC_BUNDLE_STD_FS AND TARGET japic_std_fs)
            add_executable(japic_libjs_std_fs_smoke
                "${JAPIC_SOURCE_DIR}/examples/libjs_std_fs_smoke.cpp")
            target_include_directories(japic_libjs_std_fs_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_fs_smoke PRIVATE
                japic_libjs japic_std_fs)
            target_compile_features(japic_libjs_std_fs_smoke PRIVATE cxx_std_20)
        endif()
        if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_std_path)
            add_executable(japic_libjs_std_path_smoke
                "${JAPIC_SOURCE_DIR}/examples/libjs_std_path_smoke.cpp")
            target_include_directories(japic_libjs_std_path_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_path_smoke PRIVATE
                japic_libjs japic_std_path)
            target_compile_features(japic_libjs_std_path_smoke PRIVATE cxx_std_20)
        endif()
        if(JAPIC_BUNDLE_STD_NET AND TARGET japic_std_net)
            add_executable(japic_libjs_std_net_smoke
                "${JAPIC_SOURCE_DIR}/examples/libjs_std_net_smoke.cpp")
            target_include_directories(japic_libjs_std_net_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_net_smoke PRIVATE
                japic_libjs japic_std_net)
            target_compile_features(japic_libjs_std_net_smoke PRIVATE cxx_std_20)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_std_base64)
            add_executable(japic_libjs_std_base64_smoke
                "${JAPIC_SOURCE_DIR}/examples/libjs_std_base64_smoke.cpp")
            target_include_directories(japic_libjs_std_base64_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_base64_smoke PRIVATE japic_libjs japic_std_base64)
            target_compile_features(japic_libjs_std_base64_smoke PRIVATE cxx_std_20)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_std_process)
            add_executable(japic_libjs_std_process_smoke
                "${JAPIC_SOURCE_DIR}/examples/libjs_std_process_smoke.cpp")
            target_include_directories(japic_libjs_std_process_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_process_smoke PRIVATE japic_libjs japic_std_process)
            target_compile_features(japic_libjs_std_process_smoke PRIVATE cxx_std_20)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_std_encoding)
            add_executable(japic_libjs_std_encoding_smoke
                "${JAPIC_SOURCE_DIR}/examples/libjs_std_encoding_smoke.cpp")
            target_include_directories(japic_libjs_std_encoding_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_encoding_smoke PRIVATE japic_libjs japic_std_encoding)
            target_compile_features(japic_libjs_std_encoding_smoke PRIVATE cxx_std_20)
        endif()
        if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_std_time)
            add_executable(japic_libjs_std_time_smoke "${JAPIC_SOURCE_DIR}/examples/libjs_std_time_smoke.cpp")
            target_include_directories(japic_libjs_std_time_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_time_smoke PRIVATE japic_libjs japic_std_time)
            target_compile_features(japic_libjs_std_time_smoke PRIVATE cxx_std_20)
        endif()
        if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_std_env)
            add_executable(japic_libjs_std_env_smoke
                "${JAPIC_SOURCE_DIR}/examples/libjs_std_env_smoke.cpp")
            target_include_directories(japic_libjs_std_env_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include")
            target_link_libraries(japic_libjs_std_env_smoke PRIVATE
                japic_libjs japic_std_env)
            target_compile_features(japic_libjs_std_env_smoke PRIVATE cxx_std_20)
        endif()
    endif()
endif()
