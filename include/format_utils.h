#pragma once
#include <string>
namespace format_utils {
std::string toStr(long long value);
std::string fmt(double value, int decimals);
// CSV retains whole-percent labels; console retains up to four significant digits.
std::string probabilityLabel(double probability, bool wholePercent = false);
std::string avgFinalTitle();
std::string reachedTitle(const char* comparison = "≥");
}
