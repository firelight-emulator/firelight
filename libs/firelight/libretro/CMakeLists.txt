cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_CXX_STANDARD 20)

find_package(Qt6 REQUIRED COMPONENTS Core)
find_package(SDL2 REQUIRED)
find_package(spdlog REQUIRED)

add_library(firelight_libretro STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/core.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/core_environment.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/libretro_dll.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/game.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/core_input_adapter.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/core_input_profiles.cpp
)

target_include_directories(firelight_libretro
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include
        PUBLIC ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(firelight_libretro
        PUBLIC firelight_controls
        PUBLIC Qt6::Core
        PRIVATE SDL2::SDL2
        PRIVATE spdlog::spdlog
)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

# A libretro core that records what the frontend does, loaded by core_test.cpp
add_library(firelight_test_core SHARED
        ${CMAKE_CURRENT_LIST_DIR}/tests/test_core.cpp
)
target_include_directories(firelight_test_core PRIVATE ${CMAKE_SOURCE_DIR}/include)

add_executable(firelight_libretro_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/core_input_adapter_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/core_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/core_input_profiles_test.cpp
)
target_link_libraries(firelight_libretro_test
        PRIVATE firelight_libretro
        PRIVATE firelight_cores
        PRIVATE GTest::gtest
)
target_compile_definitions(firelight_libretro_test PRIVATE TEST_CORE_PATH="$<TARGET_FILE:firelight_test_core>")
add_dependencies(firelight_libretro_test firelight_test_core)
gtest_discover_tests(firelight_libretro_test)
