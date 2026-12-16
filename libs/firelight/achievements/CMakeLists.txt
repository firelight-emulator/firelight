cmake_minimum_required(VERSION 3.22.1)

add_library(firelight_achievements STATIC
        ${CMAKE_CURRENT_LIST_DIR}/src/rcheevos_client.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/achievement_service.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/game_session.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/rcheevos_gateway.cpp
        ${CMAKE_CURRENT_LIST_DIR}/src/event_handler.cpp

)

target_include_directories(firelight_achievements
        PRIVATE ${CMAKE_CURRENT_LIST_DIR}/include
        PRIVATE ${CMAKE_SOURCE_DIR}/include/rcheevos
        PRIVATE ${CMAKE_SOURCE_DIR}/include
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