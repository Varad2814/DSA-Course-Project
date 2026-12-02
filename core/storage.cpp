#include "core/storage.h"
#include "core/util.h"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace campus {

bool saveGraph(const Graph& g, const std::string& filename) {
    std::ofstream o(filename);
    if (!o) return false;
    o << "# Campus Navigator save file\n"
      << "# L|name|category|x|y\n"
      << "# P|nameA|nameB|metres|blocked(0/1)\n";
    char buf[64];
    for (int i = 0; i < g.size(); i++) {
        if (g.isAlive(i)) {
            std::snprintf(buf, sizeof(buf), "%.6f|%.6f", g.x(i), g.y(i));
            o << "L|" << g.nm(i) << "|" << g.kd(i) << "|" << buf << "\n";
        }
    }
    for (int u = 0; u < g.size(); u++) {
        if (g.isAlive(u)) {
            for (const Edge* e = g.edges(u); e; e = e->next) {
                if (u < e->to) {
                    o << "P|" << g.nm(u) << "|" << g.nm(e->to) << "|" << e->w << "|"
                      << (e->blocked ? 1 : 0) << "\n";
                }
            }
        }
    }
    return static_cast<bool>(o);
}

bool loadGraph(Graph& g, const std::string& filename) {
    std::ifstream in(filename);
    if (!in) return false;
    g.clear();
    std::string line;
    bool needsLayout = false;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> p = split(line, '|');
        try {
            if (!p.empty() && p[0] == "L" && p.size() >= 3) {
                double xv = -1.0;
                double yv = -1.0;
                if (p.size() >= 5 && !p[3].empty() && !p[4].empty()) {
                    try {
                        xv = std::stod(p[3]);
                        yv = std::stod(p[4]);
                    } catch (...) {
                        xv = -1.0;
                        yv = -1.0;
                        needsLayout = true;
                    }
                } else {
                    needsLayout = true;
                }
                g.addLocation(p[1], p[2], xv, yv);
            } else if (!p.empty() && p[0] == "P" && p.size() >= 5) {
                int a = g.idOf(p[1]);
                int b = g.idOf(p[2]);
                if (g.addPath(a, b, std::stoi(p[3])) && std::stoi(p[4]) == 1) {
                    g.toggleBlock(a, b);
                }
            }
        } catch (...) {
            // Skip malformed lines as in original loader
        }
    }
    if (needsLayout) g.autoLayout(true);
    return true;
}

std::string toDotString(const Graph& g) {
    std::string out =
        "graph Campus {\n  layout=neato; overlap=false; splines=true;\n  node [shape=box, "
        "style=\"rounded,filled\", fillcolor=\"#e8f0fe\", fontname=\"Helvetica\"];\n";
    for (int i = 0; i < g.size(); i++) {
        if (g.isAlive(i)) {
            out += "  \"" + g.nm(i) + "\" [tooltip=\"" + g.kd(i) + "\"];\n";
        }
    }
    for (int u = 0; u < g.size(); u++) {
        if (g.isAlive(u)) {
            for (const Edge* e = g.edges(u); e; e = e->next) {
                if (u < e->to) {
                    out += "  \"" + g.nm(u) + "\" -- \"" + g.nm(e->to) + "\" [label=\"" +
                           std::to_string(e->w) + "m\"" +
                           (e->blocked ? ", color=red, style=dashed" : "") + "];\n";
                }
            }
        }
    }
    out += "}\n";
    return out;
}

bool exportDot(const Graph& g, const std::string& filename) {
    std::ofstream o(filename);
    if (!o) return false;
    o << toDotString(g);
    return static_cast<bool>(o);
}

}  // namespace campus
