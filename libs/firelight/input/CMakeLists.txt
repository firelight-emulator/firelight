cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_CXX_STANDARD 20)
find_package(Qt6 REQUIRED COMPONENTS Core Gui)
find_package(SDL2 REQUIRED)
find_package(spdlog REQUIRED)
find_package(nlohmann_json REQUIRED)

add_library(firelight_input STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/default_bindings.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/key.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/shaping.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/evaluate.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/shortcut_mapping.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/shortcut_registry.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/shortcut_engine.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/gamepad_profile.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/igamepad.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/input_service.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/sqlite_controller_repository.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/keyboard_input_handler.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/sdl_controller.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/input_service_impl.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/sdl_devices.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/gamepad_input.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/keyboard_keycodes.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/firelight/input/keyboard_input_handler.hpp
        ${CMAKE_CURRENT_LIST_DIR}/src/player_slots.cpp
)
target_include_directories(firelight_input
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src
        PUBLIC ${CMAKE_CURRENT_LIST_DIR}/include
        PUBLIC ${CMAKE_SOURCE_DIR}/include
        PRIVATE ${CMAKE_SOURCE_DIR}/thirdparty/SQLiteCpp/include
)
target_link_libraries(firelight_input
        PUBLIC Qt6::Core
        PRIVATE Qt6::Gui
        PRIVATE SDL2::SDL2
        PRIVATE spdlog::spdlog
        PRIVATE SQLiteCpp
        PUBLIC nlohmann_json::nlohmann_json
        PUBLIC firelight_controls
        PUBLIC firelight_platforms
)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

add_executable(firelight_input_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/test_gamepad.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/input_model_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/input_service_impl_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/controller_repository_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/shortcut_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/gamepad_profile_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/shortcut_registry_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/analog_cursor_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/input_frame_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/gamepad_input_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/keyboard_input_handler_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/controller_input_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/sdl_devices_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/player_slots_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/default_bindings_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/key_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/shaping_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/feedback_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/evaluate_test.cpp
)
target_include_directories(firelight_input_test
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/tests
        PRIVATE ${CMAKE_SOURCE_DIR}/thirdparty/SQLiteCpp/include
)

# The authored file, not the deployed copy: the shipped-catalog test should guard
# what a developer edits regardless of whether firelight was built.
target_compile_definitions(firelight_input_test PRIVATE
        FL_SHORTCUTS_FILE="${CMAKE_SOURCE_DIR}/data/shortcuts.json")
target_link_libraries(firelight_input_test
        PRIVATE firelight_input
        PRIVATE Qt6::Core
        PRIVATE Qt6::Gui
        PRIVATE SDL2::SDL2
        PRIVATE SQLiteCpp
        PRIVATE GTest::gtest
)
gtest_discover_tests(firelight_input_test)
