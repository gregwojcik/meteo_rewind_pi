# MeteoRewind

OpenCPN plugin for retrospective analysis of atmospheric and sea conditions along a historical GPX track.

## Description

MeteoRewind allows to import a completed track from a `.gpx` file and fetches historical weather data for each point in time and space. The result is an overlay on the OpenCPN chart visualizing parameters like: wind speed and direction, temperature, precipitation, wave height, direction and period and ocean currents, as they actually occurred during the voyage.

**Data sources:** Open-Meteo Historical Weather API (`/v1/archive`), Open-Meteo Marine API (`/v1/marine`).

## Requirements

- OpenCPN 5.12.x
- wxWidgets 3.2.x
- CMake >= 3.15
- MSVC v143-v145, 32-bit (x86)