#include "core/util.h"
#include "core/types.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace campus {

std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    std::size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    std::size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::size_t pos = 0;
    while (pos < s.size()) {
        std::size_t next = s.find(sep, pos);
        if (next == std::string::npos) {
            out.push_back(s.substr(pos));
            break;
        }
        out.push_back(s.substr(pos, next - pos));
        pos = next + 1;
    }
    return out;
}

int editDistance(const std::string& a, const std::string& b) {
    std::vector<std::vector<int>> d(a.size() + 1, std::vector<int>(b.size() + 1));
    for (std::size_t i = 0; i <= a.size(); i++) d[i][0] = static_cast<int>(i);
    for (std::size_t j = 0; j <= b.size(); j++) d[0][j] = static_cast<int>(j);
    for (std::size_t i = 1; i <= a.size(); i++) {
        for (std::size_t j = 1; j <= b.size(); j++) {
            d[i][j] = std::min({d[i - 1][j] + 1,
                                d[i][j - 1] + 1,
                                d[i - 1][j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
        }
    }
    return d[a.size()][b.size()];
}

std::string eta(int metres) {
    double mins = metres / WALK_M_PER_MIN;
    char buf[64];
    if (mins < 1.0) {
        std::snprintf(buf, sizeof(buf), "%d sec", static_cast<int>(mins * 60.0 + 0.5));
    } else {
        std::snprintf(buf, sizeof(buf), "%.1f min", mins);
    }
    return std::string(buf);
}

}  // namespace campus
