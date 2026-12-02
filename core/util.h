#ifndef CAMPUS_NAV_CORE_UTIL_H
#define CAMPUS_NAV_CORE_UTIL_H

#include <string>
#include <vector>

namespace campus {

std::string lower(std::string s);
std::string trim(const std::string& s);
std::vector<std::string> split(const std::string& s, char sep);
int editDistance(const std::string& a, const std::string& b);
std::string eta(int metres);

}  // namespace campus

#endif  // CAMPUS_NAV_CORE_UTIL_H
