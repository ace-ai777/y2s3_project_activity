#include "format_utils.h"
#include "config.h"
#include <iomanip>
#include <locale>
#include <sstream>
namespace format_utils {
std::string toStr(long long value) { return std::to_string(value); }
std::string fmt(double value, int decimals) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::fixed << std::setprecision(decimals) << value;
    return out.str();
}
std::string probabilityLabel(double probability, bool wholePercent) {
    if (wholePercent) return fmt(probability * 100, 0) + "%";
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(4) << probability * 100 << '%';
    return out.str();
}
std::string avgFinalTitle() { return "Среднее на " + toStr(SIMULATION_DAYS) + "-й день"; }
std::string reachedTitle(const char* comparison) { return "Запусков " + std::string(comparison) + toStr(REACH_TARGET); }
}
