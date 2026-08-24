#include "mr_model.h"

void MrModel::InvalidateTrack()
{
    m_track = Track();
    m_process_stats = FileProcessStats();
}

void MrModel::AddFileEntry(FileEntry&& entry)
{
    // iterate IDs counter and push new entry to the list
    entry.id = m_next_file_id++;
    m_files.entries.push_back(std::move(entry));

    InvalidateTrack();
}

void MrModel::RemoveFileEntry(int file_id)
{
    // loop over entries, find matching ID end erase it from the list
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].id == file_id) {
            m_files.entries.erase(m_files.entries.begin() + i);

            InvalidateTrack();
            return;
        }
    }
}

void MrModel::UpdateFileChecked(int file_id, bool state)
{
    // loop over entries, find matching ID and update its checked state
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].id == file_id) {
            if (m_files.entries[i].is_checked == state) return;

            m_files.entries[i].is_checked = state;

            InvalidateTrack();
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

bool MrModel::HasMissingWeatherData() const
{
    // loop over sampled points, return true if any point has no weather data
    for (const auto& index : m_track.sampled_points) {
        const auto& pt = m_track.segments[index.segment_idx].points[index.point_idx];
        if (!pt.weather.has_value()) return true;
    }

    return false;
}

std::vector<FetchPoint> MrModel::GetFetchPoints() const
{
    std::vector<FetchPoint> pts;
    
    pts.reserve(m_track.sampled_points.size());

    for (const auto& index : m_track.sampled_points) {
        const TrackPoint& pt = m_track.segments[index.segment_idx].points[index.point_idx];
        if (pt.weather.has_value()) continue;

        pts.push_back({ index, pt.lat, pt.lon, pt.timestamp });
    }

    return pts;
}

void MrModel::UpdateTrackPointWeather(const PointIndex& index, WeatherData data)
{
    // validate & set segment
    if (index.segment_idx >= m_track.segments.size()) return;
    auto& seg = m_track.segments[index.segment_idx];

    // validate & set point
    if (index.point_idx >= seg.points.size()) return;
    TrackPoint& pt = seg.points[index.point_idx];
    
    pt.weather = std::move(data);
}
