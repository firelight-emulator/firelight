cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_CXX_STANDARD 20)

add_library(firelight_controls STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/layout.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/session_port_setup_source.cpp
        include/firelight/controls/feedback.hpp
)

target_include_directories(firelight_controls
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include
)

target_link_libraries(firelight_controls
        PUBLIC firelight_platforms
)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

add_executable(firelight_controls_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/layout_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/frame_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/port_setup_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/session_port_setup_source_test.cpp
)
target_link_libraries(firelight_controls_test
        PRIVATE firelight_controls
        PRIVATE GTest::gtest
)
gtest_discover_tests(firelight_controls_test)
