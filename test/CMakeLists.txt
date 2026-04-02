cmake_minimum_required(VERSION 3.20)
project(rpg_creator_tests LANGUAGES CXX)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)

include(GoogleTest)
get_filename_component(PROJECT_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

if(NOT DEFINED PROJECT_OUTPUT_DIR)
    set(PROJECT_OUTPUT_DIR "${CMAKE_BINARY_DIR}/build")
endif()

file(MAKE_DIRECTORY "${PROJECT_OUTPUT_DIR}/test")
file(MAKE_DIRECTORY "${PROJECT_OUTPUT_DIR}/test/runtime")

find_package(GTest QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)
    message(STATUS "GTest not found locally; downloading GoogleTest with FetchContent")
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/03597a01ee50ed33e9dfd640b249b4be3799d395.zip
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

find_package(Threads REQUIRED)

find_package(nlohmann_json CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    find_package(nlohmann_json REQUIRED)
endif()

find_package(Boost REQUIRED COMPONENTS system)

find_package(QT NAMES Qt6 Qt5 QUIET COMPONENTS Core Widgets WebSockets Test)
if(QT_FOUND)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Widgets WebSockets Test)

    add_executable(client_unit_tests
        client/projects/project_member_tests.cpp
        client/projects/permission_management_tests.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
        ${PROJECT_ROOT}/src/client/projects/permission_management.cpp
    )

    target_compile_features(client_unit_tests PRIVATE cxx_std_17)
    target_include_directories(client_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(client_unit_tests PRIVATE
        GTest::gtest
        GTest::gtest_main
        Qt${QT_VERSION_MAJOR}::Core
    )

    gtest_discover_tests(client_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client"
    )


    add_executable(auth_unit_tests
        client/auth/authmenu_tests.cpp
        ${PROJECT_ROOT}/src/client/auth/authmenu.cpp
        ${PROJECT_ROOT}/src/client/auth/authmenu.h
        ${PROJECT_ROOT}/src/client/auth/authmenu.ui
    )

    target_compile_features(auth_unit_tests PRIVATE cxx_std_17)
    target_include_directories(auth_unit_tests PRIVATE
        ${PROJECT_ROOT}/test/client/stubs
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/auth
    )
    target_link_libraries(auth_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::WebSockets
    )

    gtest_discover_tests(auth_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;auth"
    )


    add_executable(project_repository_unit_tests
        client/projects/gestion_projets_basiques_tests.cpp
        ${PROJECT_ROOT}/src/client/projects/gestion_projets_basiques.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
    )

    target_compile_features(project_repository_unit_tests PRIVATE cxx_std_17)
    target_include_directories(project_repository_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(project_repository_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::WebSockets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(project_repository_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;projects"
    )


    add_executable(project_window_unit_tests
        client/projects/project_window_tests.cpp
        ${PROJECT_ROOT}/src/client/projects/project_window.cpp
        ${PROJECT_ROOT}/src/client/projects/project_window.h
        ${PROJECT_ROOT}/src/client/projects/project_window.ui
        ${PROJECT_ROOT}/src/client/projects/gestion_projets_basiques.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
        ${PROJECT_ROOT}/src/client/projects/permission_management.cpp
        ${PROJECT_ROOT}/src/client/projects/role_dialog.cpp
    )

    target_compile_features(project_window_unit_tests PRIVATE cxx_std_17)
    target_include_directories(project_window_unit_tests PRIVATE
        ${PROJECT_ROOT}/test/client/stubs
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(project_window_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::WebSockets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(project_window_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;projects;ui"
    )




    add_executable(sprite_loader_unit_tests
        client/editor/assets/sprite_loader_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(sprite_loader_unit_tests PRIVATE cxx_std_17)
    target_include_directories(sprite_loader_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    get_filename_component(TEST_ASSETS_DIR "${PROJECT_ROOT}/res/assets" ABSOLUTE)
    target_compile_definitions(sprite_loader_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(sprite_loader_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(sprite_loader_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;assets"
    )


    add_executable(sprite_window_unit_tests
        client/editor/assets/sprite_window_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_window.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_window.h
    )

    target_compile_features(sprite_window_unit_tests PRIVATE cxx_std_17)
    target_include_directories(sprite_window_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_link_libraries(sprite_window_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(sprite_window_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;assets;ui"
    )

    add_executable(layer_unit_tests
        client/editor/layers/layer_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(layer_unit_tests PRIVATE cxx_std_17)
    target_include_directories(layer_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(layer_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(layer_unit_tests PRIVATE
        GTest::gtest
        GTest::gtest_main
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(layer_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;layers"
    )

    add_executable(layermanager_unit_tests
        client/editor/layers/layermanager_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layermanager.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(layermanager_unit_tests PRIVATE cxx_std_17)
    target_include_directories(layermanager_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(layermanager_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(layermanager_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(layermanager_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;layers"
    )

    add_executable(objectlayer_unit_tests
        client/editor/layers/objectlayer_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(objectlayer_unit_tests PRIVATE cxx_std_17)
    target_include_directories(objectlayer_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(objectlayer_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(objectlayer_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(objectlayer_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;layers"
    )


    add_executable(pixellayer_unit_tests
        client/editor/layers/pixellayer_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(pixellayer_unit_tests PRIVATE cxx_std_17)
    target_include_directories(pixellayer_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(pixellayer_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(pixellayer_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(pixellayer_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;layers"
    )


    add_executable(outil_unit_tests
        client/editor/tools/outil_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outil.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(outil_unit_tests PRIVATE cxx_std_17)
    target_include_directories(outil_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/tools
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(outil_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(outil_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(outil_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;tools"
    )

    add_executable(outilbrosse_unit_tests
        client/editor/tools/outilbrosse_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilbrosse.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outil.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(outilbrosse_unit_tests PRIVATE cxx_std_17)
    target_include_directories(outilbrosse_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/tools
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(outilbrosse_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(outilbrosse_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(outilbrosse_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;tools"
    )

    add_executable(outilgomme_unit_tests
        client/editor/tools/outilgomme_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilgomme.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outil.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(outilgomme_unit_tests PRIVATE cxx_std_17)
    target_include_directories(outilgomme_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/tools
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(outilgomme_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(outilgomme_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(outilgomme_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;tools"
    )


    add_executable(toolmanager_unit_tests
        client/editor/tools/toolmanager_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/toolmanager.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outil.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilbrosse.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilgomme.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
    )

    target_compile_features(toolmanager_unit_tests PRIVATE cxx_std_17)
    target_include_directories(toolmanager_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/tools
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(toolmanager_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(toolmanager_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(toolmanager_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;tools"
    )



    add_executable(mainwindow_unit_tests
        client/editor/mainwindow_tests.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow.cpp
        ${PROJECT_ROOT}/src/client/editor/mainwindow.h
        ${PROJECT_ROOT}/src/client/editor/mainwindow.ui
        ${PROJECT_ROOT}/src/client/editor/minimap.cpp
        ${PROJECT_ROOT}/src/client/editor/minimap.h
        ${PROJECT_ROOT}/src/client/editor/layers/layermanager.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/layer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/pixelLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/layers/objectLayer.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/toolmanager.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outil.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilbrosse.cpp
        ${PROJECT_ROOT}/src/client/editor/tools/outilgomme.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_loader.h
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_window.cpp
        ${PROJECT_ROOT}/src/client/editor/assets/sprite_window.h
    )

    target_compile_features(mainwindow_unit_tests PRIVATE cxx_std_17)
    target_include_directories(mainwindow_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client
        ${PROJECT_ROOT}/src/client/editor
        ${PROJECT_ROOT}/src/client/editor/layers
        ${PROJECT_ROOT}/src/client/editor/tools
        ${PROJECT_ROOT}/src/client/editor/assets
    )
    target_compile_definitions(mainwindow_unit_tests PRIVATE
        APP_ASSETS_DIR="${TEST_ASSETS_DIR}"
    )
    target_link_libraries(mainwindow_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::WebSockets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(mainwindow_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;editor;ui"
    )

    add_executable(role_dialog_unit_tests
        client/projects/role_dialog_tests.cpp
        ${PROJECT_ROOT}/src/client/projects/role_dialog.cpp
        ${PROJECT_ROOT}/src/client/projects/project_member.cpp
    )

    target_compile_features(role_dialog_unit_tests PRIVATE cxx_std_17)
    target_include_directories(role_dialog_unit_tests PRIVATE
        ${PROJECT_ROOT}/src/client/projects
    )
    target_link_libraries(role_dialog_unit_tests PRIVATE
        GTest::gtest
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Test
    )

    gtest_discover_tests(role_dialog_unit_tests
        WORKING_DIRECTORY "${PROJECT_OUTPUT_DIR}/test"
        DISCOVERY_TIMEOUT 60
        PROPERTIES LABELS "unit;client;projects;ui"
    )
else()
    message(STATUS "Qt Core not found: skipping client_unit_tests")
endif()

