cmake_minimum_required(VERSION 3.22.1)

find_package(nlohmann_json REQUIRED)

add_library(firelight_settings STATIC
        src/sqlite_settings_repository.cpp
        src/game_settings.cpp
        src/settings_service.cpp
        src/settings_catalog.cpp
        src/settings_index.cpp
        src/firelight/settings/sqlite_settings_repository.hpp
        src/setting_watcher.cpp
)

# TODO remove once I move the automoc stuff below the imports
set_target_properties(firelight_settings PROPERTIES AUTOMOC OFF)

target_include_directories(firelight_settings
        PRIVATE src
        PUBLIC include
        PRIVATE ${CMAKE_SOURCE_DIR}/include
        PRIVATE ${CMAKE_SOURCE_DIR}/thirdparty/SQLiteCpp/include
)

target_link_libraries(firelight_settings
        PRIVATE firelight_util
        PRIVATE spdlog::spdlog
        PRIVATE SQLiteCpp
        PRIVATE sqlite3
        PRIVATE nlohmann_json::nlohmann_json
)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

add_executable(firelight_settings_test
        tests/main.cpp
        tests/game_settings_test.cpp
        tests/setting_definition_test.cpp
        tests/setting_watcher_test.cpp
        tests/settings_catalog_test.cpp
        tests/settings_index_test.cpp
        tests/settings_service_test.cpp
        tests/sqlite_settings_repository_core_options_test.cpp
        tests/sqlite_settings_repository_test.cpp
)
target_include_directories(firelight_settings_test
        PRIVATE src
        PRIVATE tests
        PRIVATE ${CMAKE_SOURCE_DIR}/include
        PRIVATE ${CMAKE_SOURCE_DIR}/thirdparty/SQLiteCpp/include
)
target_link_libraries(firelight_settings_test
        PRIVATE firelight_settings
        PRIVATE firelight_util
        PRIVATE spdlog::spdlog
        PRIVATE SQLiteCpp
        PRIVATE sqlite3
        PRIVATE nlohmann_json::nlohmann_json
        PRIVATE GTest::gtest
)
gtest_discover_tests(firelight_settings_test)
