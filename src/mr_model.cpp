#include <algorithm>
#include <cstddef>
#include <new>

#include "mr_model.h"

void MrModel::InvalidateTrack()
{
    m_track = Track();
    m_process_stats = FileProcessStats();
}

void MrModel::AddFileEntry(FileEntry&& entry)
{
    // iterate IDs counter and push new entry to the list
    entry.file_id = m_next_file_id++;
    m_files.entries.push_back(std::move(entry));
}

void MrModel::RemoveFileEntry(int file_id)
{
    // loop over entries, find matching ID end erase it from the list
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].file_id == file_id) {
            m_files.entries.erase(m_files.entries.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}

std::pair<std::time_t, std::time_t> MrModel::GetFilesTimeRange(const std::vector<int>& file_ids) const
{
    // find time range across selected files
    std::time_t range_min = 0;
    std::time_t range_max = 0;
    bool has_range = false;

    for (const auto& entry : m_files.entries) {

        if (std::find(file_ids.begin(), file_ids.end(), entry.file_id) == file_ids.end()) continue;

        const FileParseStats& s = entry.stats;

        // first selected file entry; set min/max
        if (!has_range) {
            range_min = s.time_min;
            range_max = s.time_max;
            has_range = true;
            continue;
        }

        // next selected files; update min/max
        if (s.time_min < range_min) range_min = s.time_min;
        if (s.time_max > range_max) range_max = s.time_max;
    }

    return {range_min, range_max};
}

bool MrModel::StoreWeather(WeatherRecord record)
{
    try {
        m_weather.Insert(record.point, record.weather);
    }
    catch (const std::bad_alloc&) {
        return false;
    }

    return true;
}

bool MrModel::StoreWeatherBatch(const std::vector<WeatherRecord>& records)
{
    for (const auto& record : records) {
        if (!StoreWeather(record)) return false;
    }

    return true;
}

bool MrModel::HasTrackWeather() const
{
    for (const auto& index : m_track.sampled_points) {
        const auto& pt = m_track.segments[index.segment_idx].points[index.point_idx];
        if (m_weather.Find(pt)) return true;
    }

    return false;
}

bool MrModel::HasMissingTrackWeather() const
{
    for (const auto& index : m_track.sampled_points) {
        const auto& pt = m_track.segments[index.segment_idx].points[index.point_idx];
        if (!m_weather.Find(pt)) return true;
    }

    return false;
}

std::vector<Point> MrModel::GetMissingWeatherPoints() const
{
    std::vector<Point> points;
    points.reserve(m_track.sampled_points.size());

    for (const auto& index : m_track.sampled_points) {
        const auto& pt = m_track.segments[index.segment_idx].points[index.point_idx];

        // if already has weather -> skip
        if (m_weather.Find(pt)) continue;

        // else, add to vector for fetch
        points.push_back(pt);
    }

    auto compare = [](const Point& a, const Point& b) {
        if (a.timestamp != b.timestamp) return a.timestamp < b.timestamp;
        if (a.lat != b.lat) return a.lat < b.lat;
        return a.lon < b.lon;
    };

    // sort (time->lat->lon) and remove duplicates
    std::sort(points.begin(), points.end(), compare);
    points.erase(std::unique(points.begin(), points.end()), points.end());

    return points;
}
