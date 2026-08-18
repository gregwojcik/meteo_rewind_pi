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

#include "wx/wxprec.h"

#ifndef  WX_PRECOMP
#include "wx/wx.h"
#endif

#include "meteo_rewind_pi.h"
#include "mr_utils.h"
#include "mr_globals.h"

// This function parses a string containing a GPX time representation
// and returns a wxDateTime containing the UTC corresponding to the
// input. The function return value is a pointer past the last valid
// character parsed (if successful) or NULL (if the string is invalid).
//
// Valid GPX time strings are in ISO 8601 format as follows:
//
//   [-]<YYYY>-<MM>-<DD>T<hh>:<mm>:<ss>Z|(+|-<hh>:<mm>)
//
// For example, 2010-10-30T14:34:56Z and 2010-10-30T14:34:56-04:00
// are the same time. The first is UTC and the second is EDT.

const wxChar *ParseGPXDateTime( wxDateTime &dt, const wxChar *datetime )
{
    long sign, hrs_west, mins_west;
    const wxChar *end;

    // Skip any leading whitespace
    while( isspace( *datetime ) )
        datetime++;

    // Skip (and ignore) leading hyphen
    if( *datetime == wxT('-') ) datetime++;

    // Parse and validate ISO 8601 date/time string
    if( ( end = dt.ParseFormat( datetime, wxT("%Y-%m-%dT%T") ) ) != NULL ) {

        // Invalid date/time
        if( *end == 0 ) return NULL;

        // ParseFormat outputs in UTC if the controlling
        // wxDateTime class instance has not been initialized.

        // Date/time followed by UTC time zone flag, so we are done
        else
            if( *end == wxT('Z') ) {
                end++;
                return end;
            }

            // Date/time followed by given number of hrs/mins west of UTC
            else
                if( *end == wxT('+') || *end == wxT('-') ) {

                    // Save direction from UTC
                    if( *end == wxT('+') ) sign = 1;
                    else
                        sign = -1;
                    end++;

                    // Parse hrs west of UTC
                    if( isdigit( *end ) && isdigit( *( end + 1 ) ) && *( end + 2 ) == wxT(':') ) {

                        // Extract and validate hrs west of UTC
                        wxString( end ).ToLong( &hrs_west );
                        if( hrs_west > 12 ) return NULL;
                        end += 3;

                        // Parse mins west of UTC
                        if( isdigit( *end ) && isdigit( *( end + 1 ) ) ) {

                            // Extract and validate mins west of UTC
                            wxChar mins[3];
                            mins[0] = *end;
                            mins[1] = *( end + 1 );
                            mins[2] = 0;
                            wxString( mins ).ToLong( &mins_west );
                            if( mins_west > 59 ) return NULL;

                            // Apply correction
                            dt -= sign * wxTimeSpan( hrs_west, mins_west, 0, 0 );
                            return end + 2;
                        } else
                            // Missing mins digits
                            return NULL;
                    } else
                        // Missing hrs digits or colon
                        return NULL;
                } else
                    // Unknown field after date/time (not UTC, not hrs/mins
                    //  west of UTC)
                    return NULL;
    } else
        // Invalid ISO 8601 date/time
        return NULL;
}

// RFC4122 version 4 compliant random UUID generator.
wxString GetUUID(void)
{
    wxString str;
    struct {
        int time_low;
        int time_mid;
        int time_hi_and_version;
        int clock_seq_hi_and_rsv;
        int clock_seq_low;
        int node_hi;
        int node_low;
    } uuid;

    uuid.time_low = GetRandomNumber(0, 2147483647);
    uuid.time_mid = GetRandomNumber(0, 65535);
    uuid.time_hi_and_version = GetRandomNumber(0, 65535);
    uuid.clock_seq_hi_and_rsv = GetRandomNumber(0, 255);
    uuid.clock_seq_low = GetRandomNumber(0, 255);
    uuid.node_hi = GetRandomNumber(0, 65535);
    uuid.node_low = GetRandomNumber(0, 2147483647);

    /* Set the two most significant bits (bits 6 and 7) of the
     * clock_seq_hi_and_rsv to zero and one, respectively. */
    uuid.clock_seq_hi_and_rsv = (uuid.clock_seq_hi_and_rsv & 0x3F) | 0x80;

    /* Set the four most significant bits (bits 12 through 15) of the
     * time_hi_and_version field to 4 */
    uuid.time_hi_and_version = (uuid.time_hi_and_version & 0x0fff) | 0x4000;

    str.Printf(_T("%08x-%04x-%04x-%02x%02x-%04x%08x"),
               uuid.time_low,
               uuid.time_mid,
               uuid.time_hi_and_version,
               uuid.clock_seq_hi_and_rsv,
               uuid.clock_seq_low,
               uuid.node_hi,
               uuid.node_low);

    return str;
}

int GetRandomNumber(int range_min, int range_max)
{
    long u = (long)wxRound(((double)rand() / ((double)(RAND_MAX) + 1) * (range_max - range_min)) + range_min);
    return (int)u;
}

void checkGlError(const char* op, const char* filename, int linenumber)
{
#ifdef ANDROID
    bool berror = false;
    wxString l_ErrorTxt = "";
    
    for (GLint error = glGetError(); error; error = glGetError()) {
        berror = true;
        switch(error) {
            case GL_INVALID_ENUM:
                l_ErrorTxt += _("GL_INVALID_ENUM ");
                break;
            case GL_INVALID_VALUE:
                l_ErrorTxt += _("GL_INVALID_VALUE ");
                break;
            case GL_INVALID_OPERATION:
                l_ErrorTxt += _("GL_INVALID_OPERATION ");
                break;
            case GL_INVALID_FRAMEBUFFER_OPERATION:
                l_ErrorTxt += _("GL_INVALID_FRAMEBUFFER_OPERATION ");
                break;
            case GL_OUT_OF_MEMORY:
                l_ErrorTxt += _("GL_OUT_OF_MEMORY ");
                break;
        }
    }
#ifdef _DEBUG
    if(berror == true)
        wxLogMessage( _("%s:%i %s(), %s\n"), filename, linenumber, op, l_ErrorTxt);
#endif
#endif
}

const char* GetUserAgent()
{
    static const std::string user_agent = std::string(PLUGIN_PACKAGE_NAME) + "/" +
                                          std::to_string(PLUGIN_VERSION_MAJOR) + "." +
                                          std::to_string(PLUGIN_VERSION_MINOR);
    return user_agent.c_str();
}

double ConvertTempUnit(double value, TempUnit from, TempUnit to)
{
    if (from == to) return value;

    double value_celsius = value;

    switch (from) {
        case TempUnit::CELSIUS:
            break;

        case TempUnit::FAHRENHEIT:
            value_celsius = (value - 32.0) * 5.0 / 9.0;
            break;
    }

    switch (to) {
        case TempUnit::CELSIUS:
            return value_celsius;

        case TempUnit::FAHRENHEIT:
            return value_celsius * 9.0 / 5.0 + 32.0;
    }

    return value;
}

double ConvertSpeedUnit(double value, SpeedUnit from, SpeedUnit to)
{
    if (from == to) return value;

    double value_ms = value;

    switch (from) {
        case SpeedUnit::KMPH:
            value_ms = value / 3.6;
            break;

        case SpeedUnit::MPS:
            break;

        case SpeedUnit::KT:
            value_ms = value * MPS_PER_KT;
            break;

        case SpeedUnit::MPH:
            value_ms = value * MPS_PER_MPH;
            break;
    }

    switch (to) {
        case SpeedUnit::KMPH:
            return value_ms * 3.6;

        case SpeedUnit::MPS:
            return value_ms;

        case SpeedUnit::KT:
            return value_ms / MPS_PER_KT;

        case SpeedUnit::MPH:
            return value_ms / MPS_PER_MPH;
    }

    return value;
}

double ConvertDistUnit(double value, DistUnit from, DistUnit to)
{
    if (from == to) return value;

    double value_m = value;

    switch (from) {
        case DistUnit::M:
            break;

        case DistUnit::KM:
            value_m = value * 1000.0;
            break;

        case DistUnit::NM:
            value_m = value * M_PER_NM;
            break;

        case DistUnit::MI:
            value_m = value * M_PER_MI;
            break;
    }

    switch (to) {
        case DistUnit::M:
            return value_m;

        case DistUnit::KM:
            return value_m / 1000.0;

        case DistUnit::NM:
            return value_m / M_PER_NM;

        case DistUnit::MI:
            return value_m / M_PER_MI;
    }

    return value;
}

double ConvertHeightUnit(double value, HeightUnit from, HeightUnit to)
{
    if (from == to) return value;

    double value_m = value;

    switch (from) {
        case HeightUnit::M:
            break;

        case HeightUnit::FT:
            value_m = value * M_PER_FT;
            break;
    }

    switch (to) {
        case HeightUnit::M:
            return value_m;

        case HeightUnit::FT:
            return value_m / M_PER_FT;
    }

    return value;
}

double ConvertRainUnit(double value, RainUnit from, RainUnit to)
{
    if (from == to) return value;

    double value_mm = value;

    switch (from) {
        case RainUnit::MM:
            break;

        case RainUnit::INCH:
            value_mm = value * MM_PER_IN;
            break;
    }

    switch (to) {
        case RainUnit::MM:
            return value_mm;

        case RainUnit::INCH:
            return value_mm / MM_PER_IN;
    }

    return value;
}

double ConvertSnowUnit(double value, SnowUnit from, SnowUnit to)
{
    if (from == to) return value;

    double value_cm = value;

    switch (from) {
        case SnowUnit::CM:
            break;

        case SnowUnit::INCH:
            value_cm = value * CM_PER_IN;
            break;
    }

    switch (to) {
        case SnowUnit::CM:
            return value_cm;

        case SnowUnit::INCH:
            return value_cm / CM_PER_IN;
    }

    return value;
}

double ConvertPressUnit(double value, PressUnit from, PressUnit to)
{
    if (from == to) return value;

    double value_hpa = value;

    switch (from) {
        case PressUnit::HPA:
            break;

        case PressUnit::INHG:
            value_hpa = value * HPA_PER_INHG;
            break;

        case PressUnit::MMHG:
            value_hpa = value * HPA_PER_MMHG;
            break;
    }

    switch (to) {
        case PressUnit::HPA:
            return value_hpa;

        case PressUnit::INHG:
            return value_hpa / HPA_PER_INHG;

        case PressUnit::MMHG:
            return value_hpa / HPA_PER_MMHG;
    }

    return value;
}

std::time_t IsoToTimestamp(const char* iso_datetime)
{
    if (!iso_datetime) return 0;

    struct tm t = {};
    int matched = sscanf(iso_datetime, "%d-%d-%dT%d:%d:%d",
                         &t.tm_year, &t.tm_mon, &t.tm_mday,
                         &t.tm_hour, &t.tm_min, &t.tm_sec);

    // TODO: add support for other formats

    if (matched != 6) return 0;

    // adjust read values for struct tm (year from 1900, month from 0)
    t.tm_year -= 1900;
    t.tm_mon  -= 1;

    // convert to UTC epoch for each platform
#ifdef _WIN32
    return _mkgmtime(&t);
#else
    return timegm(&t);
#endif
}

std::string FormatTimestamp(std::time_t timestamp, const char* format)
{
    std::tm utc_tm = {};

#ifdef _WIN32
    gmtime_s(&utc_tm, &timestamp);
#else
    gmtime_r(&timestamp, &utc_tm);
#endif

    char buf[64];
    std::strftime(buf, sizeof(buf), format, &utc_tm);

    return std::string(buf);
}

double HaversineDistance(double lat_1, double lon_1, double lat_2, double lon_2)
{
    double d_lat = (lat_2 - lat_1) * DEG_TO_RAD;
    double d_lon = (lon_2 - lon_1) * DEG_TO_RAD;

    double a = std::sin(d_lat / 2.0) * std::sin(d_lat / 2.0)
             + std::cos(lat_1 * DEG_TO_RAD) * std::cos(lat_2 * DEG_TO_RAD)
             * std::sin(d_lon / 2.0) * std::sin(d_lon / 2.0);

    double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));

    return EARTH_RADIUS_M * c;
}

double NormalizeDirection(double direction)
{
    double normalized = std::fmod(direction, 360.0);
    if (normalized < 0.0) normalized += 360.0;

    return normalized;
}

std::vector<double> GetParsedVectorDouble(const nlohmann::json& field, const char* key)
{
    const nlohmann::json& data = field.at(key);

    std::vector<double> values;
    values.reserve(data.size());

    for (const auto& element : data) {
        // fallback to NaN when data is not available
        if (element.is_null())
            values.push_back(std::numeric_limits<double>::quiet_NaN());
        else
            values.push_back(element.get<double>());
    }

    return values;
}

std::vector<int> GetParsedVectorInt(const nlohmann::json& field, const char* key)
{
    const nlohmann::json& data = field.at(key);

    std::vector<int> values;
    values.reserve(data.size());

    for (const auto& element : data) {
        // fallback to -1 when data is not available
        if (element.is_null())
            values.push_back(-1);
        else
            values.push_back(element.get<int>());
    }

    return values;
}

double InterpolateLinear(double a, double b, double fraction)
{
    // fallbacks when data is NaN
    if (std::isnan(a) && std::isnan(b)) return std::numeric_limits<double>::quiet_NaN();
    if (std::isnan(a)) return b;
    if (std::isnan(b)) return a;

    return a + fraction * (b - a);
}

int InterpolateNearest(int a, int b, double fraction)
{
    // fallbacks when data is -1
    if (a == -1 && b == -1) return -1;
    if (a == -1) return b;
    if (b == -1) return a;
    
    return (fraction < 0.5) ? a : b;
}

std::pair<double, double> InterpolateVector(double val_a, double dir_a, double val_b, double dir_b, double fraction)
{
    // check for valid data
    bool is_a_valid = !std::isnan(val_a) && !std::isnan(dir_a);
    bool is_b_valid = !std::isnan(val_b) && !std::isnan(dir_b);

    // fallback when both values are NaN
    if (!is_a_valid && !is_b_valid) {
        return {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN()};
    }

    // fallback when only one point is valid
    if (!is_a_valid) {
        return {val_b, dir_b};
    }
    if (!is_b_valid) {
        return {val_a, dir_a};
    }

    // decompose vectors into U (east-west) and V (north-south) components
    double u_a = val_a * std::sin(dir_a * DEG_TO_RAD);
    double v_a = val_a * std::cos(dir_a * DEG_TO_RAD);
    double u_b = val_b * std::sin(dir_b * DEG_TO_RAD);
    double v_b = val_b * std::cos(dir_b * DEG_TO_RAD);

    // interpolate each component linearly
    double u = u_a + fraction * (u_b - u_a);
    double v = v_a + fraction * (v_b - v_a);

    // calculate speed as vector length
    double out_val = std::sqrt(u * u + v * v);
    double out_dir = 0.0;

    if (out_val < 0.05) {
        // near 0 values mean vectors cancelled each other, fallback to NN for direction and 0 for value
        out_dir = (fraction < 0.5) ? dir_a : dir_b;
        out_val = 0.0;
    }
    else {
        // calculate direction from interpolated components
        out_dir = NormalizeDirection(std::atan2(u, v) * RAD_TO_DEG);
    }

    return {out_val, out_dir};
}
