cmake_minimum_required(VERSION 3.16)
project(japic LANGUAGES C CXX)

include(CTest)

set(JAPIC_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(JAPIC_CMAKE_DIR "${JAPIC_SOURCE_DIR}/cmakes")

set(JAPIC_BACKEND "DIRECT" CACHE STRING
    "Execution backend (DIRECT or IPC_SANDBOX)")
set_property(CACHE JAPIC_BACKEND PROPERTY STRINGS DIRECT IPC_SANDBOX)
string(TOUPPER "${JAPIC_BACKEND}" JAPIC_BACKEND)
if(NOT JAPIC_BACKEND STREQUAL "DIRECT" AND
   NOT JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
    message(FATAL_ERROR
        "JAPIC_BACKEND must be either DIRECT or IPC_SANDBOX (got '${JAPIC_BACKEND}')")
endif()

option(JAPIC_IPC_ENABLE_TCP
    "Enable TCP transport for the IPC_SANDBOX backend" OFF)
if(JAPIC_IPC_ENABLE_TCP AND NOT JAPIC_BACKEND STREQUAL "IPC_SANDBOX")
    message(FATAL_ERROR
        "JAPIC_IPC_ENABLE_TCP requires JAPIC_BACKEND=IPC_SANDBOX")
endif()

if(JAPIC_BACKEND STREQUAL "DIRECT")
    add_compile_definitions(JAPIC_BACKEND_DIRECT=1)
else()
    add_compile_definitions(JAPIC_BACKEND_IPC_SANDBOX=1)
    if(JAPIC_IPC_ENABLE_TCP)
        add_compile_definitions(JAPIC_IPC_HAS_TCP=1)
    endif()
endif()

option(JAPIC_BUILD_ENGINE_STUBS "Build placeholder engine adapters" ON)
option(JAPIC_BUILD_EXAMPLES "Build example plugins" ON)
option(JAPIC_BUILD_CLI "Build the japic command-line frontends" ON)

option(JAPIC_BUNDLE_STD
    "Enable japic's bundled standard native libraries" OFF)
set(JAPIC_STD_BASE "japic@std/" CACHE STRING
    "Base namespace used by bundled standard native libraries")
option(JAPIC_BUNDLE_STD_FS
    "Bundle the standard filesystem native library" OFF)
option(JAPIC_BUNDLE_STD_PATH
    "Bundle the standard path native library" OFF)
option(JAPIC_BUNDLE_STD_NET
    "Bundle the standard network native library" OFF)
option(JAPIC_BUNDLE_STD_ENV
    "Bundle the standard environment native library" OFF)
option(JAPIC_BUNDLE_STD_BASE64
    "Bundle the standard base64 native library" OFF)
option(JAPIC_BUNDLE_STD_PROCESS
    "Bundle the standard process native library" OFF)
option(JAPIC_BUNDLE_STD_TIME
    "Bundle the standard time native library" OFF)
option(JAPIC_BUNDLE_STD_ENCODING
    "Bundle the standard encoding native library" OFF)
if(JAPIC_BUNDLE_STD_FS AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_FS requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD_PATH AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_PATH requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD_NET AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_NET requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD_ENV AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_ENV requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD_BASE64 AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_BASE64 requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD_PROCESS AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_PROCESS requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD_TIME AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_TIME requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD_ENCODING AND NOT JAPIC_BUNDLE_STD)
    message(FATAL_ERROR
        "JAPIC_BUNDLE_STD_ENCODING requires JAPIC_BUNDLE_STD=ON")
endif()
if(JAPIC_BUNDLE_STD)
    add_compile_definitions(JAPIC_BUNDLE_STD=1)
endif()

add_library(japic_direct STATIC
    backends/backend_direct.c
    backends/api_helpers.c
    backends/permissions.c
)
target_include_directories(japic_direct PUBLIC "${JAPIC_SOURCE_DIR}/include")
target_compile_features(japic_direct PUBLIC c_std_99)
set_target_properties(japic_direct PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(WIN32)
    set(JAPIC_IPC_TRANSPORT_SOURCE backends/ipc_transport_win32.c)
    set(JAPIC_IPC_PROCESS_SOURCE backends/ipc_process_win32.c)
else()
    set(JAPIC_IPC_TRANSPORT_SOURCE backends/ipc_transport_unix.c)
    set(JAPIC_IPC_PROCESS_SOURCE backends/ipc_process_unix.c)
endif()
add_library(japic_ipc STATIC backends/ipc_protocol.c backends/ipc_rpc.c
    backends/backend_ipc.c
    backends/ipc_rpc_codec.c
    ${JAPIC_IPC_TRANSPORT_SOURCE} ${JAPIC_IPC_PROCESS_SOURCE})
target_include_directories(japic_ipc PUBLIC "${JAPIC_SOURCE_DIR}/include")
target_compile_features(japic_ipc PUBLIC c_std_99)
set_target_properties(japic_ipc PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(WIN32)
    target_link_libraries(japic_ipc PUBLIC ws2_32)
endif()

add_library(japic_ipc_worker_runtime STATIC backends/ipc_worker_common.c)
target_include_directories(japic_ipc_worker_runtime PUBLIC "${JAPIC_SOURCE_DIR}/include")
target_link_libraries(japic_ipc_worker_runtime PUBLIC japic_ipc japic_direct japic_loader)
target_compile_features(japic_ipc_worker_runtime PUBLIC c_std_99)

add_executable(japic_ipc_worker examples/japic_ipc_worker.c)
target_include_directories(japic_ipc_worker PRIVATE "${JAPIC_SOURCE_DIR}/include")
target_link_libraries(japic_ipc_worker PRIVATE japic_ipc)
target_compile_features(japic_ipc_worker PRIVATE c_std_99)

add_library(japic_loader STATIC backends/plugin_loader.c)
target_include_directories(japic_loader PUBLIC "${JAPIC_SOURCE_DIR}/include")
target_link_libraries(japic_loader PUBLIC japic_direct)
target_compile_features(japic_loader PUBLIC c_std_99)
if(UNIX AND NOT APPLE)
    target_link_libraries(japic_loader PUBLIC ${CMAKE_DL_LIBS})
endif()

if(JAPIC_BUILD_ENGINE_STUBS)
    add_library(japic_engine_stubs STATIC engines/adapter_spidermonkey.cpp)
    target_include_directories(japic_engine_stubs PUBLIC "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_engine_stubs PUBLIC japic_direct)
    target_compile_features(japic_engine_stubs PUBLIC c_std_99 cxx_std_11)
endif()

if(JAPIC_BUILD_EXAMPLES)
    add_library(japic_demo_plugin STATIC examples/japic_demo_plugin.c)
    target_include_directories(japic_demo_plugin PUBLIC "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_demo_plugin PUBLIC japic_direct)
    target_compile_features(japic_demo_plugin PUBLIC c_std_99)

    add_library(japic_minimal_plugin STATIC examples/minimal_plugin.c)
    target_include_directories(japic_minimal_plugin PUBLIC "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_minimal_plugin PUBLIC japic_direct)
    target_compile_features(japic_minimal_plugin PUBLIC c_std_99)

    add_library(japic_demo_shared SHARED examples/japic_demo_plugin.c)
    target_include_directories(japic_demo_shared PUBLIC "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_demo_shared PUBLIC japic_direct)
    target_compile_features(japic_demo_shared PUBLIC c_std_99)

    add_library(japic_fs_shared SHARED examples/japic_fs_plugin.c)
    target_include_directories(japic_fs_shared PUBLIC "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_fs_shared PUBLIC japic_direct)
    target_compile_features(japic_fs_shared PUBLIC c_std_99)

    add_library(japic_net_shared SHARED examples/japic_net_plugin.c)
    target_include_directories(japic_net_shared PUBLIC "${JAPIC_SOURCE_DIR}/include")
    target_link_libraries(japic_net_shared PUBLIC japic_direct)
    target_compile_features(japic_net_shared PUBLIC c_std_99)
endif()

include("${JAPIC_CMAKE_DIR}/japic_std.cmake")

# Engine-specific bundle definitions live in cmakes/. They are currently
# DIRECT-only; IPC_SANDBOX builds the transport/protocol layer without
# accidentally embedding an in-process engine adapter.
if(JAPIC_BACKEND STREQUAL "DIRECT")
    include("${JAPIC_CMAKE_DIR}/japic_hermes.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_quickjs.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_jerryscript.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_duktape.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_xs.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_libjs.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_espruino.cmake")
else()
    message(STATUS
        "JAPIC_BACKEND=IPC_SANDBOX: engine bundles are built only for worker targets")
    include("${JAPIC_CMAKE_DIR}/japic_quickjs.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_duktape.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_jerryscript.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_hermes.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_xs.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_libjs.cmake")
    include("${JAPIC_CMAKE_DIR}/japic_espruino.cmake")
endif()
include("${JAPIC_CMAKE_DIR}/japic_tests.cmake")
