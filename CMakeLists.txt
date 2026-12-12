cmake_minimum_required(VERSION 3.16)
project(japic LANGUAGES C CXX)

include(CTest)

set(JAPIC_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(JAPIC_CMAKE_DIR "${JAPIC_SOURCE_DIR}/cmakes")

option(JAPIC_BUILD_ENGINE_STUBS "Build placeholder engine adapters" ON)
option(JAPIC_BUILD_EXAMPLES "Build example plugins" ON)

add_library(japic_direct STATIC
    backends/backend_direct.c
    backends/api_helpers.c
    backends/permissions.c
)
target_include_directories(japic_direct PUBLIC "${JAPIC_SOURCE_DIR}/include")
target_compile_features(japic_direct PUBLIC c_std_99)
set_target_properties(japic_direct PROPERTIES POSITION_INDEPENDENT_CODE ON)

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

# Engine-specific bundle definitions live in cmakes/.
include("${JAPIC_CMAKE_DIR}/japic_hermes.cmake")
include("${JAPIC_CMAKE_DIR}/japic_quickjs.cmake")
include("${JAPIC_CMAKE_DIR}/japic_jerryscript.cmake")
include("${JAPIC_CMAKE_DIR}/japic_duktape.cmake")
include("${JAPIC_CMAKE_DIR}/japic_tests.cmake")
