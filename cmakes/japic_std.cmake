option(JAPIC_BUNDLE_STD_PATH "Bundle the standard path module" OFF)
option(JAPIC_BUNDLE_STD_NET "Bundle the standard network module" OFF)
option(JAPIC_BUNDLE_STD_ENV "Bundle the standard environment module" OFF)
option(JAPIC_BUNDLE_STD_BASE64 "Bundle the standard base64 module" OFF)

if(NOT JAPIC_BUNDLE_STD)
    return()
endif()
set(JAPIC_STD_LIBRARIES "" CACHE INTERNAL
    "Libraries enabled by the japic standard bundle")

add_compile_definitions(JAPIC_STD_BASE="${JAPIC_STD_BASE}")

if(JAPIC_BUNDLE_STD_FS)
    include("${JAPIC_CMAKE_DIR}/japic_std_fs.cmake")
endif()
if(JAPIC_BUNDLE_STD_PATH)
    include("${JAPIC_CMAKE_DIR}/japic_std_path.cmake")
endif()
if(JAPIC_BUNDLE_STD_NET)
    include("${JAPIC_CMAKE_DIR}/japic_std_net.cmake")
endif()
if(JAPIC_BUNDLE_STD_ENV)
    include("${JAPIC_CMAKE_DIR}/japic_std_env.cmake")
endif()
if(JAPIC_BUNDLE_STD_BASE64)
    include("${JAPIC_CMAKE_DIR}/japic_std_base64.cmake")
endif()

if(JAPIC_STD_LIBRARIES)
    # Apply enabled standard libraries to engine and worker targets declared
    # by the engine-specific CMake includes that follow this file.
    link_libraries(${JAPIC_STD_LIBRARIES})
endif()
