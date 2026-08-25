#ifndef MR_WEATHER_H
#define MR_WEATHER_H

#include "mr_types.h"

#include <cstddef>
#include <unordered_map>

class Weather {
public:
    const WeatherData* Find(const Point& point) const;
    bool Insert(Point point, WeatherData data);
    std::size_t Size() const { return m_weather.size(); }

private:
    struct PointHash {
        std::size_t operator()(const Point& point) const;
    private:
        static std::size_t Mix(std::size_t hash);
    };

    // Weather data cache; <K-Point, V-WeatherData>, hashed with PointHash
    std::unordered_map<Point, WeatherData, PointHash> m_weather;
};

#endif // MR_WEATHER_H
