#include <algorithm>
#include <cmath>
#include <ctime>

#include "mr_globals.h"
#include "mr_noaa_solar.h"

namespace {

constexpr double SUNRISE_ELEVATION_DEG = -0.833;    // NOAA sunrise/sunset (zenith 90.833)
constexpr double UNIX_EPOCH_JD = 2440587.5;         // Julian day of 1970-01-01 00:00 UTC
constexpr double J2000_JD = 2451545.0;              // Julian day of 2000-01-01 12:00
constexpr double DAYS_PER_JULIAN_CENTURY = 36525.0; // days in a Julian century

/* Returns the geometric solar zenith angle in degrees.

    Port of the NOAA Solar Calculator, based on Jean Meeus, "Astronomical Algorithms":
    - description and accuracy: https://gml.noaa.gov/grad/solcalc/calcdetails.html
    - reference implementation: https://gml.noaa.gov/grad/solcalc/main.js (calcAzEl with zone = 0)
    Each step is marked with its main.js function name.

    Takes:
    - `lat`, `lon` - position in degrees
    - `timestamp` - UTC time

    Returns:
    - zenith in degrees in range [0, 180]
*/
double GetSolarZenith(double lat, double lon, std::time_t timestamp)
{
    // getJD + fraction of day; for a UTC instant this is just the Unix time shifted to the Julian day scale
    const double jd = (static_cast<double>(timestamp) / static_cast<double>(DAY_SEC)) + UNIX_EPOCH_JD;

    // calcTimeJulianCent
    const double t = (jd - J2000_JD) / DAYS_PER_JULIAN_CENTURY;

    // calcGeomMeanLongSun; wrapped to [0, 360]
    double l0 = 280.46646 + (t * (36000.76983 + (t * 0.0003032)));
    while (l0 > 360.0) l0 -= 360.0;
    while (l0 < 0.0) l0 += 360.0;

    // calcGeomMeanAnomalySun
    const double m = 357.52911 + (t * (35999.05029 - (0.0001537 * t)));

    // calcEccentricityEarthOrbit
    const double e = 0.016708634 - (t * (0.000042037 + (0.0000001267 * t)));

    // calcSunEqOfCenter
    const double m_rad = m * DEG_TO_RAD;
    const double c = (std::sin(m_rad) * (1.914602 - (t * (0.004817 + (0.000014 * t)))))
                   + (std::sin(2.0 * m_rad) * (0.019993 - (0.000101 * t)))
                   + (std::sin(3.0 * m_rad) * 0.000289);

    // calcSunTrueLong
    const double true_long = l0 + c;

    // calcSunApparentLong
    const double omega = 125.04 - (1934.136 * t);
    const double omega_rad = omega * DEG_TO_RAD;
    const double app_long = true_long - 0.00569 - (0.00478 * std::sin(omega_rad));

    // calcMeanObliquityOfEcliptic
    const double seconds = 21.448 - (t * (46.8150 + (t * (0.00059 - (t * 0.001813)))));
    const double mean_obliq = 23.0 + ((26.0 + (seconds / 60.0)) / 60.0);

    // calcObliquityCorrection
    const double obliq = mean_obliq + (0.00256 * std::cos(omega_rad));
    const double obliq_rad = obliq * DEG_TO_RAD;

    // calcSunDeclination
    const double decl = RAD_TO_DEG * std::asin(std::sin(obliq_rad) * std::sin(app_long * DEG_TO_RAD));

    // calcEquationOfTime; l0 and m in radians, result in minutes
    const double l0_rad = l0 * DEG_TO_RAD;
    double y = std::tan(obliq_rad / 2.0);
    y *= y;
    const double etime = (y * std::sin(2.0 * l0_rad))
                       - (2.0 * e * std::sin(m_rad))
                       + (4.0 * e * y * std::sin(m_rad) * std::cos(2.0 * l0_rad))
                       - (0.5 * y * y * std::sin(4.0 * l0_rad))
                       - (1.25 * e * e * std::sin(2.0 * m_rad));
    const double eq_time = 4.0 * RAD_TO_DEG * etime;

    // calcAzEl with zone = 0; minutes of the UTC day, true solar time, hour angle
    const double utc_mins = static_cast<double>(timestamp % static_cast<std::time_t>(DAY_SEC)) / static_cast<double>(MINUTE_SEC);
    double true_solar_time = utc_mins + eq_time + (4.0 * lon);
    while (true_solar_time > 1440.0) true_solar_time -= 1440.0;

    double hour_angle = (true_solar_time / 4.0) - 180.0;
    if (hour_angle < -180.0) hour_angle += 360.0;

    // zenith from the spherical triangle; clamped against rounding outside [-1, 1]
    const double lat_rad = lat * DEG_TO_RAD;
    const double decl_rad = decl * DEG_TO_RAD;
    const double cos_zenith = (std::sin(lat_rad) * std::sin(decl_rad))
                            + (std::cos(lat_rad) * std::cos(decl_rad) * std::cos(hour_angle * DEG_TO_RAD));

    return RAD_TO_DEG * std::acos(std::clamp(cos_zenith, -1.0, 1.0));
}

} // namespace

double GetSunElevation(double lat, double lon, std::time_t timestamp)
{
    return 90.0 - GetSolarZenith(lat, lon, timestamp);
}

bool IsDaytime(double sun_elevation)
{
    return sun_elevation >= SUNRISE_ELEVATION_DEG;
}
