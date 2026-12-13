#include "statistics.h"
FinalStats calculate_statistics(const std::vector<SimulationResult>& all_runs) {
    FinalStats stats{};
    stats.runs_count = static_cast<int>(all_runs.size());
    if (all_runs.empty()) return stats;
    double day_sum = 0;
    for (const auto& run : all_runs) {
        for (int day = 0; day < SIMULATION_DAYS; ++day) {
            stats.avg_informed_per_day[day] += run.informed_per_day[day];
        }
        if (run.reached_100) {
            ++stats.runs_reached_100;
            day_sum += run.day_reached_100;
        }
    }
    for (double& average : stats.avg_informed_per_day) average /= all_runs.size();
    stats.percent_reached_100 = 100.0 * stats.runs_reached_100 / all_runs.size();
    if (stats.runs_reached_100) stats.avg_day_reached_100 = day_sum / stats.runs_reached_100;
    return stats;
}
