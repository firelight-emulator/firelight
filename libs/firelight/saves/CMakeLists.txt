cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_CXX_STANDARD 20)

find_package(nlohmann_json REQUIRED)
find_package(spdlog REQUIRED)

add_library(firelight_saves STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/metadata_files.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/save_manager.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/save_paths.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/savefile.cpp
)

set_target_properties(firelight_saves PROPERTIES AUTOMOC OFF)

target_include_directories(firelight_saves
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include
        PUBLIC ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(firelight_saves
        PRIVATE firelight_util
        PRIVATE nlohmann_json::nlohmann_json
        PRIVATE spdlog::spdlog
)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

add_executable(firelight_saves_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/metadata_files_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/save_manager_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/save_paths_test.cpp
)
target_include_directories(firelight_saves_test
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/tests
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src
        PRIVATE ${CMAKE_SOURCE_DIR}/include
)
target_link_libraries(firelight_saves_test
        PRIVATE firelight_saves
        PRIVATE GTest::gtest
        PRIVATE nlohmann_json::nlohmann_json
        PRIVATE spdlog::spdlog
)
gtest_discover_tests(firelight_saves_test)
