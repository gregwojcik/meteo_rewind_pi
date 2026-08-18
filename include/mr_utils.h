/***************************************************************************
 *
 * Project:  OpenCPN
 * Purpose:  Utility functions
 * Author:   Jon Gough
 *
 ***************************************************************************
 *   Copyright (C) 2010 by David S. Register                               *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 **************************************************************************/

#ifndef MR_UTILS_H
#define MR_UTILS_H

#include <ctime>
#include <string>
#include <vector>
#include <utility>
#include <wx/datetime.h>
#include <nlohmann/json.hpp>

#include "version.h"
#include "mr_types.h"

// returns User-Agent string for HTTP requests (plugin name + version)
const char* GetUserAgent();

// Converts temperature (°C, °F)
double ConvertTempUnit(double value, TempUnit from, TempUnit to);
// Converts speed (km/h, m/s, kt, mph)
double ConvertSpeedUnit(double value, SpeedUnit from, SpeedUnit to);
// Converts distance (m, km, nm, mi)
double ConvertDistUnit(double value, DistUnit from, DistUnit to);
// Converts height (m, ft)
double ConvertHeightUnit(double value, HeightUnit from, HeightUnit to);
// Converts rainfall (mm, in)
double ConvertRainUnit(double value, RainUnit from, RainUnit to);
// Converts snowfall (cm, in)
double ConvertSnowUnit(double value, SnowUnit from, SnowUnit to);
// Converts pressure (hPa, inHg, mmHg)
double ConvertPressUnit(double value, PressUnit from, PressUnit to);

// Converts ISO 8601 UTC date-time into std::time_t
std::time_t IsoToTimestamp(const char* iso_datetime);
// Formats std::time_t timestamp into string with given format
std::string FormatTimestamp(std::time_t timestamp, const char* format);

// Returns distance in meters between two points using the Haversine formula
double HaversineDistance(double lat_1, double lon_1, double lat_2, double lon_2);

// Normalizes direction in degrees to range [0, 360)
double NormalizeDirection(double direction);

// Extracts all double values from json `hourly` array, null elements become NaN
std::vector<double> GetParsedVectorDouble(const nlohmann::json& field, const char* key);
// Extracts all int values from json `hourly` array, null elements become -1
std::vector<int> GetParsedVectorInt(const nlohmann::json& field, const char* key);

// Performs linear interpolation between two values given fraction in range [0, 1)
double InterpolateLinear(double a, double b, double fraction);
// Performs nearest-neighbor interpolation between two values given fraction in range [0, 1)
int InterpolateNearest(int a, int b, double fraction);
// Performs interpolation for two vectors (val + dir), decomposes to u/v, interpolates, recomposes, follows meteorological convention
std::pair<double, double> InterpolateVector(double val_a, double dir_a, double val_b, double dir_b, double fraction);

#endif // MR_UTILS_H
