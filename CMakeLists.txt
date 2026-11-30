# Rally Suite — native plugin for OBS Studio 30+ (64-bit). GPL-2.0-or-later because it links libobs.
cmake_minimum_required(VERSION 3.16)
project(rally-suite VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(libobs 30 REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Widgets Gui)

add_library(rally-suite MODULE
  src/plugin-main.cpp
  src/multistream.cpp
  src/rally-dock.cpp)

target_compile_definitions(rally-suite PRIVATE RALLY_SUITE_VERSION="${PROJECT_VERSION}")
target_link_libraries(rally-suite PRIVATE OBS::libobs OBS::obs-frontend-api Qt6::Core Qt6::Gui Qt6::Widgets)
set_target_properties(rally-suite PROPERTIES PREFIX "")

if(MSVC)
  target_compile_options(rally-suite PRIVATE /W4)
else()
  target_compile_options(rally-suite PRIVATE -Wall -Wextra)
endif()

# Linux install layout used by OBS: ~/.config/obs-studio/plugins/rally-suite/{bin/64bit,data}
install(TARGETS rally-suite LIBRARY DESTINATION rally-suite/bin/64bit)
install(DIRECTORY data/ DESTINATION rally-suite/data)

option(RALLY_SUITE_TESTS "Build the native unit checks" OFF)
if(RALLY_SUITE_TESTS)
  add_executable(rally-suite-tests tests/validation.cpp src/multistream.cpp)
  target_link_libraries(rally-suite-tests PRIVATE OBS::libobs OBS::obs-frontend-api)
endif()
