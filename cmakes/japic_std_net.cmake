if(NOT JAPIC_BUNDLE_STD OR NOT JAPIC_BUNDLE_STD_NET)
    return()
endif()

if(TARGET japic_std_net)
    return()
endif()

add_library(japic_std_net STATIC
    "${JAPIC_SOURCE_DIR}/std/net/japic_std_net.c")
target_include_directories(japic_std_net PUBLIC "${JAPIC_SOURCE_DIR}/include")
target_link_libraries(japic_std_net PUBLIC japic_direct)
target_compile_features(japic_std_net PUBLIC c_std_99)
target_compile_definitions(japic_std_net PUBLIC
    JAPIC_BUNDLE_STD=1 JAPIC_BUNDLE_STD_NET=1
    JAPIC_STD_BASE="${JAPIC_STD_BASE}")
set(JAPIC_STD_LIBRARIES "${JAPIC_STD_LIBRARIES};japic_std_net"
    CACHE INTERNAL "Libraries enabled by the japic standard bundle" FORCE)
