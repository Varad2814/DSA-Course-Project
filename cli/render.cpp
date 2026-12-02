#include "cli/render.h"
#include "core/algorithms.h"
#include "core/util.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace campus {
namespace cli {

using namespace col;

bool gAnimate = true;

void initTerminal() {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD m = 0;
    if (GetConsoleMode(h, &m)) SetConsoleMode(h, m | 0x0004);  // enable ANSI colours
#endif
}

void pauseMs(int ms) {
    if (gAnimate) {
        std::cout.flush();
#ifdef _WIN32
        Sleep(ms);  // portable: works on every MinGW / MSVC setup
#else
        usleep(ms * 1000);
#endif
    }
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt;
    std::cout.flush();
    std::string s;
    if (!std::getline(std::cin, s)) {
        std::cout << "\n";
        std::exit(0);
    }
    return trim(s);
}

int askInt(const std::string& prompt, int def) {
    std::string s = readLine(prompt);
    try {
        return std::stoi(s);
    } catch (...) {
        return def;
    }
}

int resolveAndReport(const Graph& g, const std::string& input) {
    ResolveResult r = g.resolve(input);
    switch (r.status) {
        case ResolveStatus::Ok:
            return r.id;
        case ResolveStatus::BadId:
            std::cout << RED << "  ✖ No location with id " << r.query << R << "\n";
            return -1;
        case ResolveStatus::Ambiguous:
            std::cout << YEL << "  ⚠ Ambiguous, did you mean: ";
            for (std::size_t i = 0; i < r.suggestions.size(); i++) {
                std::cout << g.nm(r.suggestions[i]) << (i + 1 < r.suggestions.size() ? ", " : "");
            }
            std::cout << R << "\n";
            return -1;
        case ResolveStatus::NotFound:
            if (!r.suggestions.empty()) {
                std::cout << YEL << "  ⚠ \"" << r.query << "\" not found. Did you mean \""
                          << g.nm(r.suggestions[0]) << "\"?" << R << "\n";
            } else if (!r.query.empty()) {
                std::cout << RED << "  ✖ Location \"" << r.query << "\" not found." << R << "\n";
            }
            return -1;
    }
    return -1;
}

int pickLocation(const Graph& g, const std::string& prompt) {
    return resolveAndReport(g, readLine(prompt));
}

void heading(const std::string& title) {
    std::cout << "\n" << B << CYN << "  ══ " << title << " ══" << R << "\n\n";
}

void banner() {
    std::cout << CYN << B << R;
    std::cout << CYN << B
              << "\n   ╔═══════════════════════════════════════════════════════════╗\n"
              << "   ║   🗺️   C A M P U S   N A V I G A T O R                      ║\n"
              << "   ║   Graph • BFS • DFS • Dijkstra • TSP • Tarjan • Kruskal   ║\n"
              << "   ╚═══════════════════════════════════════════════════════════╝" << R << "\n";
}

void menu(const Graph& g) {
    std::cout << "\n" << DIM << "  ─────────────────────────────────────────────────────────────" << R << "\n";
    std::cout << "  " << DIM << "Locations: " << g.activeCount() << "   Paths: " << g.edgeCount()
              << "   Blocked: " << g.blockedCount() << "   Animation: " << (gAnimate ? "on" : "off")
              << R << "\n\n";
    std::cout << "   " << B << " 1" << R << "  Add location            " << B << " 2" << R << "  Add / update path\n"
              << "   " << B << " 3" << R << "  Display graph           " << B << " 4" << R << "  Matrix + all-pairs table\n"
              << "   " << B << " 5" << R << "  BFS                     " << B << " 6" << R << "  DFS\n"
              << "   " << B << " 7" << R << "  Find path (A → B)       " << B << " 8" << R << "  Multi-stop trip planner\n"
              << "   " << B << " 9" << R << "  Nearest facility        " << B << "10" << R << "  Block / unblock path\n"
              << "   " << B << "11" << R << "  Remove location / path  " << B << "12" << R << "  Campus analytics\n"
              << "   " << B << "13" << R << "  Save / Load file        " << B << "14" << R << "  Export Graphviz (.dot)\n"
              << "   " << B << "15" << R << "  Auto demo               " << B << "16" << R << "  Reset to default campus\n"
              << "   " << B << "17" << R << "  Toggle animation        " << B << " 0" << R << "  Exit\n";
    std::cout << DIM << "  (type a location by name, part of a name, or its [id])" << R << "\n";
}

namespace {

std::string pathStr(const Graph& g, const std::vector<int>& path) {
    std::string s;
    for (std::size_t i = 0; i < path.size(); i++) {
        s += g.nm(path[i]) + (i + 1 < path.size() ? " → " : "");
    }
    return s;
}

void showRoute(const Graph& g, const std::string& label, const std::vector<int>& path, const char* colour) {
    std::cout << "  " << B << colour << label << R << "\n";
    if (path.empty()) {
        std::cout << "     " << RED << "no route found" << R << "\n\n";
        return;
    }
    int d = pathLength(g, path);
    std::cout << "     " << pathStr(g, path) << "\n     " << DIM << d << " m  |  "
              << path.size() - 1 << " hop(s)  |  walk ≈ " << eta(d) << R << "\n\n";
}

}  // namespace

void renderGraph(const Graph& g) {
    heading("CAMPUS GRAPH  (array of linked lists)");
    for (int u = 0; u < g.size(); u++) {
        if (!g.isAlive(u)) continue;
        std::cout << "  " << B << "[" << std::setw(2) << u << "] " << std::left << std::setw(18)
                  << g.nm(u) << std::right << R << DIM << std::setw(9) << std::left << g.kd(u)
                  << std::right << R << " ";
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (e->blocked) {
                std::cout << RED << "──▶ [" << g.nm(e->to) << " | " << e->w << "m ✖]" << R << " ";
            } else {
                std::cout << GRN << "──▶" << R << " [" << g.nm(e->to) << " | " << e->w << "m] ";
            }
        }
        std::cout << DIM << "──▶ NULL" << R << "\n";
    }
    std::cout << "\n  " << DIM << "V = " << g.activeCount() << ", E = " << g.edgeCount()
              << ", blocked paths = " << g.blockedCount() << R << "\n";
}

void renderMatrix(const Graph& g, const AllPairsResult& ap) {
    int n = static_cast<int>(ap.ids.size());
    if (n == 0) return;

    heading("ADJACENCY MATRIX (direct paths, metres)");
    std::cout << "      ";
    for (int j : ap.ids) std::cout << std::setw(5) << j;
    std::cout << "\n";
    for (int a = 0; a < n; a++) {
        std::cout << "  " << std::setw(3) << ap.ids[a] << " ";
        for (int b = 0; b < n; b++) {
            int val = ap.direct[a][b];
            if (a == b) {
                std::cout << DIM << std::setw(5) << "0" << R;
            } else if (val == -1) {
                std::cout << DIM << std::setw(5) << "." << R;
            } else if (val == -2) {
                std::cout << RED << std::setw(5) << "X" << R;
            } else {
                std::cout << GRN << std::setw(5) << val << R;
            }
        }
        std::cout << "\n";
    }

    heading("ALL-PAIRS SHORTEST DISTANCES  (Floyd–Warshall, metres)");
    std::cout << "      ";
    for (int j : ap.ids) std::cout << std::setw(5) << j;
    std::cout << "\n";
    for (int a = 0; a < n; a++) {
        std::cout << "  " << std::setw(3) << ap.ids[a] << " ";
        for (int b = 0; b < n; b++) {
            if (ap.dist[a][b] >= INF) {
                std::cout << RED << std::setw(5) << "--" << R;
            } else {
                std::cout << std::setw(5) << ap.dist[a][b];
            }
        }
        std::cout << "  " << DIM << g.nm(ap.ids[a]) << R << "\n";
    }
}

void renderBfs(const Graph& g, const BfsResult& res) {
    heading("BFS from " + g.nm(res.start) + "  (queue-based, level by level)");
    for (const auto& step : res.trace) {
        std::cout << "  " << GRN << "visit " << R << B << std::left << std::setw(18)
                  << g.nm(step.node) << std::right << R << DIM << "level " << step.level
                  << "   queue: [";
        for (std::size_t i = 0; i < step.frontier.size(); i++) {
            std::cout << g.nm(step.frontier[i]) << (i + 1 < step.frontier.size() ? ", " : "");
        }
        std::cout << "]" << R << "\n";
        pauseMs(120);
    }

    std::cout << "\n  " << B << "Traversal order: " << R;
    for (std::size_t i = 0; i < res.order.size(); i++) {
        std::cout << g.nm(res.order[i]) << (i + 1 < res.order.size() ? " → " : "");
    }
    std::cout << "\n\n  " << B << "Walking-distance rings (hops from " << g.nm(res.start) << "):"
              << R << "\n";

    int maxL = 0;
    for (int v : res.order) maxL = std::max(maxL, res.level[v]);
    for (int L = 0; L <= maxL; L++) {
        std::cout << "    ring " << L << ": ";
        bool first = true;
        for (int v : res.order) {
            if (res.level[v] == L) {
                std::cout << (first ? "" : ", ") << g.nm(v);
                first = false;
            }
        }
        std::cout << "\n";
    }
    if (res.unreachable) {
        std::cout << "\n  " << YEL << "⚠ " << res.unreachable
                  << " location(s) not reachable from here." << R << "\n";
    }
}

void renderDfs(const Graph& g, const DfsResult& res) {
    heading("DFS from " + g.nm(res.start) + "  (recursive, shown as a tree)");
    for (const auto& step : res.trace) {
        int depth = step.level;
        std::cout << "  " << std::string(depth * 3, ' ') << (depth ? "└─ " : "") << B
                  << g.nm(step.node) << R << "\n";
        pauseMs(100);
    }
    std::cout << "\n  " << B << "Recursive order : " << R;
    for (std::size_t i = 0; i < res.recursiveOrder.size(); i++) {
        std::cout << g.nm(res.recursiveOrder[i])
                  << (i + 1 < res.recursiveOrder.size() ? " → " : "");
    }
    std::cout << "\n  " << B << "Iterative order : " << R;
    for (std::size_t i = 0; i < res.iterativeOrder.size(); i++) {
        std::cout << g.nm(res.iterativeOrder[i])
                  << (i + 1 < res.iterativeOrder.size() ? " → " : "");
    }
    std::cout << "\n  "
              << (res.same ? std::string(GRN) + "✔ Both versions give the same order (stack == recursion)"
                           : std::string(RED) + "✖ mismatch")
              << R << "\n";
}

void renderRoute(const Graph& g, const RouteResult& res) {
    heading("ROUTE: " + g.nm(res.from) + "  →  " + g.nm(res.to));
    if (res.sameLocation) {
        std::cout << "  You are already there 🙂\n";
        return;
    }
    if (!res.reachable) {
        std::cout << "  " << RED << "✖ No route exists between these locations." << R << "\n";
        if (res.blockedCount) {
            std::cout << "  " << YEL << "Tip: " << res.blockedCount
                      << " path(s) are blocked. Unblock one with menu option 10." << R << "\n";
        }
        return;
    }

    showRoute(g, "★ SHORTEST DISTANCE  (Dijkstra + min-heap)", res.shortest, GRN);
    showRoute(g, "◆ FEWEST HOPS  (BFS)", res.fewestHops, CYN);
    showRoute(g, "◇ FIRST ROUTE FOUND  (DFS - not optimal!)", res.firstFoundDfs, YEL);

    const int show = 5;
    std::cout << "  " << B << MAG << "ALL simple routes (backtracking): " << res.totalRoutes
              << " found" << R << "\n";
    for (int i = 0; i < static_cast<int>(res.allRoutes.size()) && i < show; i++) {
        std::cout << "     #" << i + 1 << "  " << std::setw(5) << res.allRoutes[i].distance
                  << " m  " << DIM << pathStr(g, res.allRoutes[i].path) << R << "\n";
    }
    if (res.totalRoutes > show) {
        std::cout << "     " << DIM << "... and " << res.totalRoutes - show << " more" << R << "\n";
    }
    std::cout << "\n";

    std::cout << "  " << B << "Turn-by-turn (shortest route):" << R << "\n";
    for (std::size_t i = 0; i < res.turnByTurn.size(); i++) {
        const auto& step = res.turnByTurn[i];
        std::cout << "     " << i + 1 << ". Walk " << std::setw(3) << step.distance
                  << " m from " << g.nm(step.from) << " to " << B << g.nm(step.to) << R << "\n";
    }
    std::cout << "     " << GRN << "🏁 Arrived at " << g.nm(res.to) << R << "\n";
}

void renderTrip(const Graph& g, const TripPlan& plan) {
    heading("TRIP PLANNER  (Held–Karp bitmask DP)");
    if (!plan.error.empty()) {
        if (plan.error.find("Add at least") == 0) {
            std::cout << "  " << plan.error << "\n";
        } else {
            std::cout << RED << "  ✖ " << plan.error << R << "\n";
        }
        return;
    }

    std::cout << "  " << B << "Visit order: " << R << pathStr(g, plan.visitOrder) << "\n\n";
    for (std::size_t i = 0; i < plan.legs.size(); i++) {
        std::cout << "   Leg " << i + 1 << ": " << pathStr(g, plan.legs[i]) << DIM << "  ("
                  << plan.legDistances[i] << " m)" << R << "\n";
    }
    std::cout << "\n  " << B << GRN << "Total: " << plan.total << " m  (walk ≈ "
              << eta(plan.total) << ")" << R << "\n";
    if (plan.naive > plan.total) {
        std::cout << "  " << CYN << "You'd walk " << plan.naive
                  << " m in the order you typed. Optimised route saves " << plan.saved << " m ("
                  << plan.savedPercent << "%)." << R << "\n";
    } else {
        std::cout << "  " << CYN << "Your order was already optimal 👏" << R << "\n";
    }
}

void renderNearest(const Graph& g, const NearestResult& res) {
    heading("NEAREST \"" + res.category + "\" FROM " + g.nm(res.from));
    if (res.hits.empty()) {
        std::cout << "  Nothing of that category is reachable. Known categories: ";
        for (std::size_t i = 0; i < res.knownCategories.size(); i++) {
            std::cout << res.knownCategories[i]
                      << (i + 1 < res.knownCategories.size() ? ", " : "");
        }
        std::cout << "\n";
        return;
    }
    for (std::size_t i = 0; i < res.hits.size(); i++) {
        const auto& hit = res.hits[i];
        std::cout << "   " << i + 1 << ". " << B << g.nm(hit.id) << R << "  " << hit.distance
                  << " m  (≈ " << eta(hit.distance) << ")\n"
                  << "      " << DIM << pathStr(g, hit.path) << R << "\n";
    }
}

void renderAnalytics(const Graph& g, const AnalyticsResult& res) {
    heading("CAMPUS ANALYTICS");
    std::cout << "  " << B << "Locations: " << R << res.V << "   " << B << "Paths: " << R << res.E
              << "   " << B << "Blocked: " << R << res.blockedEdges << "\n";
    if (res.V > 1) {
        std::cout << "  " << B << "Density: " << R << std::fixed << std::setprecision(2)
                  << res.density << "   " << B << "Avg degree: " << R << res.avgDegree << "\n";
    }
    if (res.hubId >= 0) {
        std::cout << "  " << B << "Busiest hub: " << R << g.nm(res.hubId) << " (" << res.hubDegree
                  << " paths)\n";
    }
    std::cout << "  " << B << "Connected components: " << R << res.components
              << (res.components == 1 ? "  " + std::string(GRN) + "✔ whole campus is connected"
                                      : "  " + std::string(RED) + "✖ campus is split!")
              << R << "\n";
    if (res.components > 1) {
        for (int c = 0; c < res.components; c++) {
            std::cout << "     group " << c + 1 << ": ";
            const auto& grp = res.componentGroups[c];
            for (std::size_t i = 0; i < grp.size(); i++) {
                std::cout << g.nm(grp[i]) << (i + 1 < grp.size() ? ", " : "");
            }
            std::cout << "\n";
        }
    }
    std::cout << "  " << B << "Independent cycles (loops): " << R << res.cycles
              << (res.cycles > 0 ? "  (graph contains cycles)" : "  (it's a forest)") << "\n";

    std::cout << "\n  " << B << RED
              << "Critical paths (bridges): closing any of these disconnects part of campus" << R
              << "\n";
    if (res.bridges.empty()) {
        std::cout << "     none - campus has redundancy 👍\n";
    }
    for (const auto& b : res.bridges) {
        std::cout << "     ✖ " << g.nm(b.u) << " — " << g.nm(b.v) << DIM << "  (" << b.w
                  << " m)" << R << "\n";
    }

    std::cout << "  " << B << RED << "Critical locations (articulation points):" << R << "\n";
    if (res.articulationPoints.empty()) {
        std::cout << "     none\n";
    } else {
        for (int id : res.articulationPoints) {
            std::cout << "     ⚠ " << g.nm(id) << "\n";
        }
    }

    std::cout << "\n  " << B << BLU
              << "Minimum spanning tree (Kruskal) - cheapest set of paths keeping everything connected"
              << R << "\n";
    for (const auto& e : res.mstEdges) {
        std::cout << "     " << g.nm(e.u) << " — " << g.nm(e.v) << DIM << "  (" << e.w << " m)"
                  << R << "\n";
    }
    std::cout << "     " << B << "MST length: " << res.mstLength << " m" << R << " out of "
              << res.totalLength << " m total (" << res.totalLength - res.mstLength
              << " m is redundant, but useful for shortcuts)\n";
}

}  // namespace cli
}  // namespace campus
