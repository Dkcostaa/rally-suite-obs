# Rally Suite: native plugin for OBS Studio. GPL-2.0-or-later because it links libobs.
# Built with the official obs-plugintemplate build system (cmake/, .github/), name and version from buildspec.json.
cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version})

option(ENABLE_FRONTEND_API "Use obs-frontend-api for UI functionality" ON)
option(ENABLE_QT "Use Qt functionality" ON)
option(RALLY_SUITE_TESTS "Build the native unit checks" OFF)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

find_package(libobs REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

target_link_libraries(
  ${CMAKE_PROJECT_NAME}
  PRIVATE OBS::libobs OBS::obs-frontend-api Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network
)
target_compile_options(
  ${CMAKE_PROJECT_NAME}
  PRIVATE $<$<C_COMPILER_ID:Clang,AppleClang>:-Wno-quoted-include-in-framework-header -Wno-comma>
)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE RALLY_SUITE_VERSION="${PROJECT_VERSION}")
target_sources(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    src/plugin-main.cpp
    src/multistream.cpp
    src/multistream.hpp
    src/rally-dock.cpp
    src/rally-dock.hpp
    src/update-check.cpp
    src/update-check.hpp
    src/version.hpp
)

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})

if(RALLY_SUITE_TESTS)
  add_executable(rally-suite-tests tests/validation.cpp src/multistream.cpp)
  target_link_libraries(rally-suite-tests PRIVATE OBS::libobs OBS::obs-frontend-api)
endif()
