cmake_minimum_required(VERSION 3.16)

project(authentification VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Qt packages
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets WebSockets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets WebSockets)
find_package(Boost CONFIG REQUIRED COMPONENTS filesystem system)    

set(PROJECT_SOURCES
        src/main.cpp
        src/authmenu.cpp
        src/authmenu.h
        src/authmenu.ui
        src/project_window.cpp
        src/project_window.h
        src/project_window.ui
        src/main.cpp
        src/mainwindow.cpp src/mainwindow.h src/mainwindow.ui
        src/couche.cpp src/couche.h
        src/layermanager.cpp src/layermanager.h
        src/outil.cpp src/outil.h
        src/outilbrosse.cpp src/outilbrosse.h
        src/outilgomme.cpp src/outilgomme.h
        src/minimap.h src/minimap.cpp
        src/WsClient.h src/WsClient.cpp

)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(authentification
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
        src/gestion_projets_basiques.cpp
        src/gestion_projets_basiques.hpp
        src/toolmanager.cpp src/toolmanager.h
        src/WsClient.cpp src/WsClient.h
        src/minimap.h src/minimap.cpp

    )
else()
    add_executable(authentification ${PROJECT_SOURCES})
endif()

# Includes
#target_include_directories(authentification PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/data)
#target_include_directories(authentification PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/lib)

# Link libraries
target_link_libraries(authentification PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::WebSockets
    Boost::filesystem
    Boost::system
)

if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.authentification)
endif()
set_target_properties(authentification PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS authentification
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(authentification)
endif()
