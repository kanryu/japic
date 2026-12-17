option(JAPIC_ENABLE_HERMES "Build and bundle Hermes through its JSI API" OFF)
option(JAPIC_FETCH_HERMES "Fetch Hermes from GitHub when no source dir is supplied" OFF)
set(JAPIC_HERMES_SOURCE_DIR "" CACHE PATH
    "Path to a Hermes source tree containing CMakeLists.txt")
set(JAPIC_HERMES_GIT_REPOSITORY "https://github.com/facebook/hermes.git" CACHE STRING
    "Hermes Git repository used by JAPIC_FETCH_HERMES")
set(JAPIC_HERMES_GIT_TAG "static_h" CACHE STRING
    "Hermes Git ref used by JAPIC_FETCH_HERMES")

if(JAPIC_ENABLE_HERMES)
    set(_japic_hermes_source_dir "${JAPIC_HERMES_SOURCE_DIR}")
    if(NOT _japic_hermes_source_dir AND JAPIC_FETCH_HERMES)
        include(FetchContent)
        FetchContent_Declare(japic_hermes_src
            GIT_REPOSITORY "${JAPIC_HERMES_GIT_REPOSITORY}"
            GIT_TAG "${JAPIC_HERMES_GIT_TAG}"
            GIT_SHALLOW TRUE
            GIT_SUBMODULES_RECURSE TRUE
        )
        if(POLICY CMP0169)
            cmake_policy(PUSH)
            cmake_policy(SET CMP0169 OLD)
        endif()
        FetchContent_Populate(japic_hermes_src)
        if(POLICY CMP0169)
            cmake_policy(POP)
        endif()
        set(_japic_hermes_source_dir "${japic_hermes_src_SOURCE_DIR}")
    endif()
    if(NOT _japic_hermes_source_dir)
        message(FATAL_ERROR
            "JAPIC_ENABLE_HERMES=ON requires JAPIC_HERMES_SOURCE_DIR or JAPIC_FETCH_HERMES=ON")
    endif()

    set(HERMES_ENABLE_TEST_SUITE OFF CACHE BOOL "" FORCE)
    set(HERMES_ENABLE_TOOLS ON CACHE BOOL "" FORCE)
    set(HERMES_ENABLE_NAPI OFF CACHE BOOL "" FORCE)
    set(HERMES_BUILD_LEAN_LIBHERMES ON CACHE BOOL "" FORCE)
    set(HERMESVM_INTERNAL_JAVASCRIPT_NATIVE OFF CACHE BOOL "" FORCE)
    set(HERMES_ENABLE_DEBUGGER OFF CACHE BOOL "" FORCE)
    set(HERMES_ENABLE_INTL OFF CACHE BOOL "" FORCE)
    set(HERMES_ENABLE_CORE_EXTENSIONS OFF CACHE BOOL "" FORCE)
    set(HERMES_ENABLE_CONTRIB_EXTENSIONS OFF CACHE BOOL "" FORCE)
    if(WIN32)
        add_compile_definitions(_USE_MATH_DEFINES)
    endif()
    add_subdirectory("${_japic_hermes_source_dir}" "${CMAKE_BINARY_DIR}/hermes" EXCLUDE_FROM_ALL)

    if(TARGET LLVHSupport_obj)
        target_include_directories(LLVHSupport_obj PRIVATE
            "${_japic_hermes_source_dir}/external/llvh/lib/Support")
    endif()
    if(WIN32 AND NOT MSVC)
        add_library(japic_hermes_windows_compat STATIC
            "${JAPIC_SOURCE_DIR}/engines/hermes_windows_compat.cpp")
        target_include_directories(japic_hermes_windows_compat PRIVATE
            "${_japic_hermes_source_dir}/external/llvh/include")
        target_compile_features(japic_hermes_windows_compat PRIVATE cxx_std_17)
        foreach(_japic_hermes_target hermesc shermes)
            if(TARGET ${_japic_hermes_target})
                target_link_libraries(${_japic_hermes_target}
                    japic_hermes_windows_compat)
            endif()
        endforeach()
        foreach(_japic_hermes_target hermesvm_a hermesvm)
            if(TARGET ${_japic_hermes_target})
                target_link_libraries(${_japic_hermes_target} PUBLIC
                    japic_hermes_windows_compat)
            endif()
        endforeach()
    endif()
    if(TARGET hermesc AND TARGET LLVHSupport)
        target_link_libraries(hermesc LLVHSupport)
    endif()

    if(TARGET hermesvm_a)
        set(_japic_hermes_target hermesvm_a)
    elseif(TARGET hermesvm)
        set(_japic_hermes_target hermesvm)
    else()
        message(FATAL_ERROR "Hermes build did not define hermesvm_a or hermesvm")
    endif()

    add_library(japic_hermes STATIC "${JAPIC_SOURCE_DIR}/engines/adapter_hermes.cpp")
    target_include_directories(japic_hermes PUBLIC
        "${JAPIC_SOURCE_DIR}/include"
        "${JAPIC_SOURCE_DIR}/examples"
        "${_japic_hermes_source_dir}/API"
        "${_japic_hermes_source_dir}/include")
    target_link_libraries(japic_hermes PUBLIC ${_japic_hermes_target} japic_loader)
    if(JAPIC_BUILD_EXAMPLES)
        target_link_libraries(japic_hermes PUBLIC japic_demo_plugin)
    endif()
    target_compile_features(japic_hermes PUBLIC cxx_std_17)

    if(JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
        add_executable(japic_ipc_worker_hermes
            "${JAPIC_SOURCE_DIR}/examples/japic_ipc_worker_hermes.cpp")
        target_include_directories(japic_ipc_worker_hermes PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_hermes_source_dir}/API"
            "${_japic_hermes_source_dir}/include")
        target_link_libraries(japic_ipc_worker_hermes PRIVATE
            japic_ipc_worker_runtime japic_hermes)
        target_compile_features(japic_ipc_worker_hermes PRIVATE cxx_std_17)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_CLI)
        add_executable(japic_hermes_cli
            "${JAPIC_SOURCE_DIR}/cli/japic_cli_common.c"
            "${JAPIC_SOURCE_DIR}/examples/japic_hermes_cli.cpp")
        target_include_directories(japic_hermes_cli PRIVATE
            "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/cli"
            "${JAPIC_SOURCE_DIR}/examples"
            "${_japic_hermes_source_dir}/API"
            "${_japic_hermes_source_dir}/include")
        target_link_libraries(japic_hermes_cli PRIVATE japic_hermes
            ${JAPIC_STD_LIBRARIES})
        if(JAPIC_BUNDLE_STD_FS)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_FS)
        endif()
        if(JAPIC_BUNDLE_STD_PATH)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_PATH)
        endif()
        if(JAPIC_BUNDLE_STD_NET)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_NET)
        endif()
        if(JAPIC_BUNDLE_STD_ENV)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_ENV)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_BASE64)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_PROCESS)
        endif()
        if(JAPIC_BUNDLE_STD_TIME)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_TIME)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING)
            target_compile_definitions(japic_hermes_cli PRIVATE JAPIC_CLI_HAS_STD_ENCODING)
        endif()
        target_compile_features(japic_hermes_cli PRIVATE c_std_99 cxx_std_17)
    endif()

    if(JAPIC_BACKEND STREQUAL "DIRECT" AND JAPIC_BUILD_EXAMPLES)
        add_executable(japic_hermes_smoke "${JAPIC_SOURCE_DIR}/examples/hermes_smoke.cpp")
        target_include_directories(japic_hermes_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_hermes_source_dir}/API"
            "${_japic_hermes_source_dir}/include")
        target_link_libraries(japic_hermes_smoke PRIVATE japic_hermes japic_demo_plugin)
        target_compile_features(japic_hermes_smoke PRIVATE cxx_std_17)
        add_executable(japic_hermes_fs_smoke
            "${JAPIC_SOURCE_DIR}/examples/hermes_fs_smoke.cpp")
        target_include_directories(japic_hermes_fs_smoke PRIVATE
            "${JAPIC_SOURCE_DIR}/include"
            "${_japic_hermes_source_dir}/API"
            "${_japic_hermes_source_dir}/include")
        target_link_libraries(japic_hermes_fs_smoke PRIVATE japic_hermes)
        target_compile_features(japic_hermes_fs_smoke PRIVATE cxx_std_17)
        add_executable(japic_hermes_net_smoke "${JAPIC_SOURCE_DIR}/examples/hermes_net_smoke.cpp")
        target_include_directories(japic_hermes_net_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${_japic_hermes_source_dir}/API" "${_japic_hermes_source_dir}/include")
        target_link_libraries(japic_hermes_net_smoke PRIVATE japic_hermes)
        target_compile_features(japic_hermes_net_smoke PRIVATE cxx_std_17)
        if(JAPIC_BUNDLE_STD_FS AND TARGET japic_std_fs)
            add_executable(japic_hermes_std_fs_smoke
                "${JAPIC_SOURCE_DIR}/examples/hermes_std_fs_smoke.cpp")
            target_include_directories(japic_hermes_std_fs_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include"
                "${JAPIC_SOURCE_DIR}/examples"
                "${_japic_hermes_source_dir}/API"
                "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_fs_smoke PRIVATE
                japic_hermes japic_std_fs)
            target_compile_features(japic_hermes_std_fs_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_PATH AND TARGET japic_std_path)
            add_executable(japic_hermes_std_path_smoke
                "${JAPIC_SOURCE_DIR}/examples/hermes_std_path_smoke.cpp")
            target_include_directories(japic_hermes_std_path_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include"
                "${JAPIC_SOURCE_DIR}/examples"
                "${_japic_hermes_source_dir}/API"
                "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_path_smoke PRIVATE
                japic_hermes japic_std_path)
            target_compile_features(japic_hermes_std_path_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_NET AND TARGET japic_std_net)
            add_executable(japic_hermes_std_net_smoke
                "${JAPIC_SOURCE_DIR}/examples/hermes_std_net_smoke.cpp")
            target_include_directories(japic_hermes_std_net_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/examples"
                "${_japic_hermes_source_dir}/API" "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_net_smoke PRIVATE japic_hermes japic_std_net)
            target_compile_features(japic_hermes_std_net_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_ENV AND TARGET japic_std_env)
            add_executable(japic_hermes_std_env_smoke "${JAPIC_SOURCE_DIR}/examples/hermes_std_env_smoke.cpp")
            target_include_directories(japic_hermes_std_env_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/examples" "${_japic_hermes_source_dir}/API" "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_env_smoke PRIVATE japic_hermes japic_std_env)
            target_compile_features(japic_hermes_std_env_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_BASE64 AND TARGET japic_std_base64)
            add_executable(japic_hermes_std_base64_smoke "${JAPIC_SOURCE_DIR}/examples/hermes_std_base64_smoke.cpp")
            target_include_directories(japic_hermes_std_base64_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/examples" "${_japic_hermes_source_dir}/API" "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_base64_smoke PRIVATE japic_hermes japic_std_base64)
            target_compile_features(japic_hermes_std_base64_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_PROCESS AND TARGET japic_std_process)
            add_executable(japic_hermes_std_process_smoke
                "${JAPIC_SOURCE_DIR}/examples/hermes_std_process_smoke.cpp")
            target_include_directories(japic_hermes_std_process_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/examples"
                "${_japic_hermes_source_dir}/API" "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_process_smoke PRIVATE japic_hermes japic_std_process)
            target_compile_features(japic_hermes_std_process_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_ENCODING AND TARGET japic_std_encoding)
            add_executable(japic_hermes_std_encoding_smoke
                "${JAPIC_SOURCE_DIR}/examples/hermes_std_encoding_smoke.cpp")
            target_include_directories(japic_hermes_std_encoding_smoke PRIVATE
                "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/examples"
                "${_japic_hermes_source_dir}/API" "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_encoding_smoke PRIVATE japic_hermes japic_std_encoding)
            target_compile_features(japic_hermes_std_encoding_smoke PRIVATE cxx_std_17)
        endif()
        if(JAPIC_BUNDLE_STD_TIME AND TARGET japic_std_time)
            add_executable(japic_hermes_std_time_smoke "${JAPIC_SOURCE_DIR}/examples/hermes_std_time_smoke.cpp")
            target_include_directories(japic_hermes_std_time_smoke PRIVATE "${JAPIC_SOURCE_DIR}/include" "${JAPIC_SOURCE_DIR}/examples" "${_japic_hermes_source_dir}/API" "${_japic_hermes_source_dir}/include")
            target_link_libraries(japic_hermes_std_time_smoke PRIVATE japic_hermes japic_std_time)
            target_compile_features(japic_hermes_std_time_smoke PRIVATE cxx_std_17)
        endif()
    endif()
endif()
