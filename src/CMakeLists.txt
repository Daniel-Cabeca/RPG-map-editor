cmake_minimum_required(VERSION 3.16)
project(authentification VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets WebSockets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets WebSockets)
find_package(Boost CONFIG REQUIRED COMPONENTS filesystem system)

set(CLIENT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/src/client)

set(PROJECT_SOURCES
  ${CLIENT_DIR}/main.cpp

  ${CLIENT_DIR}/authmenu.cpp        ${CLIENT_DIR}/authmenu.h        ${CLIENT_DIR}/authmenu.ui
  ${CLIENT_DIR}/project_window.cpp  ${CLIENT_DIR}/project_window.h  ${CLIENT_DIR}/project_window.ui
  ${CLIENT_DIR}/mainwindow.cpp      ${CLIENT_DIR}/mainwindow.h      ${CLIENT_DIR}/mainwindow.ui

  ${CLIENT_DIR}/couche.cpp          ${CLIENT_DIR}/couche.h
  ${CLIENT_DIR}/layermanager.cpp    ${CLIENT_DIR}/layermanager.h
  ${CLIENT_DIR}/outil.cpp           ${CLIENT_DIR}/outil.h
  ${CLIENT_DIR}/outilbrosse.cpp     ${CLIENT_DIR}/outilbrosse.h
  ${CLIENT_DIR}/outilgomme.cpp      ${CLIENT_DIR}/outilgomme.h
  ${CLIENT_DIR}/toolmanager.cpp     ${CLIENT_DIR}/toolmanager.h

  ${CLIENT_DIR}/minimap.cpp         ${CLIENT_DIR}/minimap.h
  ${CLIENT_DIR}/WsClient.cpp        ${CLIENT_DIR}/WsClient.h

  ${CLIENT_DIR}/gestion_projets_basiques.cpp ${CLIENT_DIR}/gestion_projets_basiques.hpp

  ${CLIENT_DIR}/pixellayer.cpp      ${CLIENT_DIR}/pixellayer.h
)

if(QT_VERSION_MAJOR GREATER_EQUAL 6)
  qt_add_executable(authentification MANUAL_FINALIZATION ${PROJECT_SOURCES})
else()
  add_executable(authentification ${PROJECT_SOURCES})
endif()

target_link_libraries(authentification PRIVATE
  Qt${QT_VERSION_MAJOR}::Widgets
  Qt${QT_VERSION_MAJOR}::WebSockets
  Boost::filesystem
  Boost::system
)

if(QT_VERSION_MAJOR EQUAL 6)
  qt_finalize_executable(authentification)
endif()