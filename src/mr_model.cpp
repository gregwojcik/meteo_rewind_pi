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

const TrackPoint* MrModel::GetTrackPoint(size_t segment_idx, size_t point_idx) const
{
    if (segment_idx >= m_track.segments.size()) return nullptr;

    const TrackSegment& segment = m_track.segments[segment_idx];
    if (point_idx >= segment.points.size()) return nullptr;

    return &segment.points[point_idx];
}

void MrModel::UpdateRelevantPoints()
{
    int relevant_count = 0;

    for (auto& seg : m_track.segments) {

        if (seg.points.empty()) continue;

        size_t n = seg.points.size();
        size_t anchor_idx = 0;

        // set first point in seg as relevant
        seg.points[0].is_relevant = true;
        relevant_count++;

        // loop over all points; check dist and time metrics agains curr anchor pt; if fulfilled - mark as relevant and update anchor
        for (size_t i = 1; i < n; i++) {

            auto& curr_pt = seg.points[i];
            const auto& anchor = seg.points[anchor_idx];

            double time_diff = std::difftime(curr_pt.timestamp, anchor.timestamp);
            double dist_diff = HaversineDistance(anchor.lat, anchor.lon, curr_pt.lat, curr_pt.lon);

            // pass if wihtin port thresholds
            if ((time_diff < PORT_TIME_THRESHOLD_S) && (dist_diff < PORT_DIST_THRESHOLD_M)) {
                continue;
            }

            // pass if within sampling thresholds
            if ((time_diff < SAMPLING_TIME_THRESHOLD_S) && (dist_diff < SAMPLING_DIST_THRESHOLD_M)) {
                continue;
            }

            // mark as relevant and update anchor
            curr_pt.is_relevant = true;
            relevant_count++;
            anchor_idx = i;
        }

        // end of segment; add last point and deduplicate within threshold
        if (n > 1) {

            // set last point in seg as relevant
            if (!seg.points[n - 1].is_relevant) {
                seg.points[n - 1].is_relevant = true;
                relevant_count++;
            }

            const auto& last_pt = seg.points[n - 1];

            // loop over points, reversed order; check for pts within half of sampling thresholds; if found - uncheck `is_relevant`
            for (size_t i = n - 2; i > 0; i--) {
                auto& curr_pt = seg.points[i];
                if (!curr_pt.is_relevant) continue;

                double time_diff = std::difftime(last_pt.timestamp, curr_pt.timestamp);
                double dist_diff = HaversineDistance(curr_pt.lat, curr_pt.lon, last_pt.lat, last_pt.lon);

                if ((time_diff < SAMPLING_TIME_THRESHOLD_S / 2.0) && (dist_diff < SAMPLING_DIST_THRESHOLD_M / 2.0)) {
                    curr_pt.is_relevant = false;
                    relevant_count--;
                }
                
                break;
            }
        }

    }

    m_track.relevant_count = relevant_count;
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
                pts.push_back({ s, p, pt.lat, pt.lon, pt.timestamp });
            }
        }
    }
    return pts;
}

void MrModel::UpdateTrackPointWeather(size_t segment_idx, size_t point_idx, std::optional<WeatherData> data, std::optional<bool> is_weather_complete)
{
    // validate & set segment
    if (segment_idx >= m_track.segments.size()) return;
    auto& seg = m_track.segments[segment_idx];

    // validate & set point
    if (point_idx >= seg.points.size()) return;
    TrackPoint& pt = seg.points[point_idx];
    
    // update weather data and completeness state if provided
    if (data.has_value()) pt.weather = std::move(data.value());
    if (is_weather_complete.has_value()) pt.is_weather_complete = is_weather_complete.value();
}

void MrModel::UpdateTrackPointMeteogram(size_t segment_idx, size_t point_idx, std::vector<WeatherData> meteogram, std::optional<bool> is_meteogram_complete)
{
    // validate & set segment
    if (segment_idx >= m_track.segments.size()) return;
    auto& seg = m_track.segments[segment_idx];

    // validate & set an already fetched relevant point
    if (point_idx >= seg.points.size()) return;
    TrackPoint& pt = seg.points[point_idx];
    if ((!pt.is_relevant) || (!pt.is_weather_complete)) return;

    // update meteogram data and completeness state if provided
    if (!meteogram.empty()) pt.meteogram = std::move(meteogram);
    if (is_meteogram_complete.has_value()) pt.is_meteogram_complete = is_meteogram_complete.value();
}
