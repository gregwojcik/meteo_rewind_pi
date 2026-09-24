#include "mr_model.h"

#include <algorithm>
#include <new>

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
            m_files.entries.erase(m_files.entries.begin() + i);
            return;
        }
    }
}

void MrModel::UpdateFileChecked(int file_id, bool state)
{
    // loop over entries, find matching ID and update its checked state
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].file_id == file_id) {
            if (m_files.entries[i].is_checked == state) return;

            m_files.entries[i].is_checked = state;
            return;
        }
    }
}

bool MrModel::HasCheckedFiles() const
{
    // loop over entries, return true if any file is checked
    for (const auto& entry : m_files.entries) {
        if (entry.is_checked) return true;
    }
    return false;
}

std::vector<int> MrModel::GetCheckedFilesIds() const
{
    std::vector<int> ids;

    for (const auto& entry : m_files.entries) {
        if (entry.is_checked) ids.push_back(entry.file_id);
    }

    return ids;
}

std::pair<std::time_t, std::time_t> MrModel::GetCheckedFilesTimeRange() const
{
    // find time range across all checked files
    std::time_t range_min = 0;
    std::time_t range_max = 0;
    bool has_range = false;

    for (const auto& entry : m_files.entries) {
        if (!entry.is_checked) continue;

        const FileParseStats& s = entry.stats;

        // first checked file entry; set min/max
        if (!has_range) {
            range_min = s.time_min;
            range_max = s.time_max;
            has_range = true;
            continue;
        }

        // next entries; update min/max
        if (s.time_min < range_min) range_min = s.time_min;
        if (s.time_max > range_max) range_max = s.time_max;
    }

    return {range_min, range_max};
}

bool MrModel::StoreWeather(WeatherRecord record)
{
    try {
        return m_weather.Insert(std::move(record.point), std::move(record.weather));
    }
    catch (const std::bad_alloc&) {
        return false;
    }
}

bool MrModel::StoreWeatherBatch(std::vector<WeatherRecord> records)
{
    for (auto& record : records) {
        if (!StoreWeather(std::move(record))) return false;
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
