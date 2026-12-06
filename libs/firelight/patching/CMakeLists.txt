# TODO: NEEDS REVIEW
cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_CXX_STANDARD 20)

find_package(ZLIB REQUIRED)
find_package(spdlog REQUIRED)

add_library(firelight_patching STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/ips_patch.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/pm_star_rod_mod_patch.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/yay_0_codec.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/ups_patch.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/bps_patch.cpp
)

# The module is Qt-free (no Q_OBJECT), so no moc is needed. Turn off AUTOMOC
# (inherited ON from the parent) to avoid an empty-autogen dependency cycle.
set_target_properties(firelight_patching PROPERTIES AUTOMOC OFF)

target_include_directories(firelight_patching
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include
)

target_link_libraries(firelight_patching
        PRIVATE spdlog::spdlog
        PRIVATE ZLIB::ZLIB
)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

add_executable(firelight_patching_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/bps_patch_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/ips_patch_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/pm_star_rod_mod_patch_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/ups_patch_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/util_test.cpp
)
target_link_libraries(firelight_patching_test
        PRIVATE firelight_patching
        PRIVATE spdlog::spdlog
        PRIVATE ZLIB::ZLIB
        PRIVATE GTest::gtest
)
target_compile_definitions(firelight_patching_test PRIVATE
        FL_PATCHING_TEST_RESOURCES_DIR="${CMAKE_CURRENT_LIST_DIR}/test_resources"
)
gtest_discover_tests(firelight_patching_test)
