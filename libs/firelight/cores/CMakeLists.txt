cmake_minimum_required(VERSION 3.22.1)
set(CMAKE_CXX_STANDARD 20)

find_package(nlohmann_json REQUIRED)

add_library(firelight_cores STATIC
        src/platform_cores.cpp
)

target_include_directories(firelight_cores
        PUBLIC include
        PRIVATE ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(firelight_cores
        PRIVATE firelight_platforms
        PRIVATE spdlog::spdlog
)
