if(NOT JAPIC_BUNDLE_STD OR NOT JAPIC_BUNDLE_STD_BASE64)
    return()
endif()

if(TARGET japic_std_base64)
    return()
endif()

add_library(japic_std_base64 STATIC
    "${JAPIC_SOURCE_DIR}/std/base64/japic_std_base64.c")
target_include_directories(japic_std_base64 PUBLIC "${JAPIC_SOURCE_DIR}/include")
target_link_libraries(japic_std_base64 PUBLIC japic_direct)
target_compile_features(japic_std_base64 PUBLIC c_std_99)
target_compile_definitions(japic_std_base64 PUBLIC
    JAPIC_BUNDLE_STD=1 JAPIC_BUNDLE_STD_BASE64=1
    JAPIC_STD_BASE="${JAPIC_STD_BASE}")
set(JAPIC_STD_LIBRARIES "${JAPIC_STD_LIBRARIES};japic_std_base64"
    CACHE INTERNAL "Libraries enabled by the japic standard bundle" FORCE)
