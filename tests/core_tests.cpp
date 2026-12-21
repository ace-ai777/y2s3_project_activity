#include "simulation.h"
#include "statistics.h"
#include "random_utils.h"
#include "io_handler.h"
#include "table_formatter.h"
#include "format_utils.h"
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <limits>
#include <fstream>
#include <iterator>
#include <string>
#include <algorithm>
namespace {
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
int attempts[SIMULATION_DAYS + 1][TOTAL_USERS]{};
bool known_users[TOTAL_USERS]{};
int known_count = 0;
int day2_senders = 0;
int chain_sender = -1;
int next_chain_sender = -1;
int last_day_seen = 0;
int special_user = -1;

int take_unknown_user() {
    for (int u = 0; u < TOTAL_USERS; ++u) {
        if (!known_users[u]) {
            known_users[u] = true;
            ++known_count;
            return u;
        }
    }
    throw std::runtime_error("No unknown users left");
}

int any_other_user(int sender) { return sender == 0 ? 1 : 0; }

bool scripted(int day, int sender, int& recipient, double) {
    if (day == 2 && attempts[day][sender] == 0) {
        known_users[sender] = true;
        ++day2_senders;
    }
    ++attempts[day][sender];
    recipient = any_other_user(sender);
    if (day == 2 && day2_senders == INITIAL_INFORMED && attempts[day][sender] == ATTEMPTS_PER_DAY) {
        special_user = take_unknown_user();
        recipient = special_user;
        return true;
    }
    return false;
}
bool fill_population(int day, int sender, int& recipient, double) {
    if (day == 2 && attempts[day][sender] == 0) {
        known_users[sender] = true;
        ++known_count;
    }
    ++attempts[day][sender];
    recipient = take_unknown_user();
    return true;
}
bool late_chain(int day, int sender, int& recipient, double) {
    if (day != last_day_seen) {
        if (next_chain_sender >= 0) chain_sender = next_chain_sender;
        next_chain_sender = -1;
        last_day_seen = day;
    }
    if (day == 2 && attempts[day][sender] == 0) {
        known_users[sender] = true;
        ++day2_senders;
    }
    ++attempts[day][sender];
    recipient = any_other_user(sender);
    if (day == 2 && day2_senders == INITIAL_INFORMED && attempts[day][sender] == ATTEMPTS_PER_DAY) {
        next_chain_sender = take_unknown_user();
        recipient = next_chain_sender;
        return true;
    }
    if (day > 2 && sender == chain_sender && attempts[day][sender] == 1) {
        next_chain_sender = take_unknown_user();
        recipient = next_chain_sender;
        return true;
    }
    return false;
}
bool failed_attempt(int day, int sender, int& recipient, double) {
    if (day == 2 && attempts[day][sender] == 0) {
        known_users[sender] = true;
        ++day2_senders;
    }
    ++attempts[day][sender];
    recipient = any_other_user(sender);
    return false;
}
bool threshold_on_last_day(int day, int sender, int& recipient, double) {
    if (day != last_day_seen) {
        if (next_chain_sender >= 0) chain_sender = next_chain_sender;
        next_chain_sender = -1;
        last_day_seen = day;
    }
    if (day == 2 && attempts[day][sender] == 0) {
        known_users[sender] = true;
        ++known_count;
        ++day2_senders;
    }
    ++attempts[day][sender];
    recipient = any_other_user(sender);
    if (day == 2 && day2_senders == INITIAL_INFORMED && attempts[day][sender] == ATTEMPTS_PER_DAY) {
        next_chain_sender = take_unknown_user();
        recipient = next_chain_sender;
        return true;
    }
    if (day > 2 && day < 27 && sender == chain_sender && attempts[day][sender] == 1) {
        next_chain_sender = take_unknown_user();
        recipient = next_chain_sender;
        return true;
    }
    if (day >= 27 && known_count < REACH_TARGET) {
        recipient = take_unknown_user();
        return true;
    }
    return false;
}
std::string read_file(const char* path) {
    std::ifstream input(path, std::ios::binary);
    require(input.good(), "Cannot read test CSV");
    return std::string(std::istreambuf_iterator<char>(input), {});
}
void check_run(const SimulationResult& r) {
    int previous = INITIAL_INFORMED, first = -1;
    for (int d = 0; d < SIMULATION_DAYS; ++d) {
        require(r.informed_per_day[d] >= previous && r.informed_per_day[d] <= TOTAL_USERS, "Invalid count");
        if (first < 0 && r.informed_per_day[d] >= REACH_TARGET) first = d + 1;
        previous = r.informed_per_day[d];
    }
    require(r.informed_per_day[0] == INITIAL_INFORMED, "Day 1 must not spread");
    require(r.reached_100 == (first > 0) && r.day_reached_100 == first, "Incorrect threshold day");
}
void test(int id) {
    init_random(12345);
    if (id == 1) {
        auto r = run_single_simulation(0);
        for (int n : r.informed_per_day) require(n == INITIAL_INFORMED, "Zero probability");
        check_run(r);
    } else if (id == 2) {
        auto r = run_single_simulation(1, scripted);
        require(day2_senders == INITIAL_INFORMED && special_user >= 0, "Initial senders missing");
        for (int d = 1; d <= SIMULATION_DAYS; ++d)
            for (int u = 0; u < TOTAL_USERS; ++u) {
                const bool active = (known_users[u] && u != special_user && d >= 2 && d <= 4) ||
                                    (u == special_user && d >= 3 && d <= 5);
                require(attempts[d][u] == (active ? ATTEMPTS_PER_DAY : 0), "Sender timing/attempt count");
            }
        require(r.informed_per_day[0] == INITIAL_INFORMED, "Initial receipt day");
        for (int d = 1; d < SIMULATION_DAYS; ++d)
            require(r.informed_per_day[d] == INITIAL_INFORMED + 1, "Same-day count or duplicate recipient");
        check_run(r);
    } else if (id == 3) {
        auto r = run_single_simulation(1, fill_population);
        check_run(r);
        require(r.informed_per_day[0] == 5 && r.informed_per_day[1] == 15 &&
                r.informed_per_day[2] == 45 && r.informed_per_day[3] == 135, "Daily cascade");
        require(r.day_reached_100 == 4, "First threshold day");
        for (int d = 4; d < SIMULATION_DAYS; ++d) require(r.informed_per_day[d] == TOTAL_USERS, "Completion tail");
        int count = 0;
        for (const auto& day : attempts) for (int n : day) count += n;
        require(count == TOTAL_USERS - INITIAL_INFORMED, "Did not stop on full population");
    } else if (id == 4) {
        for (int sender = 0; sender < TOTAL_USERS; ++sender) {
            bool seen[TOTAL_USERS]{};
            bool duplicate = false;
            for (int i = 0; i < 5000; ++i) {
                int r = get_random_recipient(sender);
                require(r >= 0 && r < TOTAL_USERS && r != sender, "Recipient bounds");
                duplicate = duplicate || seen[r]; seen[r] = true;
            }
            for (int r = 0; r < TOTAL_USERS; ++r) if (r != sender) require(seen[r], "Recipient unreachable");
            require(duplicate, "Repeated recipients forbidden");
        }
    } else if (id == 5) {
        SimulationResult a{}, b{}, c{};
        for (int d = 0; d < SIMULATION_DAYS; ++d) {
            a.informed_per_day[d] = d < 1 ? 5 : 100;
            b.informed_per_day[d] = d < 3 ? 5 : 150;
            c.informed_per_day[d] = 5;
        }
        a.reached_100 = true; a.day_reached_100 = 2;
        b.reached_100 = true; b.day_reached_100 = 4;
        const auto s = calculate_statistics({a,b,c});
        require(s.runs_count == 3 && s.runs_reached_100 == 2, "Success count");
        require(std::abs(s.percent_reached_100 - 200.0/3) < 1e-10 && s.avg_day_reached_100 == 3, "Threshold statistics");
        require(s.avg_informed_per_day[0] == 5 && s.avg_informed_per_day[3] == 85, "Daily means");
        auto empty = calculate_statistics({});
        require(empty.runs_count == 0 && empty.avg_day_reached_100 == -1 && empty.percent_reached_100 == 0, "Empty statistics");
        auto failed = calculate_statistics({c});
        require(failed.runs_reached_100 == 0 && failed.avg_day_reached_100 == -1, "Failed run day");
    } else if (id == 6) {
        auto a = run_single_simulation(0.3), b = run_single_simulation(0.3);
        init_random(12345);
        auto c = run_single_simulation(0.3), d = run_single_simulation(0.3);
        bool different = false;
        for (int i = 0; i < SIMULATION_DAYS; ++i) {
            require(a.informed_per_day[i] == c.informed_per_day[i] && b.informed_per_day[i] == d.informed_per_day[i], "Seed reproducibility");
            different = different || a.informed_per_day[i] != b.informed_per_day[i];
        }
        require(different, "Runs reseeded");
        init_random(12345);
        run_single_simulation(0, failed_attempt);
        bool non_sequential = false;
        for (int u = 0; u < INITIAL_INFORMED; ++u) non_sequential = non_sequential || !known_users[u];
        require(day2_senders == INITIAL_INFORMED && non_sequential, "Initial users must be random");
    } else if (id == 7) {
        for (double p : {0.0,0.1,0.3,0.5,1.0})
            for (int n = 0; n < 100; ++n) check_run(run_single_simulation(p));
    } else if (id == 8) {
        int caught = 0;
        for (double p : {-0.1,1.1,std::numeric_limits<double>::quiet_NaN()}) {
            try { run_single_simulation(p); } catch (const std::invalid_argument&) { ++caught; }
        }
        require(caught == 3, "Invalid probabilities accepted");
        for (int i = 0; i < 100; ++i) require(!check_probability(0) && check_probability(1), "Probability endpoints");
    } else if (id == 9) {
        auto r = run_single_simulation(0);
        auto s = calculate_statistics({r});
        require(write_daily_csv("test_daily.csv", {0}, {s}), "Daily CSV write");
        require(write_summary_csv("test_summary.csv", {0}, {s}), "Summary CSV write");
        require(write_runs_csv("test_runs.csv", {0}, {{r}}), "Runs CSV write");
        require(!write_daily_csv("missing-directory/test.csv", {0}, {s}), "Open error ignored");
        require(!write_summary_csv("unused.csv", {0}, {}), "Mismatched scenarios accepted");
        std::ifstream f("test_runs.csv", std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(f)), {});
        require(text.substr(0,3) == "\xEF\xBB\xBF", "Missing UTF-8 BOM");
        require(std::count(text.begin(), text.end(), '\n') == 2, "CSV rows");
        require(text.find("не достигнуто") != std::string::npos, "Missing unsuccessful label");
    } else if (id == 10) {
        auto r = run_single_simulation(1, late_chain);
        check_run(r);
        for (int d = 0; d < SIMULATION_DAYS; ++d)
            require(r.informed_per_day[d] == INITIAL_INFORMED + d, "Last-day update lost");
        require(next_chain_sender >= 0 && attempts[SIMULATION_DAYS][next_chain_sender] == 0,
                "Last-day recipient sent immediately");
    } else if (id == 11) {
        auto r = run_single_simulation(0, failed_attempt);
        check_run(r);
        require(day2_senders == INITIAL_INFORMED, "Initial senders missing");
        for (int d = 1; d <= SIMULATION_DAYS; ++d)
            for (int u = 0; u < TOTAL_USERS; ++u)
                require(attempts[d][u] == (known_users[u] && d >= 2 && d <= 4 ? 2 : 0),
                        "Failed attempts must count toward daily limit");
        for (int n : r.informed_per_day) require(n == INITIAL_INFORMED, "Failed attempt informed recipient");
    } else if (id == 12) {
        auto r = run_single_simulation(1, threshold_on_last_day);
        check_run(r);
        require(r.informed_per_day[28] == 98 && r.informed_per_day[29] == 100 &&
                r.reached_100 && r.day_reached_100 == 30, "Last-day threshold");
        const auto stats = calculate_statistics({r});
        require(stats.runs_reached_100 == 1 && stats.avg_day_reached_100 == 30 &&
                stats.percent_reached_100 == 100, "Last-day statistics");
        SimulationResult failed{};
        for (int& value : failed.informed_per_day) value = INITIAL_INFORMED;
        const auto mixed = calculate_statistics({r,failed});
        require(mixed.runs_reached_100 == 1 && mixed.avg_day_reached_100 == 30 &&
                mixed.percent_reached_100 == 50 && mixed.avg_informed_per_day[29] == 52.5,
                "Mixed last-day statistics");
    } else if (id == 13) {
        require(format_utils::fmt(1.25, 2) == "1.25", "Decimal format");
        require(format_utils::probabilityLabel(.125) == "12.5%" &&
                format_utils::probabilityLabel(.125, true) == "12%", "Distinct percent formats");
        SimulationResult run{};
        for (int& value : run.informed_per_day) value = 5;
        FinalStats stats = calculate_statistics({run});
        require(write_daily_csv("format_daily.csv", {.1,.3,.5}, {stats,stats,stats}), "Daily write");
        require(write_summary_csv("format_summary.csv", {.1}, {stats}), "Summary write");
        std::string expected = "\xEF\xBB\xBFДень;Вероятность 10%;Вероятность 30%;Вероятность 50%\r\n";
        for (int day = 1; day <= 30; ++day) expected += std::to_string(day) + ";5,00;5,00;5,00\r\n";
        require(read_file("format_daily.csv") == expected, "Daily CSV format changed");
        require(read_file("format_summary.csv") == std::string("\xEF\xBB\xBF") +
                "Вероятность;Среднее на 30-й день;Запусков ≥100;Доля запусков ≥100, %;Средний день достижения 100;Всего запусков\r\n"
                "10%;5,00;0;0,00;не достигнуто;1\r\n", "Summary CSV format changed");
    } else if (id == 14) {
        SimulationResult run{};
        for (int& value : run.informed_per_day) value = 5;
        const auto stats = calculate_statistics({run});
        std::ostringstream capture;
        auto* previous = std::cout.rdbuf(capture.rdbuf());
        print_pretty_table(.1, stats);
        std::cout.rdbuf(previous);
        const std::string output = capture.str();
        require(output.find("Вероятность: 10%") != std::string::npos &&
                output.find("Дни 1–10:") != std::string::npos &&
                output.find("Дни 11–20:") != std::string::npos &&
                output.find("Дни 21–30:") != std::string::npos &&
                output.find("не достигнуто") != std::string::npos &&
                output.find("Запусков на вероятность: 1") != std::string::npos, "Console structure changed");
    } else throw std::runtime_error("Unknown test");
}
}
int main(int argc, char** argv) {
    try { require(argc == 2, "Test id required"); test(std::stoi(argv[1])); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
    return 0;
}
