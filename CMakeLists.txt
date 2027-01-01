cmake_minimum_required(VERSION 3.24.0...3.31.6)
project(firelight
        VERSION 0.12.2
        DESCRIPTION "A libretro-based emulation frontend that aims to be the easiest way to play your retro games, discover awesome mods for those games, and just have a dang good time."
        #    HOMEPAGE_URL ""
        LANGUAGES CXX
)

set(FL_VER_FULL "${PROJECT_VERSION}")
set(FL_VER_MAJOR "${PROJECT_VERSION_MAJOR}")
set(FL_VER_MINOR "${PROJECT_VERSION_MINOR}")
set(FL_VER_PATCH "${PROJECT_VERSION_PATCH}")
set(FL_DESCRIPTION "${PROJECT_DESCRIPTION}")

set(QT_QML_GENERATE_QMLLS_INI ON)

#include(${CMAKE_SOURCE_DIR}/cmake/rcheevos.cmake)
#include(${CMAKE_SOURCE_DIR}/cmake/clang-checks.cmake)
set(CMAKE_OSX_ARCHITECTURES "arm64")
set(VCPKG_DISABLE_COMPILER_TRACKING ON)

set(QT_NO_PRIVATE_MODULE_WARNING ON)
set(CMAKE_BUILD_RPATH ${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET})

# list(APPEND CMAKE_PREFIX_PATH "/Users/alexcharles/Qt/6.7.2/macos" "/opt/homebrew" "C:/Qt/Qt-6.9.0")

# list(APPEND CMAKE_INCLUDE_PATH "/opt/homebrew/include")

list(APPEND CMAKE_PREFIX_PATH "C:/msys64/mingw64")

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Build static libraries by default to avoid issues with shared library deployment
option(BUILD_SHARED_LIBS "Build shared libraries" OFF)

#option(ENABLE_ASAN "Enable Address Sanitizer" ON)
#if(ENABLE_ASAN)
#    message(STATUS "AddressSanitizer (ASan) enabled.")
#    # Check if the compiler is Clang or GCC (ASan flag is the same)
#    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
#        add_compile_options(-fsanitize=address -g) # Add -g for debug symbols
#        add_link_options(-fsanitize=address)
#        # For older CMake versions that don't support target_link_options, you might use:
#        # target_link_libraries(YourApp PRIVATE -fsanitize=address)
#    else()
#        message(WARNING "ASan requested, but compiler is not Clang or GCC. ASan not enabled.")
#    endif()
#endif()

#set(CMAKE_CXX_CLANG_TIDY clang-tidy -checks=-*,readability-*)

#set(VCPKG_TRACE_FIND_PACKAGE ON)

#include(FetchContent)
#FetchContent_Declare(
#        QtAndroidCMake
#        GIT_REPOSITORY https://github.com/LaurentGomila/qt-android-cmake
#        GIT_TAG master
#)
#FetchContent_MakeAvailable(QtAndroidCMake)

#set(CMAKE_INSTALL_RPATH "")

#set(QT_ENABLE_VERBOSE_DEPLOYMENT ON)

# set(QT6_DIR "C:/Qt/Qt-6.9.0")


find_package(PkgConfig REQUIRED)
pkg_check_modules(AVCODEC REQUIRED IMPORTED_TARGET libavcodec)
pkg_check_modules(AVFORMAT REQUIRED IMPORTED_TARGET libavformat)
pkg_check_modules(AVUTIL REQUIRED IMPORTED_TARGET libavutil)
pkg_check_modules(SWSCALE REQUIRED IMPORTED_TARGET libswscale)
pkg_check_modules(SWRESAMPLE REQUIRED IMPORTED_TARGET libswresample)

find_package(SDL2 REQUIRED)
find_package(spdlog REQUIRED)
# find_package(FFMPEG REQUIRED COMPONENTS AVCODEC AVFORMAT AVUTIL SWSCALE SWRESAMPLE)
find_package(Qt6 6.11 REQUIRED COMPONENTS Quick Gui OpenGL QuickControls2 Quick3D Sql QuickTest Multimedia Network Widgets Svg ShaderTools REQUIRED)
if (Qt6_VERSION VERSION_GREATER_EQUAL 6.10.0)
    find_package(Qt6 OPTIONAL_COMPONENTS
            GuiPrivate
    )
endif ()
find_package(cpr REQUIRED)
find_package(GTest REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(LibArchive REQUIRED)
#find_package(PkgConfig REQUIRED)
#pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavcodec libavformat libswresample)
qt6_standard_project_setup(REQUIRES 6.11)

# Discover tests at test time rather than build time to avoid issues with test discovery in certain environments
set(CMAKE_GTEST_DISCOVER_TESTS_DISCOVERY_MODE PRE_TEST)

#add_compile_definitions(QT_QML_DEBUG)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
#set(QT_VERSION_MAJOR 6)

#include(${CMAKE_SOURCE_DIR}/libs/qwindowkit/CMakeLists.txt)
include(${CMAKE_SOURCE_DIR}/cmake/rcheevos.cmake)

##################################################
# Add Firelight modules
##################################################
add_subdirectory(libs/firelight/achievements)
add_subdirectory(libs/firelight/activity)
add_subdirectory(libs/firelight/audio)
add_subdirectory(libs/firelight/controls)
add_subdirectory(libs/firelight/cores)
add_subdirectory(libs/firelight/input)
add_subdirectory(libs/firelight/libretro)
add_subdirectory(libs/firelight/monitoring)
add_subdirectory(libs/firelight/patching)
add_subdirectory(libs/firelight/platforms)
add_subdirectory(libs/firelight/saves)
add_subdirectory(libs/firelight/settings)
add_subdirectory(libs/firelight/util)

include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(/opt/homebrew/include)
add_subdirectory(src/app)
add_subdirectory(libs/discord)
add_subdirectory(${CMAKE_SOURCE_DIR}/thirdparty/SQLiteCpp)

# libchdr gives rcheevos a way to read CHD, which its bundled cdreader cannot do.
# Bundled zlib/zstd rather than system ones so the codecs a CHD may use are always
# present regardless of what the build host has installed
set(WITH_SYSTEM_ZLIB OFF CACHE BOOL "" FORCE)
set(WITH_SYSTEM_ZSTD OFF CACHE BOOL "" FORCE)
set(INSTALL_STATIC_LIBS OFF CACHE BOOL "" FORCE)
# EXCLUDE_FROM_ALL means its tests never get built, but CTest would still list them and fail
set(CHDR_WANT_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_SOURCE_DIR}/thirdparty/libchdr EXCLUDE_FROM_ALL)

file(GLOB OLD_QML_FILES
        qml/*.qml
        qml/components/achievements/*.qml
        qml/components/activity/*.qml
        qml/components/transitions/*.qml
        qml/components/rewind/*.qml
        qml/components/library/*.qml
        qml/components/settings/*.qml
        qml/components/emulation/*.qml
        qml/components/controllers/*.qml
        qml/**/*.qml
)
list(FILTER OLD_QML_FILES EXCLUDE REGEX "/qml/v3/")

foreach (QML_FILE ${OLD_QML_FILES})
    get_filename_component(QML_FILE_NAME ${QML_FILE} NAME)
    set_property(SOURCE ${QML_FILE} PROPERTY QT_RESOURCE_ALIAS "${QML_FILE_NAME}")
endforeach ()

set_source_files_properties(qml/Constants.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/ColorPalette.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/AppStyle.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/GeneralSettings.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_library(firelight_old_qml STATIC)

qt_add_qml_module(firelight_old_qml
        URI QMLFirelightOld
        VERSION 1.0
        OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/QMLFirelightOld
        QML_FILES
        ${OLD_QML_FILES}
)

target_link_libraries(firelight_old_qml PRIVATE Qt6::Quick)

file(GLOB QML_FILES
        qml/v3/*.qml
        qml/v3/*/*.qml
        qml/v3/*/*/*.qml
)

list(APPEND QML_FILES ${CMAKE_CURRENT_SOURCE_DIR}/qml/v3/focus_nav.js)
list(APPEND QML_FILES ${CMAKE_CURRENT_SOURCE_DIR}/qml/v3/focus_bump.js)
list(APPEND QML_FILES ${CMAKE_CURRENT_SOURCE_DIR}/qml/v3/slider_slide.js)
list(APPEND QML_FILES ${CMAKE_CURRENT_SOURCE_DIR}/qml/v3/routing/routing.js)

foreach (QML_FILE ${QML_FILES})
    get_filename_component(QML_FILE_NAME ${QML_FILE} NAME)
    set_property(SOURCE ${QML_FILE} PROPERTY QT_RESOURCE_ALIAS "${QML_FILE_NAME}")
endforeach ()

set_source_files_properties(qml/v3/singletons/AppStyle.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/GeneralSettings.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/WindowGeometry.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/AppearanceSettings.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/MaterialSymbols.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/FLUtil.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/FocusCursor.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/SoundEffects.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/singletons/FLDimmer.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/routing/Router.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
set_source_files_properties(qml/v3/routing/PageTransitions.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

add_library(firelight_lib
        src/app/input/session_input.cpp
        src/app/input/input_settings_applier.cpp
        src/app/input/controller_settings_applier.cpp
        src/app/manager_accessor.cpp
        src/app/audio/audio_manager.cpp
        src/app/audio/audio_output_stream.cpp
        src/app/audio/audio_device_selection.cpp
        src/app/audio/audio_device_selection.hpp
        src/app/audio/microphone_stream.cpp
        src/app/audio/qt_microphone.cpp
        src/app/audio/ui_sound_player.cpp
        src/app/audio/ui_sound_player.hpp
        src/app/db/sqlite_userdata_database.cpp
        src/app/input/gui/controller_list_model.cpp
        src/app/saves/gui/savefile_list_model.cpp
        src/gui/eventhandlers/window_resize_handler.cpp
        src/gui/eventhandlers/windows_frame_filter.cpp
        src/gui/eventhandlers/windows_frame_filter.hpp
        src/cli/startup_options.hpp
        src/app/achievements/gui/achievement_list_model.cpp
        src/app/achievements/gui/achievement_list_sort_filter_model.cpp
        src/gui/router.cpp
        src/gui/platform_list_model.cpp
        src/app/libretro/core_configuration.cpp
        src/gui/models/shop/shop_item_model.cpp
        src/app/saves/gui/suspend_point_list_model.cpp
        src/gui/game_image_provider.cpp
        src/app/audio/SfxPlayer.cpp
        src/gui/eventhandlers/input_method_detection_handler.cpp
        src/app/library/gui/entry_list_model.cpp
        src/app/emulator_item_renderer.cpp
        src/app/emulator_item.cpp
        src/app/input/gui/gamepad_status_item.cpp
        src/app/library/gui/library_entry_item.cpp
        src/app/achievements/gui/AchievementSetItem.cpp
        src/app/achievements/gui/retro_achievements_game_item.cpp
        src/app/mods/gui/ModInfoItem.cpp
        src/app/mods/SqliteModRepository.cpp
        src/app/saves/gui/suspend_points_item.cpp
        src/app/discord/discord_manager.cpp
        src/app/library/gui/playlist_item_model.cpp
        src/app/library/gui/entry_sort_filter_list_model.cpp
        src/gui/filesystem_utils.cpp
        src/app/saves/gui/save_files_item.cpp
        src/app/library/gui/content_directory_model.cpp
        src/app/input/gui/input_mappings_model.cpp
        src/gui/gamepad_profile_item.cpp
        src/gui/shortcuts_model.cpp
        src/gui/qt_input_service_proxy.cpp
        src/gui/EventEmitter.h
        src/gui/qt_input_service_proxy.hpp
        src/gui/qt_emulation_service_proxy.cpp
        src/gui/qt_emulation_service_proxy.hpp
        src/image_cache.cpp
        src/app/emulation/emulation_service.cpp
        src/app/emulation/emulator_instance.cpp
        src/app/emulation/shortcut_actions.cpp
        src/app/emulation/shortcut_dispatcher.cpp
        src/app/libretro/core_option_defaults.cpp
        libs/firelight/cores/src/platform_cores.cpp
        src/gui/models/game_activity_list_model.cpp
        src/gui/models/game_activity_list_model.hpp
        src/app/service_accessor.cpp
        src/app/service_accessor.hpp
        src/gui/qt_achievement_service_proxy.cpp
        src/gui/qt_achievement_service_proxy.hpp
        src/gui/qt_save_manager_proxy.cpp
        src/gui/qt_settings_catalog_proxy.cpp
        src/cli/cli_app.cpp
        src/cli/data_dirs.cpp
        src/cli/launch_verifier.cpp
        src/gui/image_utils.cpp
        src/gui/models/setting_binding.cpp
        src/gui/focus_action.hpp
        src/gui/focus_info.hpp
        src/gui/focus/candidate_collector.cpp
        src/gui/focus/candidate_collector.hpp
        src/gui/focus/focus_arbiter.cpp
        src/gui/focus/focus_arbiter.hpp
        src/gui/focus/focus_navigator.cpp
        src/gui/focus/focus_navigator.hpp
        src/gui/focus/spatial_resolver.cpp
        src/gui/focus/spatial_resolver.hpp
        src/app/cpr_http_client.cpp
        src/app/qt_credential_store.cpp
)

target_compile_definitions(firelight_lib PUBLIC FL_VERSION="${FL_VER_FULL}")

target_include_directories(firelight_lib PUBLIC ${SDL2_INCLUDE_DIRS} ${FFMPEG_INCLUDE_DIRS} include ${CMAKE_SOURCE_DIR}/src/app ${CMAKE_SOURCE_DIR}/src)
target_include_directories(firelight_lib PRIVATE ${CMAKE_SOURCE_DIR}/libs/firelight/input/src ${CMAKE_SOURCE_DIR}/thirdparty/CLI11)
target_link_directories(firelight_lib PUBLIC ${FFMPEG_LIBRARY_DIRS} ${CMAKE_SOURCE_DIR}/lib/discord_social_sdk/lib/debug)

if (WIN32)
    target_link_libraries(firelight_lib PUBLIC mingw32 dwmapi)
endif ()

target_link_libraries(firelight_lib PUBLIC
        SDL2::SDL2
        z
        nlohmann_json::nlohmann_json
        SQLiteCpp
        sqlite3
        Qt6::Gui
        Qt6::Quick
        Qt6::OpenGL
        Qt6::QuickControls2
        Qt6::Quick3D
        Qt6::Sql
        Qt6::QuickTest
        Qt6::Multimedia
        Qt6::GuiPrivate
        Qt6::Network
        Qt6::Widgets
        # ${FFMPEG_LIBRARIES}
        PkgConfig::AVCODEC
        PkgConfig::AVFORMAT
        PkgConfig::AVUTIL
        # Add other PkgConfig::<PREFIX> targets as needed
        PkgConfig::SWSCALE
        PkgConfig::SWRESAMPLE
        LibArchive::LibArchive
        spdlog::spdlog
        cpr::cpr
        library
        rcheevos
        discord
        firelight_achievements
        firelight_activity
        firelight_audio
        firelight_cores
        firelight_controls
        firelight_input
        firelight_libretro
        firelight_monitoring
        firelight_patching
        firelight_platforms
        firelight_saves
        firelight_settings
        firelight_util
)

# qt_import_plugins(firelight_lib
#         INCLUDE QFFmpegMediaPlugin)

if (WIN32)
    configure_file(
            "${CMAKE_CURRENT_SOURCE_DIR}/app_resources.rc.in"
            "${CMAKE_CURRENT_BINARY_DIR}/app_resources.rc"
            @ONLY)
    set(FL_WINDOWS_RESOURCE "${CMAKE_CURRENT_BINARY_DIR}/app_resources.rc")
else ()
    set(FL_WINDOWS_RESOURCE "")
endif ()

# main code
qt6_add_executable(firelight
        resources.qrc
        ${FL_WINDOWS_RESOURCE}
        src/main.cpp
        src/gui/models/emulation_settings_model.cpp
        src/gui/models/emulation_settings_model.hpp
)


# The SQLite settings repository header is private to its library; only the app and its tests construct one
target_include_directories(firelight PRIVATE libs/firelight/settings/src libs/firelight/input/src)

if (APPLE)
    set(CMAKE_MACOSX_RPATH 1)
    set_target_properties(firelight PROPERTIES
            MACOSX_BUNDLE ON
    )
endif ()

configure_file(${CMAKE_SOURCE_DIR}/qtquickcontrols2.conf ${CMAKE_BINARY_DIR}/qtquickcontrols2.conf COPYONLY)

qt6_add_qml_module(firelight
        URI QMLFirelight
        VERSION 1.0
        QML_FILES
        ${QML_FILES}
)

qt6_add_shaders(firelight "firelight_shaders"
        PREFIX "/qt/qml/QMLFirelight"
        BASE "${CMAKE_SOURCE_DIR}/qml"
        FILES qml/shaders/focus_ring.frag
)

#target_include_directories(firelight PRIVATE ${SDL2_INCLUDE_DIRS})
#target_link_libraries(firelight PRIVATE firelight_lib)
target_link_libraries(firelight PUBLIC
        discord
        firelight_lib
        firelight_old_qmlplugin)

#if (CMAKE_BUILD_TYPE STREQUAL "Release")
#    set_property(TARGET firelight PROPERTY WIN32_EXECUTABLE true)
#endif ()

if (MINGW)
    find_program(MINGW_PATH gcc)
    get_filename_component(MINGW_BIN_DIR ${MINGW_PATH} DIRECTORY)
    get_filename_component(MINGW_DIR ${MINGW_BIN_DIR} DIRECTORY)
    set(SHARED_LIB_DIR "${MINGW_BIN_DIR}")
    set(QT_PLUGIN_DIR "${MINGW_DIR}/share/qt6/plugins")
endif ()

#include(GNUInstallDirs)
install(TARGETS firelight
        RUNTIME_DEPENDENCIES
        PRE_EXCLUDE_REGEXES "api-ms-" "ext-ms-" "Qt6"
        POST_EXCLUDE_REGEXES ".*system32/.*\\.dll"
        DIRECTORIES ${SHARED_LIB_DIR} ${QT_PLUGIN_DIR} "C:/Qt/Qt-6.9.0/bin"
        BUNDLE DESTINATION .
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        FRAMEWORK DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

set(SOURCE_RESOURCES_DIR "${CMAKE_SOURCE_DIR}/test_resources")
set(DEST_RESOURCES_DIR "${CMAKE_BINARY_DIR}/test_resources")

add_custom_target(copy_resources ALL
        COMMAND ${CMAKE_COMMAND} -E echo "Copying test resources from ${SOURCE_RESOURCES_DIR} to ${DEST_RESOURCES_DIR}"
        COMMAND ${CMAKE_COMMAND} -E make_directory ${DEST_RESOURCES_DIR}
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${SOURCE_RESOURCES_DIR} ${DEST_RESOURCES_DIR}
        COMMAND ${CMAKE_COMMAND} -E echo "Copy completed"
        COMMENT "Copying test resources to build directory"
)

if (WIN32)
    file(COPY ${CMAKE_SOURCE_DIR}/_cores/windows DESTINATION ${CMAKE_BINARY_DIR}/system/_cores)
endif (WIN32)

if (UNIX)
    file(COPY ${CMAKE_SOURCE_DIR}/_cores/linux DESTINATION ${CMAKE_BINARY_DIR}/system/_cores)
endif (UNIX)

file(COPY ${CMAKE_SOURCE_DIR}/content.db DESTINATION ${CMAKE_BINARY_DIR}/system)

file(COPY ${CMAKE_SOURCE_DIR}/data/settings DESTINATION ${CMAKE_BINARY_DIR}/system)

add_custom_target(deploy_runtime_data ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:firelight>/system
        COMMAND ${CMAKE_COMMAND} -E rm -rf $<TARGET_FILE_DIR:firelight>/system/settings
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/data/settings
        $<TARGET_FILE_DIR:firelight>/system/settings
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/data/shortcuts.json
        $<TARGET_FILE_DIR:firelight>/system/shortcuts.json
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/gamecontrollerdb.txt
        $<TARGET_FILE_DIR:firelight>/system/gamecontrollerdb.txt
        COMMENT "Deploying data/settings + shortcuts.json + gamecontrollerdb.txt")

add_dependencies(firelight deploy_runtime_data)

#if (DISCORD_SDK_RUNTIME_LIBRARY_FILE AND EXISTS "${DISCORD_SDK_RUNTIME_LIBRARY_FILE}")
#    add_custom_command(TARGET firelight POST_BUILD
#            COMMAND ${CMAKE_COMMAND} -E copy_if_different
#            "${DISCORD_SDK_RUNTIME_LIBRARY_FILE}"
#            $<TARGET_FILE_DIR:firelight> # Copies to the directory where MyGame.exe is built
#            COMMENT "Copying Discord SDK shared library to output directory for MyGame"
#    )
#else ()
#    message(WARNING "DISCORD_SDK_RUNTIME_LIBRARY_FILE is not defined or file does not exist. "
#            "Discord SDK shared library will not be copied. Path: ${DISCORD_SDK_RUNTIME_LIBRARY_FILE}")
#endif ()

if (WIN32)
    file(COPY ${CMAKE_SOURCE_DIR}/lib/discord_social_sdk/bin/release/discord_partner_sdk.dll DESTINATION ${CMAKE_BINARY_DIR})
endif ()

enable_testing()
include(GoogleTest)

add_executable(fl_test
        tests/mocks/mock_library_database.hpp
        tests/app/library/sqlite_library_database_test.cpp
        tests/app/library/playlist_test.cpp
        tests/app/library/library_entry_test.cpp
        tests/app/libretro/core_configuration_test.cpp
        tests/gui/models/emulation_settings_model_test.cpp
        src/gui/models/emulation_settings_model.cpp
        src/gui/models/emulation_settings_model.hpp
        tests/app/event_dispatcher_test.cpp
        tests/app/input/gamepad_status_item_test.cpp
        tests/app/input/session_input_test.cpp
        tests/app/input/input_settings_applier_test.cpp
        tests/app/input/controller_settings_applier_test.cpp
        libs/firelight/input/tests/test_gamepad.cpp

        tests/main.cpp
        tests/app/library/sqlite_user_library_test.cpp
        tests/app/library/rom_file_test.cpp
        tests/app/library/library_scanner_test.cpp
        tests/app/library/library_e2e_test.cpp
        tests/app/library/rom_importer_test.cpp
        tests/app/emulation/emulation_service_test.cpp
        tests/app/emulation/emulator_instance_test.cpp
        tests/app/emulation/emulator_instance_core_test.cpp
        tests/app/emulation/shortcut_actions_test.cpp
        tests/app/emulation/shortcut_dispatcher_test.cpp
        tests/mocks/mock_library.hpp
        tests/app/cli/cli_app_test.cpp
        tests/app/cli/data_dirs_test.cpp
        tests/app/gui/focus_info_test.cpp
        tests/app/gui/focus/candidate_collector_test.cpp
        tests/app/gui/focus/focus_arbiter_test.cpp
        tests/app/gui/focus/focus_navigator_test.cpp
        tests/app/gui/focus/root_key_filter_test.cpp
        tests/app/gui/focus/spatial_resolver_test.cpp
        tests/app/gui/input_method_detection_handler_test.cpp
        tests/app/gui/qt_input_service_proxy_test.cpp
        tests/app/gui/qt_achievement_service_proxy_test.cpp
        tests/app/gui/qt_emulation_service_proxy_test.cpp
        tests/app/gui/shortcuts_model_test.cpp
        tests/app/achievements/retro_achievements_game_item_test.cpp
        tests/app/saves/suspend_points_item_test.cpp
        tests/app/settings/shipped_settings_catalog_test.cpp
        tests/app/audio/audio_manager_test.cpp
        tests/app/audio/qt_microphone_test.cpp
        tests/app/audio/ui_sound_arbitration_test.cpp
        tests/app/audio/ui_sound_player_test.cpp
)

file(GLOB QML_TEST_FILES
        qml/ColorPalette.qml
        qml/Constants.qml
        qml/AppStyle.qml
        #        qml/components/IconButton.qml
        qml/components/FLFocusHighlight.qml
        qml_tests/components/tst_FLFocusHighlight.qml
        #        qml_tests/components/tst_IconButton.qml
        qml_tests/tst_focus_info.qml
        qml_tests/tst_focus_action_lookup.qml
        qml_tests/tst_action_modifiers.qml
        qml_tests/tst_focus_nav.qml
        qml_tests/tst_focus_navigator.qml
        qml_tests/tst_focus_return.qml
        qml_tests/tst_focus_cursor.qml
        qml_tests/tst_root_keys.qml
        qml_tests/tst_click_blocking.qml
        qml_tests/tst_focus_bump.qml
        qml_tests/tst_slider_keys.qml
        qml_tests/tst_routing.qml
        qml_tests/FocusBase.qml
        qml_tests/FocusDerived.qml
        qml/v3/focus_nav.js
        qml/v3/focus_bump.js
        qml/v3/slider_slide.js
        qml/v3/routing/routing.js
        qml/v3/FocusCursor.qml
)

foreach (QML_FILE ${QML_TEST_FILES})
    get_filename_component(QML_FILE_NAME ${QML_FILE} NAME)
    set_property(SOURCE ${QML_FILE} PROPERTY QT_RESOURCE_ALIAS "${QML_FILE_NAME}")
endforeach ()

qt_add_executable(fl_qml_test
        tests/qml_main.cpp
        resources.qrc
)

qt6_add_qml_module(fl_qml_test
        URI QMLFirelightTest
        VERSION 1.0
        QML_FILES
        ${QML_TEST_FILES}
        #        IMPORTS QMLFirelight
)

set_target_properties(fl_qml_test PROPERTIES
        QT_QML_IMPORT_PATHS ${CMAKE_BINARY_DIR}/qml
)

target_link_libraries(fl_qml_test PUBLIC firelight_lib)
target_compile_definitions(fl_qml_test PRIVATE QUICK_TEST_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml_tests")

add_test(NAME QMLTests COMMAND fl_qml_test)

#target_compile_options(fl_test PUBLIC "-fprofile-instr-generate" "-fcoverage-mapping")
#target_link_options(fl_test PUBLIC "-fprofile-instr-generate" "-fcoverage-mapping")

add_dependencies(fl_test copy_resources)

target_compile_definitions(fl_test PRIVATE
        FL_SETTINGS_CATALOG_DIR="${CMAKE_SOURCE_DIR}/data/settings"
        FL_SHORTCUTS_FILE="${CMAKE_SOURCE_DIR}/data/shortcuts.json")

target_include_directories(fl_test PRIVATE ${GTEST_INCLUDE_DIRS} include libs/firelight/settings/src libs/firelight/input/src)
target_link_libraries(fl_test PUBLIC firelight_lib GTest::gmock ${GTEST_BOTH_LIBRARIES})
gtest_discover_tests(fl_test)

add_executable(fl_e2e_test
        tests/e2e/main.cpp
        tests/e2e/launch_e2e_test.cpp
)
add_dependencies(fl_e2e_test firelight)
target_compile_definitions(fl_e2e_test PRIVATE FL_FIRELIGHT_EXE="$<TARGET_FILE:firelight>")
target_include_directories(fl_e2e_test PRIVATE libs/firelight/saves/src)
target_link_libraries(fl_e2e_test PRIVATE
        firelight_activity
        firelight_saves
        SQLiteCpp
        LibArchive::LibArchive
        Qt6::Core
        GTest::gtest
        GTest::gmock)
gtest_discover_tests(fl_e2e_test PROPERTIES LABELS e2e RUN_SERIAL TRUE TIMEOUT 120)
#ctest_coverage_collect_gcov()
#target_compile_options(firelight PRIVATE -Werror -ggdb3 -O0)
#
#add_test(NAME firelight_test COMMAND firelight)

#file(COPY LICENSE.md README.txt DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
#install(FILES LICENSE.md README.txt DESTINATION ${CMAKE_INSTALL_BINDIR})

set(CPACK_PACKAGE_NAME "Firelight")
set(CPACK_PACKAGE_VENDOR "BiscuitCakes")
set(CPACK_PACKAGE_VERSION_MAJOR 0)
set(CPACK_PACKAGE_VERSION_MINOR 9)
set(CPACK_PACKAGE_VERSION_PATCH 5)
set(CPACK_PACKAGE_VERSION "0.12.2")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Firelight")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE.txt")
set(CPACK_PACKAGE_EXECUTABLES "firelight;Firelight")

set(CPACK_NSIS_DISPLAY_NAME "Firelight")
set(CPACK_NSIS_PACKAGE_NAME "Firelight")
set(CPACK_NSIS_UNINSTALL_NAME "Firelight Uninstaller")
set(CPACK_NSIS_MUI_ICON "${CMAKE_SOURCE_DIR}/assets/img/icon.ico")
set(CPACK_NSIS_MUI_UNIICON "${CMAKE_SOURCE_DIR}/assets/img/icon.ico")

set(deploy_tool_options_arg "")
if (APPLE)
    set(deploy_tool_options_arg -hardened-runtime)
elseif (WIN32)
    set(deploy_tool_options_arg --no-compiler-runtime)
endif ()

qt6_generate_deploy_qml_app_script(
        TARGET firelight
        OUTPUT_SCRIPT deploy_script
        #        MACOS_BUNDLE_POST_BUILD
        DEPLOY_TOOL_OPTIONS ${deploy_tool_options_arg}
)


install(
        SCRIPT ${deploy_script}
)

if (WIN32)
    install(
            PROGRAMS
            ${SHARED_LIB_DIR}/libsqlite3-0.dll
            #            ${SHARED_LIB_DIR}/libjpeg-8.dll
            #            ${SHARED_LIB_DIR}/libgio-2.0-0.dll
            #            ${SHARED_LIB_DIR}/libjasper.dll
            #            ${SHARED_LIB_DIR}/libtiff-6.dll
            #            ${SHARED_LIB_DIR}/libwebp-7.dll
            #            ${SHARED_LIB_DIR}/libwebpdemux-2.dll
            #            ${SHARED_LIB_DIR}/libwebpmux-3.dll
            #            ${SHARED_LIB_DIR}/libgobject-2.0-0.dll
            #            ${SHARED_LIB_DIR}/swresample-5.dll
            #            ${SHARED_LIB_DIR}/swscale-8.dll
            #            ${SHARED_LIB_DIR}/libffi-8.dll
            ${CMAKE_SOURCE_DIR}/lib/discord_social_sdk/bin/release/discord_partner_sdk.dll
            TYPE BIN
    )
endif ()

install(
        FILES
        ${CMAKE_SOURCE_DIR}/ca-bundle.crt
        DESTINATION ${CMAKE_INSTALL_BINDIR}/../etc/ssl/certs/
)

install(
        FILES
        ${CMAKE_SOURCE_DIR}/content.db
        ${CMAKE_SOURCE_DIR}/data/shortcuts.json
        ${CMAKE_SOURCE_DIR}/gamecontrollerdb.txt
        DESTINATION ${CMAKE_INSTALL_BINDIR}/system/
)

install(
        DIRECTORY ${CMAKE_SOURCE_DIR}/data/settings
        DESTINATION ${CMAKE_INSTALL_BINDIR}/system/
)


if (WIN32)
    install(
            DIRECTORY
            ${CMAKE_SOURCE_DIR}/_cores/windows
            DESTINATION ${CMAKE_INSTALL_BINDIR}/system/_cores
    )
endif (WIN32)

if (UNIX)
    install(
            DIRECTORY
            ${CMAKE_SOURCE_DIR}/_cores/linux
            DESTINATION ${CMAKE_INSTALL_BINDIR}/system/_cores
    )
endif (UNIX)

set(CPACK_INSTALL_SCRIPT "${CMAKE_SOURCE_DIR}/cpack_portable.cmake")

include(CPack)
