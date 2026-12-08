# --------------------------------------------------------------------------------- #
# Project:  MeteoRewind - OpenCPN plugin                                            #
# Author:   Grzegorz Wójcik                                                         #
#                                                                                   #
# Based on the Frontend2 plugin template by Jon Gough (jongough/testplugin_pi),     #
# template version v1.0.352.0 (09/12/2025).                                         #
# --------------------------------------------------------------------------------- #
# Copyright (C) Jon Gough (Frontend2 template)                                      #
# Copyright (C) Grzegorz Wójcik (MeteoRewind) 2026                                  #
#                                                                                   #
# This program is free software; you can redistribute it and/or modify              #
# it under the terms of the GNU General Public License as published by              #
# the Free Software Foundation; either version 3 of the License, or                 #
# (at your option) any later version.                                               #
#                                                                                   #
# This program is distributed in the hope that it will be useful,                   #
# but WITHOUT ANY WARRANTY; without even the implied warranty of                    #
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the                      #
# GNU General Public License for more details.                                      #
#                                                                                   #
# You should have received a copy of the GNU General Public License                 #
# along with this program. If not, see <https://www.gnu.org/licenses/>.             #
# --------------------------------------------------------------------------------- #
# The order of sections below matters: the cmake/Plugin*.cmake includes read        #
# variables set earlier in this file and create the target used later.              #
# Do not move sections; make changes only inside them.                              #
# --------------------------------------------------------------------------------- #

set(CMLOC "CMakeLists: ")

# ================================================================================= #
# CMake version and policies                                                        #
# ================================================================================= #

cmake_minimum_required(VERSION 3.18)

# policies newer than the minimum version; set explicitly to avoid warnings
if (POLICY CMP0135)
	cmake_policy(SET CMP0135 NEW)
endif (POLICY CMP0135)
if (POLICY CMP0175)
	cmake_policy(SET CMP0175 NEW)
endif (POLICY CMP0175)
if (POLICY CMP0177)
	cmake_policy(SET CMP0177 NEW)
endif (POLICY CMP0177)

# set for Linux/macOS
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)

# ================================================================================= #
# Plugin metadata (name, owner, versions)                                           #
# ================================================================================= #

# names and descriptions
set(VERBOSE_NAME "MeteoRewind")
set(COMMON_NAME "MeteoRewind")
set(PACKAGE_CONTACT "Grzegorz Wojcik")
set(PACKAGE "meteo_rewind_pi")
set(SHORT_DESCRIPTION "Visualize and analyze historical weather along your saved GPX tracks.")
set(LONG_DESCRIPTION "MeteoRewind PlugIn for OpenCPN\\n\
Shows historical weather along your saved GPX tracks, so you can review the conditions \
of past voyages. Weather data (e.g. temperature, wind, precipitation) and marine data \
(e.g. waves, sea level height, currents) is retrieved from Open-Meteo.\\n\\n\
Features:\\n\
- handling of multiple GPX files (import and merge export)\\n\
- visualization of weather data as color-coded track, arrows and symbols\\n\
- analysis of voyage and weather data with charts and statistics\\n\
- export of the track with weather data to a GPX file for offline access\\n\
- customizable user settings (units, timezones, and more)\\n\\n\
The plugin is still in development and more features will be added. \
Feedback is welcome via GitHub issues: \
https://github.com/gregwojcik/meteo_rewind_pi/issues\\n\
Weather data by Open-Meteo.com (CC BY 4.0)")

# plugin version
set(VERSION_MAJOR "0")
set(VERSION_MINOR "26")
set(VERSION_PATCH "8")
set(VERSION_TWEAK "6")
set(VERSION_DATE "03/12/2026") # DD/MM/YYYY format

# minimal OpenCPN version
set(OCPN_MIN_VERSION "ov58")

# OpenCPN plugin API version
set(OCPN_API_VERSION_MAJOR "1")
set(OCPN_API_VERSION_MINOR "18")

# wxWidgets version
set(WX_VER "32")
set(ENV{WX_VER} ${WX_VER})

# fallback for the source URL when the git remote cannot be read
set(GIT_REPOSITORY_SLUG "gregwojcik/meteo_rewind_pi")

# Cloudsmith upload
set(PROD "prod")
set(BETA "beta")
set(ALPHA "alpha")
set(CLOUDSMITH_BASE_REPOSITORY "meteo_rewind")
set(CLOUDSMITH_USER "opencpn")

# catalog entry (plugin.xml)
set(XML_INFO_URL "https://github.com/gregwojcik/meteo_rewind_pi")
set(XML_SUMMARY ${SHORT_DESCRIPTION})
string(REPLACE "\\n" "\n" XML_DESCRIPTION "${LONG_DESCRIPTION}") # XML needs real line breaks instead of the C++ \n escapes

# ================================================================================= #
# Build options                                                                     #
# ================================================================================= #

set(CMAKE_CXX_STANDARD 17)

# prefer libGL.so to GLVND libOpenGL.so on Linux
set(OpenGL_GL_PREFERENCE "LEGACY")

# OpenGL is required (GL render path, textures)
set(USE_GL ON)
message(STATUS "${CMLOC}USE_GL: ${USE_GL}")

if ("${CMAKE_BUILD_TYPE}" STREQUAL "")
	set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build" FORCE)
endif ("${CMAKE_BUILD_TYPE}" STREQUAL "")
set_property(
	CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "" "Debug" "Release" "RelWithDebInfo" "MinSizeRel"
)
message(STATUS "${CMLOC}Build type: ${CMAKE_BUILD_TYPE}")

# ================================================================================= #
# Template setup & configuration - do not change                                    #
# ================================================================================= #

project(${PACKAGE})

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

include("PluginSetup")
include("PluginConfigure")

# ================================================================================= #
# Plugin sources                                                                    #
# ================================================================================= #

set(SRCS
	src/meteo_rewind_pi.cpp
	src/mr_utils.cpp
	src/mr_units.cpp
	src/mr_noaa_solar.cpp
	src/mr_settings.cpp
	src/mr_file_parser.cpp
	src/mr_model.cpp
	src/mr_weather.cpp
	src/mr_control_dialog.cpp
	src/mr_point_tooltip.cpp
	src/mr_api_fetcher.cpp
	src/mr_img_engine.cpp
	src/mr_vis_data.cpp
	src/mr_vis_engine.cpp
	src/mr_vis_render_dc.cpp
	src/mr_vis_render_gl.cpp
	src/mr_vis_utils.cpp
)

set(HDRS
	include/meteo_rewind_pi.h
	include/mr_utils.h
	include/mr_units.h
	include/mr_noaa_solar.h
	include/mr_settings.h
	include/mr_globals.h
	include/mr_types.h
	include/mr_file_parser.h
	include/mr_model.h
	include/mr_control_dialog.h
	include/mr_point_tooltip.h
	include/mr_api_fetcher.h
	include/mr_img_engine.h
	include/mr_vis_data.h
	include/mr_vis_engine.h
	include/mr_vis_utils.h
)

# Android support disabled for now; kept for future use
# if (QT_ANDROID)
#
# endif (QT_ANDROID)

set(SRC ${SRCS} ${HDRS})

include_directories(BEFORE ${PROJECT_SOURCE_DIR}/include)

target_sources(${PACKAGE_NAME} PUBLIC ${SRC})

# TexFont from opencpn-libs/plugin_dc; text rendering in OpenGL
target_sources(${PACKAGE_NAME} PRIVATE opencpn-libs/plugin_dc/dc_utils/src/TexFont.cpp)
target_include_directories(${PACKAGE_NAME} PRIVATE ${PROJECT_SOURCE_DIR}/opencpn-libs/plugin_dc/dc_utils/include)

# clang-format: formats sources before every build; skipped when the tool is missing
find_program(CLANG_FORMAT_EXE clang-format HINTS "${CMAKE_GENERATOR_INSTANCE}/VC/Tools/Llvm/x64/bin")
if (CLANG_FORMAT_EXE)
	add_custom_target(format
		COMMAND ${CLANG_FORMAT_EXE} -i ${SRC}
		WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
		COMMENT "Formatting sources with clang-format"
		VERBATIM)
	add_dependencies(${PACKAGE_NAME} format)
endif ()

# ================================================================================= #
# OpenCPN libraries (opencpn-libs submodule)                                        #
# ================================================================================= #

if (NOT OCPN_FLATPAK_CONFIG)
	message(STATUS "${CMLOC}Adding target link libraries to ${PACKAGE_NAME}")

	if (WIN32)
		add_subdirectory(opencpn-libs/WindowsHeaders)
		target_link_libraries(${PACKAGE_NAME} windows::headers)
	endif (WIN32)

	add_subdirectory(opencpn-libs/api-${OCPN_API_VERSION_MINOR})
	target_link_libraries(${PACKAGE_NAME} ocpn::api)

endif (NOT OCPN_FLATPAK_CONFIG)

# ================================================================================= #
# Third-party libraries                                                             #
# ================================================================================= #

include(FetchContent)

# tinyxml2: GPX parsing and export (SOURCE_SUBDIR: skip its CMake and install rules)
FetchContent_Declare(
	tinyxml2
	URL           https://github.com/leethomason/tinyxml2/archive/refs/tags/11.0.0.tar.gz
	URL_HASH      SHA256=5556deb5081fb246ee92afae73efd943c889cef0cafea92b0b82422d6a18f289
	SOURCE_SUBDIR do-not-add
)
FetchContent_MakeAvailable(tinyxml2)

add_library(tinyxml2 STATIC ${tinyxml2_SOURCE_DIR}/tinyxml2.cpp)
add_library(tinyxml2::tinyxml2 ALIAS tinyxml2)

target_include_directories(tinyxml2 PUBLIC ${tinyxml2_SOURCE_DIR})
set_target_properties(tinyxml2 PROPERTIES
	POSITION_INDEPENDENT_CODE ON
	ARCHIVE_OUTPUT_DIRECTORY ${tinyxml2_BINARY_DIR}
	COMPILE_PDB_OUTPUT_DIRECTORY ${tinyxml2_BINARY_DIR}
)
target_link_libraries(${PACKAGE_NAME} tinyxml2::tinyxml2)

# nlohmann/json: API response parsing
FetchContent_Declare(
	nlohmann_json
	URL      https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
	URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
)
FetchContent_MakeAvailable(nlohmann_json)

target_link_libraries(${PACKAGE_NAME} nlohmann_json::nlohmann_json)

# libcurl: API requests
if (WIN32)
	set(CURL_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/../OpenCPN/cache/buildwin/include" CACHE PATH "libcurl include directory")
	set(CURL_LIBRARY "${CMAKE_SOURCE_DIR}/../OpenCPN/cache/buildwin/libcurl.lib" CACHE FILEPATH "libcurl import library")
endif ()

find_package(CURL REQUIRED)
target_link_libraries(${PACKAGE_NAME} CURL::libcurl)

# Android support disabled for now; kept for future use
# if (QT_ANDROID)
#   include_directories(BEFORE ${qt_android_include})
# endif (QT_ANDROID)

# ================================================================================= #
# Template install, translations and packaging - do not change                      #
# ================================================================================= #

include("PluginInstall")
include("PluginLocalization")
include("PluginPackage")
