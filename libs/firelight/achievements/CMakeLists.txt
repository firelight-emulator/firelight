cmake_minimum_required(VERSION 3.22.1)

add_library(firelight_achievements STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/rcheevos_client.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/achievement_service.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/game_session.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/rcheevos_gateway.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/event_handler.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/sqlite_achievement_repository.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/offline_responses.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/conversions.cpp
)

target_include_directories(firelight_achievements
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/include
        PRIVATE ${CMAKE_SOURCE_DIR}/include/rcheevos
        PUBLIC ${CMAKE_SOURCE_DIR}/include
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src/rcheevos
        INTERFACE ${CMAKE_CURRENT_LIST_DIR}/include)

target_link_libraries(firelight_achievements
        PRIVATE spdlog::spdlog
        PRIVATE nlohmann_json::nlohmann_json
        PRIVATE firelight_util
        PRIVATE SQLiteCpp
        PRIVATE sqlite3
        PRIVATE rcheevos)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

add_executable(firelight_achievements_test
        ${CMAKE_CURRENT_LIST_DIR}/tests/main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/fake_ra_server.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/achievements_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/account_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/achievement_data_repository_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/achievement_data_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/conversions_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/gateway_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/hardcore_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/offline_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/offline_responses_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/progress_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/repository_test.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/session_flow_test.cpp
)
target_include_directories(firelight_achievements_test
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/tests
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/src
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/include
        PRIVATE ${CMAKE_SOURCE_DIR}/include
        PRIVATE ${CMAKE_SOURCE_DIR}/include/rcheevos
        PRIVATE ${CMAKE_SOURCE_DIR}/include/libretro
)
target_link_libraries(firelight_achievements_test
        PRIVATE firelight_achievements
        PRIVATE firelight_util
        PRIVATE rcheevos
        PRIVATE SQLiteCpp
        PRIVATE sqlite3
        PRIVATE GTest::gtest
        PRIVATE nlohmann_json::nlohmann_json
        PRIVATE spdlog::spdlog
)
gtest_discover_tests(firelight_achievements_test)
