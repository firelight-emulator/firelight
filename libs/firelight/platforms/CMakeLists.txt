find_package(spdlog REQUIRED)
cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_CXX_STANDARD 20)

add_library(firelight_platforms STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/platform_service.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/controller_pads.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/platform_catalog.cpp
)

target_include_directories(firelight_platforms
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include
        PUBLIC ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(firelight_platforms
        PRIVATE spdlog::spdlog
        PRIVATE rcheevos
)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

add_executable(firelight_platforms_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/platform_service_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/controller_type_test.cpp
)
target_include_directories(firelight_platforms_test
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/tests
)
target_link_libraries(firelight_platforms_test
        PRIVATE firelight_platforms
        PRIVATE GTest::gtest
        PRIVATE rcheevos
)
gtest_discover_tests(firelight_platforms_test)

