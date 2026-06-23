#include "mr_model.h"
#include "mr_globals.h"
#include "mr_utils.h"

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

void MrModel::UpdateRelevantPoints()
{
    int relevant_count = 0;
    const TrackPoint* anchor = nullptr;

    for (auto& seg : m_track.segments) {
        for (auto& pt : seg.points) {

            // first point in the entire track becomes the anchor
            if (!anchor) {
                pt.is_relevant = true;
                relevant_count++;
                anchor = &pt;
                continue;
            }

            // compute time and distance delta from the anchor
            double time_diff = std::difftime(pt.timestamp, anchor->timestamp);
            double dist_diff = HaversineDistance(anchor->lat, anchor->lon, pt.lat, pt.lon);

            // mark as relevant if time or distance threshold exceeded
            if (time_diff >= SAMPLING_TIME_THRESHOLD_S || dist_diff >= SAMPLING_DIST_THRESHOLD_M) {
                pt.is_relevant = true;
                relevant_count++;
                anchor = &pt;
            }
        }
    }

    m_track.relevant_count = relevant_count;
}

void MrModel::UpdateTrackPointWeather(size_t segment_idx, size_t point_idx, std::optional<WeatherData> data, std::vector<WeatherData> meteogram)
{
    // validate & set segment
    if (segment_idx >= m_track.segments.size()) return;
    auto& seg = m_track.segments[segment_idx];

    // validate & set point
    if (point_idx >= seg.points.size()) return;
    TrackPoint& pt = seg.points[point_idx];
    
    // ensure `is_relevant` flag set to true
    pt.is_relevant = true;

    // update weather data and meteogram if provided
    if (data.has_value()) pt.weather = std::move(data.value());
    if (!meteogram.empty()) pt.meteogram = std::move(meteogram);
}
