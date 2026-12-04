cmake_minimum_required(VERSION 3.22.1)
project(rcheevos)

add_compile_definitions(RC_DISABLE_LUA)
#add_compile_definitions(RC_CLIENT_SUPPORTS_EXTERNAL)

set(CMAKE_CXX_STANDARD 20)

set(RCHEEVOS_SRC_DIR ${CMAKE_SOURCE_DIR}/libs/rcheevos/src)

file(GLOB RCHEEVOS_SOURCES CONFIGURE_DEPENDS
        ${RCHEEVOS_SRC_DIR}/api/*.c
        ${RCHEEVOS_SRC_DIR}/client/*.c
        ${RCHEEVOS_SRC_DIR}/hash/*.c
        ${RCHEEVOS_SRC_DIR}/libretro/*.c
        ${RCHEEVOS_SRC_DIR}/runtime/*.c
        ${RCHEEVOS_SRC_DIR}/util/*.c)

add_library(rcheevos STATIC ${RCHEEVOS_SOURCES})

target_include_directories(rcheevos PUBLIC
        ${CMAKE_SOURCE_DIR}/libs/rcheevos/include
        ${RCHEEVOS_SRC_DIR}/libretro
        ${CMAKE_SOURCE_DIR}/include/libretro)