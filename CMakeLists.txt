# ---------------------------------------------------------------------------
# Frontend2 Author:   jongough aka. Jon Gough Copyright: License:  wxWidgets
# License
# ---------------------------------------------------------------------------
# - Copyright (C)  by Jon Gough                            *
# - License:     GPLv3+
# - This program is free software; you can redistribute it and/or modify  *
# - it under the terms of the GNU General Public License as published by  *
# - the Free Software Foundation; either version 2 of the License, or     *
# - (at your option) any later version.                                   *
# - *
# - This program is distributed in the hope that it will be useful,       *
# - but WITHOUT ANY WARRANTY; without even the implied warranty of        *
# - MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
# - GNU General Public License for more details.                          *
# - *
# - You should have received a copy of the GNU General Public License     *
# - along with this program; if not, write to the                         *
# - xxxxxxxxxxxxxxxxxxxxxxxxxxxxxx,                                       *
# - xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx                                       *
# -----------------------------------------------------------------------------
# Frontend2 Author: Jon Gough Meteo_rewind(TP) v1.0.352.0 09/12/2025 DD/MM/YYYY
# format buildCI:yes useODAPI:no validateJSON:yes
# ---------------------------------------------------------------------------
# -- When changing this file do NOT change the order of the sections.    -- ##
# -- Make changes only between the section blocks identified             -- ##
# -- The whole configuration process relies on this sequence for success.-- ##
#
# -- Modify section below to include all the details for your plugin.    -- ##

set(CMLOC "CMakeLists: ")

# define minimum cmake version
cmake_minimum_required(VERSION 3.15)
if(COMMAND cmake_policy)
  if (POLICY CMP0043)
	cmake_policy(SET CMP0043 NEW)
  endif (POLICY CMP0043)
  cmake_policy(SET CMP0048 NEW)
  if (POLICY CMP0068)
	cmake_policy(SET CMP0068 NEW)	
  endif (POLICY CMP0068)
  if (POLICY CMP0076)
	cmake_policy(SET CMP0076 NEW)
  endif (POLICY CMP0076)
  if (POLICY CMP0077)
	cmake_policy(SET CMP0077 NEW)
  endif (POLICY CMP0077)
  if (POLICY CMP0079)
	cmake_policy(SET CMP0079 NEW)
  endif (POLICY CMP0079)
  if (POLICY CMP0175)
	cmake_policy(SET CMP0175 NEW)
  endif (POLICY CMP0175)
  if (POLICY CMP0177)
	cmake_policy(SET CMP0177 NEW)
  endif (POLICY CMP0177)
endif (COMMAND cmake_policy)

# set for vscode/vscodium
set(CMAKE_BUILD_WITH_INSTALL_RPATH ON)

# define plugin name, owner and versions
set(VERBOSE_NAME "MeteoRewind")
set(COMMON_NAME "MeteoRewind")
set(TITLE_NAME "meteorewind")
set(PACKAGE_CONTACT "Grzegorz Wojcik")
set(PACKAGE "meteo_rewind_pi")
set(SHORT_DESCRIPTION "Visualize weather history based on your saved GPX tracks.")
set(LONG_DESCRIPTION "MeteoRewind features: visualization of temperature, wind speed and direction, precipitation, storms, wave height, and more. Weather data by Open-Meteo; marine data includes sources from Deutscher Wetterdienst (DWD). Retrieved data is stored on your device for offline access.")

set(VERSION_MAJOR "0")
set(VERSION_MINOR "26")
set(VERSION_PATCH "6")
set(VERSION_TWEAK "4")
set(VERSION_DATE "13/08/2026") # DD/MM/YYYY format
set(OCPN_MIN_VERSION "ov58")

set(OCPN_API_VERSION_MAJOR "1")
set(OCPN_API_VERSION_MINOR "18")

set(WX_VER "32")
set(WX_VER_PATCH "8")

set(ENV{WX_VER} ${WX_VER})

set(GIT_REPOSITORY_SLUG "gregwojcik/meteo_rewind_pi")

set(TP_COMMENT "  * Release using CI")

set(PARENT "opencpn")

# Use to set up a local webserver with git installed. Default is github.com.
# Now set in PluginSetup.cmake set(GIT_REPOSITORY_SERVER "github.com")


# Specifies Cloudsmith upload repository suffix for each catalog
set(PROD "prod") # Standard Repos
set(BETA "beta") # Standard Repos
set(ALPHA "alpha") # Standard Repos

# Set if  Cloudsmith Base Repository name does not match your Git Repository
# name. set(CLOUDSMITH_BASE_REPOSITORY "${GIT_REPOSITORY_NAME}")
# set(CLOUDSMITH_BASE_REPOSITORY "opencpn-plugins")  #Ricks's customization
set(CLOUDSMITH_BASE_REPOSITORY "meteo_rewind") # without the pi

# Set the following to use OpenCPN cloudsmith repositories instead of own
# repositories
set(CLOUDSMITH_USER "opencpn")
# set(CLOUDSMITH_USER "jon-gough")

set(XML_INFO_URL "https://github.com/gregwojcik/meteo_rewind_pi")
set(XML_SUMMARY ${SHORT_DESCRIPTION})
set(XML_DESCRIPTION ${LONG_DESCRIPTION})

# ----- Modify section above to include all the details for your plugin
#
# ----- Modify section below if there are special requirements for the plugin
#

option(PLUGIN_USE_SVG "Use SVG graphics" ON)

set(CMAKE_CXX_STANDARD 17)

# Use local version of GLU library requires libs/glu directory
set(USE_LOCAL_GLU FALSE)
# Prefer libGL.so to libOpenGL.so, see CMP0072
set(OpenGL_GL_PREFERENCE "LEGACY") # not operational

option(USE_GL "Enable OpenGL support" ON)
message(STATUS "${CMLOC}USE_GL: ${USE_GL}")

if ("${CMAKE_BUILD_TYPE}" STREQUAL "")
  set(CMAKE_BUILD_TYPE
	  "Release"
	  CACHE STRING "Choose the type of build" FORCE
  )
endif ("${CMAKE_BUILD_TYPE}" STREQUAL "")
set_property(
  CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "" "Debug" "Release" "RelWithDebInfo"
								  "MinSizeRel"
)
message(STATUS "${CMLOC}Build type: ${CMAKE_BUILD_TYPE}")

# ----- Statements below used to setup standard variables required by the CMAKE
# ----- process -- Do not remove --

project(${PACKAGE})

set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# ========================================================

include("PluginSetup")

# ========================================================
# ----- Above sets up standard variables required by CMAKE - Do not remove

# ----- Modify section below if there are special requirements for the plugin

set(CMAKE_VERBOSE_MAKEFILE "Activate verbose mode for make files" ON)

option(Plugin_CXX11 "Use c++11" OFF)

# ----- Modify section above if there are special requirements for the plugin

# ----- Do not change next section - needed to configure build process
# ===========================================================

include("PluginConfigure")

# ===========================================================
# ----- Do not change section above - needed to configure build process

# ----- Change below to match project requirements for source, headers, etc.

add_definitions(-DUSE_S57)

# ---- Section Below - Add your project SET(SRCS and SET(HDRS  etc..

set(SRCS
	src/tpicons.cpp
	src/meteo_rewind_pi.cpp
	src/mr_utils.cpp
	src/mr_units.cpp
	src/mr_settings.cpp
	src/mr_file_parser.cpp
	src/mr_model.cpp
	src/mr_weather.cpp
	src/mr_control_dialog.cpp
	src/mr_point_tooltip.cpp
	src/mr_api_fetcher.cpp
	src/mr_vis_utils.cpp
	src/mr_img_engine.cpp
	src/mr_vis_engine.cpp
)

set(HDRS
	include/meteo_rewind_pi.h
	include/tpicons.h
	include/mr_utils.h
	include/mr_units.h
	include/mr_settings.h
	include/mr_globals.h
	include/mr_types.h
	include/mr_file_parser.h
	include/mr_model.h
	include/mr_weather.h
	include/mr_control_dialog.h
	include/mr_point_tooltip.h
	include/mr_api_fetcher.h
	include/mr_vis_utils.h
	include/mr_img_engine.h
	include/mr_vis_engine.h
)

add_definitions(-DPLUGIN_USE_SVG)

# ----- Section above - Add your project SET(SRCS and SET(HDRS  etc.

# ----- If using JSON validation in plugin section below is needed

if (APPLE)
  option(OD_JSON_SCHEMA_VALIDATOR "Use JSON Schema validator" OFF)
else (APPLE)
  option(OD_JSON_SCHEMA_VALIDATOR "Use JSON Schema validator" ON)
endif (APPLE)

set(OD_JSON_SCHEMA_VALIDATOR ON)

if (OD_JSON_SCHEMA_VALIDATOR)
  message(
	STATUS
	  "${CMLOC}Using JSON Schema validation - warning this changes the 'flavour' of the executable and it may not be compatible with OpenCPN"
  )
  add_definitions(-DOD_JSON_SCHEMA_VALIDATOR)
  message(STATUS "${CMLOC}Adding JSON Schema validation")

# removed for testing
  add_subdirectory(opencpn-libs/json-schema-validator)
  target_link_libraries(${PACKAGE_NAME} ocpn::json-schema-validator)

else (OD_JSON_SCHEMA_VALIDATOR)
  message(
	STATUS
	  "${CMLOC}Not using JSON Schema validation - warning invalid JSON 'may' cause unexpected crashes"
  )
endif (OD_JSON_SCHEMA_VALIDATOR)

# ----- If using JSON validation in plugin section above is needed

if (QT_ANDROID)

endif (QT_ANDROID)

# =============================================================
# Change as required to collect all the set( headers and SRCS This add_library
# can be used in conditionals below.
# =============================================================

set(SRC ${SRCS} ${HDRS})

# =============================================================
# Modify/configure 'Include' Directories below for the Plugin
# =============================================================

include_directories(BEFORE ${PROJECT_SOURCE_DIR}/include)
# Change target_sources to match your project needs.
# ==============================================================

target_sources(${PACKAGE_NAME} PUBLIC ${SRC})

# TexFontPI
target_sources(${PACKAGE_NAME} PRIVATE opencpn-libs/plugin_dc/dc_utils/src/TexFont.cpp)
target_include_directories(${PACKAGE_NAME} PRIVATE ${PROJECT_SOURCE_DIR}/opencpn-libs/plugin_dc/dc_utils/include)

# ==============================================================

if (NOT OCPN_FLATPAK_CONFIG)
  # Build environment not available when flatpak is being configured so
  # following statements will not work
  message(STATUS "${CMLOC}Adding target link libraries to ${PACKAGE_NAME}")

  if (WIN32)
	add_subdirectory(opencpn-libs/WindowsHeaders)
	target_link_libraries(${PACKAGE_NAME} windows::headers)
  endif (WIN32)

  add_subdirectory(opencpn-libs/api-${OCPN_API_VERSION_MINOR})
  target_link_libraries(${PACKAGE_NAME} ocpn::api)

  add_subdirectory(opencpn-libs/tinyxml)
  target_link_libraries(${PACKAGE_NAME} ocpn::tinyxml)

endif (NOT OCPN_FLATPAK_CONFIG)

# --- Library Dependencies ---
include(FetchContent)

# tinyxml2
FetchContent_Declare(
  tinyxml2
  GIT_REPOSITORY https://github.com/leethomason/tinyxml2.git
  GIT_TAG        11.0.0
  GIT_SHALLOW    TRUE
)
set(tinyxml2_BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(tinyxml2)
target_link_libraries(${PACKAGE_NAME} tinyxml2::tinyxml2)

# nlohmann/json
FetchContent_Declare(
  nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG        v3.12.0
  GIT_SHALLOW    TRUE
)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(nlohmann_json)
target_link_libraries(${PACKAGE_NAME} nlohmann_json::nlohmann_json)

# libcurl
if (WIN32)
  set(CURL_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/../OpenCPN/cache/buildwin/include" CACHE PATH "" FORCE)
  set(CURL_LIBRARY "${CMAKE_SOURCE_DIR}/../OpenCPN/cache/buildwin/libcurl.lib" CACHE FILEPATH "" FORCE)
endif ()
find_package(CURL REQUIRED)
target_link_libraries(${PACKAGE_NAME} CURL::libcurl)

add_definitions(-DTIXML_USE_STL)

#
# ----- If using JSON validation section below is needed
#

if (UNIX
	AND NOT APPLE
	AND NOT QT_ANDRIOD
	AND NOT OCPN_FLATPAK_CONFIG
	AND NOT OCPN_FLATPAK_BUILD
)
  if (OD_JSON_SCHEMA_VALIDATOR)
	# Change OS/ABI to be UNIX - System V to make it run with OCPN
	set(lib_name lib${PACKAGE_NAME}.so)
	message(STATUS "${CMLOC}lib-name: ${lib_name}")
	find_file(elfedit elfedit)
	if (NOT (${elfedit} STREQUAL "elfedit-NOTFOUND"))
	  message(STATUS "${CMLOC}Will ensure OS/ABI is set to 0 to match OCPN")
	  add_custom_command(
		TARGET ${PACKAGE_NAME}
		POST_BUILD
		WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
		COMMENT " Running post build action on ${lib_name}."
		COMMAND
		  sh -c
		  'elfedit --input-osabi=Linux --output-osabi=none ${lib_name} || (echo 0) '
	  )
	else (NOT (${elfedit} STREQUAL "elfedit-NOTFOUND"))
	  message(
		STATUS
		  "${CMLOC}Cannot correct OS/ABI to match OCPN if it is generated incorrectly. Package binutils needed"
	  )
	endif (NOT (${elfedit} STREQUAL "elfedit-NOTFOUND"))
  endif (OD_JSON_SCHEMA_VALIDATOR)
endif (
  UNIX
  AND NOT APPLE
  AND NOT QT_ANDRIOD
  AND NOT OCPN_FLATPAK_CONFIG
  AND NOT OCPN_FLATPAK_BUILD
)

# ------- Change below to match project requirements

# Needed for android builds
if (QT_ANDROID)
  include_directories(BEFORE ${qt_android_include})
endif (QT_ANDROID)

# Needed for all builds Do not change - needed to build app
# ===============================================================

include("PluginInstall")
include("PluginLocalization")
include("PluginPackage")

# ================================================================
# ----- Do not change section above - needed to configure build process

message(STATUS "${CMLOC}include directories: ")
get_property(
  dirs
  DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  PROPERTY INCLUDE_DIRECTORIES
)
foreach (dir ${dirs})
  message(STATUS "${CMLOC}dir='${dir}'")
endforeach ()
