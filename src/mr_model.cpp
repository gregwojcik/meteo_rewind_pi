#include "mr_model.h"

void MrModel::AddFileEntry(FileEntry&& entry)
{
    // iterate IDs counter and push new entry to the list
    entry.id = m_next_file_id++;
    m_files.entries.push_back(std::move(entry));
}

void MrModel::RemoveFileEntry(int file_id)
{
    // loop over entries, find matching ID end erase it from the list
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].id == file_id) {
            m_files.entries.erase(m_files.entries.begin() + i);
            return;
        }
    }
}

void MrModel::UpdateFileChecked(int file_id, bool state)
{
    // loop over entries, find matching ID and update its checked state
    for (size_t i = 0; i < m_files.entries.size(); i++) {
        if (m_files.entries[i].id == file_id) {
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

const TrackPoint* MrModel::GetTrackPoint(const TrackPointIndex& index) const
{
    if (index.segment_idx >= m_track.segments.size()) return nullptr;

    const TrackSegment& segment = m_track.segments[index.segment_idx];
    if (index.point_idx >= segment.points.size()) return nullptr;

    return &segment.points[index.point_idx];
}

bool MrModel::HasMissingWeatherData() const
{
    for (const auto& seg : m_track.segments) {
        for (const auto& pt : seg.points) {
            if ((pt.is_relevant) && (!pt.is_weather_complete)) {
                return true;
            }
        }
    }
    return false;
}

std::vector<FetchPoint> MrModel::GetFetchPoints() const
{
    std::vector<FetchPoint> pts;
    
    for (size_t s = 0; s < m_track.segments.size(); s++) {
        for (size_t p = 0; p < m_track.segments[s].points.size(); p++) {

            const TrackPoint& pt = m_track.segments[s].points[p];

            if ((pt.is_relevant) && (!pt.is_weather_complete)) {
                pts.push_back({ { s, p }, pt.lat, pt.lon, pt.timestamp });
            }
        }
    }
    return pts;
}

void MrModel::UpdateTrackPointWeather(const TrackPointIndex& index, std::optional<WeatherData> data, std::optional<bool> is_weather_complete)
{
    // validate & set segment
    if (index.segment_idx >= m_track.segments.size()) return;
    auto& seg = m_track.segments[index.segment_idx];

    // validate & set point
    if (index.point_idx >= seg.points.size()) return;
    TrackPoint& pt = seg.points[index.point_idx];
    
    // update weather data and completeness state if provided
    if (data.has_value()) pt.weather = std::move(data.value());
    if (is_weather_complete.has_value()) pt.is_weather_complete = is_weather_complete.value();
}

void MrModel::UpdateTrackPointMeteogram(const TrackPointIndex& index, std::vector<WeatherData> meteogram, std::optional<bool> is_meteogram_complete)
{
    // validate & set segment
    if (index.segment_idx >= m_track.segments.size()) return;
    auto& seg = m_track.segments[index.segment_idx];

    // validate & set an already fetched relevant point
    if (index.point_idx >= seg.points.size()) return;
    TrackPoint& pt = seg.points[index.point_idx];
    if ((!pt.is_relevant) || (!pt.is_weather_complete)) return;

    // update meteogram data and completeness state if provided
    if (!meteogram.empty()) pt.meteogram = std::move(meteogram);
    if (is_meteogram_complete.has_value()) pt.is_meteogram_complete = is_meteogram_complete.value();
}
