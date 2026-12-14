if(NOT JAPIC_BUNDLE_STD OR NOT JAPIC_BUNDLE_STD_FS)
    return()
endif()

if(TARGET japic_std_fs)
    return()
endif()

add_library(japic_std_fs STATIC
    "${JAPIC_SOURCE_DIR}/std/fs/japic_std_fs.c")
target_include_directories(japic_std_fs PUBLIC
    "${JAPIC_SOURCE_DIR}/include")
target_link_libraries(japic_std_fs PUBLIC japic_direct)
target_compile_features(japic_std_fs PUBLIC c_std_99)
target_compile_definitions(japic_std_fs PUBLIC
    JAPIC_BUNDLE_STD=1
    JAPIC_BUNDLE_STD_FS=1
    JAPIC_STD_FS_STATIC=1
    JAPIC_STD_BASE="${JAPIC_STD_BASE}")

set(JAPIC_STD_LIBRARIES "${JAPIC_STD_LIBRARIES};japic_std_fs"
    CACHE INTERNAL "Libraries enabled by the japic standard bundle" FORCE)
