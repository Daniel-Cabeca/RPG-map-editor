cmake_minimum_required(VERSION 3.16)

project(main VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Qt packages
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets WebSockets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets WebSockets)


set(PROJECT_SOURCES
        main.cpp
        resources.qrc

    auth/authmenu.cpp
    auth/authmenu.h
    auth/authmenu.ui

    projects/project_window.cpp
    projects/project_window.h
    projects/project_window.ui
    projects/gestion_projets_basiques.cpp
    projects/gestion_projets_basiques.hpp
    projects/permission_management.cpp
    projects/permission_management.hpp
    projects/project_member.cpp
    projects/project_member.hpp

    editor/mainwindow.cpp
    editor/mainwindow.h
    editor/mainwindow.ui
    editor/minimap.cpp
    editor/minimap.h

    editor/layers/layer.cpp
    editor/layers/layer.h
    editor/layers/pixelLayer.cpp
    editor/layers/pixelLayer.h
    editor/layers/objectLayer.cpp
    editor/layers/objectLayer.h
    editor/layers/layermanager.cpp
    editor/layers/layermanager.h

    editor/tools/outil.cpp
    editor/tools/outil.h
    editor/tools/outilbrosse.cpp
    editor/tools/outilbrosse.h
    editor/tools/outilgomme.cpp
    editor/tools/outilgomme.h
    editor/tools/toolmanager.cpp
    editor/tools/toolmanager.h

    editor/assets/sprite_loader.cpp
    editor/assets/sprite_loader.h
)


if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(main
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
        editor/assets/sprite_window.h editor/assets/sprite_window.cpp
        editor/layers/objectLayer.h editor/layers/objectLayer.cpp
        # gestion_projets_basiques.cpp
        # gestion_projets_basiques.hpp
        # toolmanager.cpp toolmanager.h
        # minimap.h minimap.cpp
        # sprite_loader.h sprite_loader.cpp
    )
else()
    add_executable(main ${PROJECT_SOURCES})
endif()

# Includes
#target_include_directories(main PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/data)
#target_include_directories(main PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)

target_include_directories(main PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/auth
    ${CMAKE_CURRENT_SOURCE_DIR}/projects
    ${CMAKE_CURRENT_SOURCE_DIR}/editor
    ${CMAKE_CURRENT_SOURCE_DIR}/editor/layers
    ${CMAKE_CURRENT_SOURCE_DIR}/editor/tools
    ${CMAKE_CURRENT_SOURCE_DIR}/editor/assets
)

get_filename_component(ABSOLUTE_RES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../res" ABSOLUTE)

target_compile_definitions(main PRIVATE
    APP_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../res/assets"
)

# Link libraries
target_link_libraries(main PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::WebSockets
)

if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.main)
endif()

set_target_properties(main PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS main
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(main)
endif()
