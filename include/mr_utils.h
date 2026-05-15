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

#include <string>
#include <wx/datetime.h>
#include <nlohmann/json.hpp>

#include "version.h"

const wxChar *ParseGPXDateTime(wxDateTime &dt, const wxChar *datetime);

wxString GetUUID(void);

int GetRandomNumber(int range_min, int range_max);

void checkGlError(const char* op, const char* filename, int linenumber);

// returns User-Agent string for HTTP requests (plugin name + version)
const char* GetUserAgent();

// extracts double value from json `hourly` field, fallback to NaN
double GetWeatherDouble(const nlohmann::json& field, const char* key);

// extracts int value from json `hourly` field, fallback to -1
int GetWeatherInt(const nlohmann::json& field, const char* key);

#endif // MR_UTILS_H