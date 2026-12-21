#include "config.h"
#include "simulation.h"
#include "statistics.h"
#include "io_handler.h"
#include "random_utils.h"
#include "table_formatter.h"
#include <iostream>
#include <exception>
#include <vector>

namespace {
std::vector<SimulationResult> run_batch(double probability) {
    std::vector<SimulationResult> batch;
    batch.reserve(RUNS_COUNT);
    for (int i = 0; i < RUNS_COUNT; ++i)
        batch.push_back(run_single_simulation(probability));
    return batch;
}
}

int main() {
    try {
        setup_console();
        init_random();
        const std::vector<double> probabilities(PROBABILITIES, PROBABILITIES + NUM_PROBABILITIES);
        std::vector<FinalStats> stats;
        std::vector<std::vector<SimulationResult>> runs;
        for (double probability : probabilities) {
            runs.push_back(run_batch(probability));
            stats.push_back(calculate_statistics(runs.back()));
            print_pretty_table(probability, stats.back());
        }

        const std::vector<SimulationResult> control_runs = run_batch(CONTROL_PROBABILITY);
        const FinalStats control_stats = calculate_statistics(control_runs);
        std::cout << "\n=== Контрольный запуск (вероятность 0%) ===\n";
        print_pretty_table(CONTROL_PROBABILITY, control_stats);

        if (!write_daily_csv(CSV_DAILY_FILE, probabilities, stats) ||
            !write_summary_csv(CSV_SUMMARY_FILE, probabilities, stats) ||
            !write_runs_csv(CSV_RUNS_FILE, probabilities, runs) ||
            !write_daily_csv(CSV_CONTROL_FILE, {CONTROL_PROBABILITY}, {control_stats})) {
            std::cerr << "Ошибка записи CSV в текущий рабочий каталог.\n";
            return 1;
        }
        std::cout << "CSV сохранены в текущем рабочем каталоге: " << CSV_DAILY_FILE
                  << ", " << CSV_SUMMARY_FILE << ", " << CSV_RUNS_FILE
                  << ", " << CSV_CONTROL_FILE << '\n';
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
