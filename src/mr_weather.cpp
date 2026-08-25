#include "mr_weather.h"

#include <cstdint>
#include <functional>
#include <utility>

/* Finds weather data for the given point. */
const WeatherData* Weather::Find(const Point& point) const
{
    const auto it = m_weather.find(point);
    if (it == m_weather.end()) return nullptr;

    return &it->second;
}

/* Inserts new weather record if the point does not exist. */
bool Weather::Insert(Point point, WeatherData data)
{
    m_weather.try_emplace(std::move(point), std::move(data));
    return true;
}

/* Hashes given point (lat, lon, timestamp) by combining their hash values. */
std::size_t Weather::PointHash::operator()(const Point& point) const
{
    const std::size_t bias = 0x9e3779b9u;
    std::size_t hash = 0;

    hash = Mix(hash + bias + std::hash<double>{}(point.lat));
    hash = Mix(hash + bias + std::hash<double>{}(point.lon));
    hash = Mix(hash + bias + std::hash<std::time_t>{}(point.timestamp));

    return hash;
}

/* Hashes given value using Boost hash_combine algorithm.
   https://www.boost.org/doc/libs/latest/libs/container_hash/doc/html/hash.html
*/
std::size_t Weather::PointHash::Mix(std::size_t hash)
{
    // for 32-bit builds
    if constexpr (sizeof(std::size_t) == sizeof(std::uint32_t)) {
        std::uint32_t value = static_cast<std::uint32_t>(hash);

        value ^= value >> 16;
        value *= 0x21f0aaadu;
        value ^= value >> 15;
        value *= 0x735a2d97u;
        value ^= value >> 15;

        return value;
    }

    // for 64-bit builds
    std::uint64_t value = static_cast<std::uint64_t>(hash);

    value ^= value >> 32;
    value *= 0xe9846af9b1a615dULL;
    value ^= value >> 32;
    value *= 0xe9846af9b1a615dULL;
    value ^= value >> 28;

    return static_cast<std::size_t>(value);
}
