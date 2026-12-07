#ifndef MR_NOAA_SOLAR_H
#define MR_NOAA_SOLAR_H

#include <ctime>

// Returns if the sun is above the horizon at given position and UTC time (NOAA solar calculator, zenith <= 90.833 deg)
bool IsDaytime(double lat, double lon, std::time_t timestamp);

#endif // MR_NOAA_SOLAR_H
