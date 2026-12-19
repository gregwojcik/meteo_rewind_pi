#ifndef MR_NOAA_SOLAR_H
#define MR_NOAA_SOLAR_H

#include <ctime>

// Returns sun elevation in degrees; Requires position and UTC time (NOAA solar calculator)
double GetSunElevation(double lat, double lon, std::time_t timestamp);

// Returns if the sun is abouve sunrise/sunset threshold (-0.833°)
bool IsDaytime(double sun_elevation);

#endif // MR_NOAA_SOLAR_H
