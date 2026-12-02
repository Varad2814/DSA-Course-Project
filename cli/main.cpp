#include "cli/render.h"
#include "core/algorithms.h"
#include "core/graph.h"
#include "core/storage.h"
#include "core/util.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

using namespace campus;
using namespace campus::cli;
using namespace campus::cli::col;

void runDemo(const Graph& g) {
    int mg = g.idOf("Main Gate");
    int ss = g.idOf("Sports Ground");
    int lib = g.idOf("Library");
    int hub = g.idOf("Innovation Hub");
    int med = g.idOf("Medical Centre");
    int hos = g.idOf("Hostel");
    if (mg < 0 || ss < 0 || lib < 0 || hub < 0 || med < 0 || hos < 0) {
        std::cout << YEL << "  Demo needs the default campus. Use option 16 to reset it first." << R
                  << "\n";
        return;
    }
    renderGraph(g);
    renderBfs(g, runBfs(g, mg));
    renderDfs(g, runDfs(g, mg));
    renderRoute(g, findRoutes(g, mg, ss));
    renderTrip(g, planTrip(g, mg, {lib, hub, med, hos, ss}, true));
    renderNearest(g, findNearest(g, lib, "Food"));
    renderAnalytics(g, computeAnalytics(g));
}

}  // namespace

int main() {
    using namespace campus;
    using namespace campus::cli;
    using namespace campus::cli::col;

    initTerminal();
    Graph g;
    g.loadDefault();
    banner();

    while (true) {
        menu(g);
        std::string c = readLine("\n  ➤ Choose: ");

        if (c == "0") {
            std::cout << "\n  Safe travels! 👋\n\n";
            break;
        } else if (c == "1") {
            std::string n = readLine("  Location name: ");
            std::string k =
                readLine("  Category (Academic/Food/Hostel/Sports/Medical/Parking/Admin/Gate/...): ");
            if (n.empty()) {
                std::cout << RED << "  ✖ Name cannot be empty." << R << "\n";
            } else if (g.addLocation(n, k) < 0) {
                std::cout << RED << "  ✖ A location with that name already exists." << R << "\n";
            } else {
                g.autoLayout(true);
                std::cout << GRN << "  ✔ Added \"" << n << "\"." << R << "\n";
            }
        } else if (c == "2") {
            int a = pickLocation(g, "  From: ");
            if (a < 0) continue;
            int b = pickLocation(g, "  To: ");
            if (b < 0) continue;
            int w = askInt("  Distance in metres: ");
            if (g.addPath(a, b, w)) {
                std::cout << GRN << "  ✔ Path " << g.nm(a) << " ⇄ " << g.nm(b) << " (" << w
                          << " m) saved." << R << "\n";
            } else {
                std::cout << RED << "  ✖ Invalid (same location, or distance not a positive number)."
                          << R << "\n";
            }
        } else if (c == "3") {
            renderGraph(g);
        } else if (c == "4") {
            renderMatrix(g, computeAllPairs(g));
        } else if (c == "5") {
            int s = pickLocation(g, "  Start BFS from: ");
            if (s >= 0) renderBfs(g, runBfs(g, s));
        } else if (c == "6") {
            int s = pickLocation(g, "  Start DFS from: ");
            if (s >= 0) renderDfs(g, runDfs(g, s));
        } else if (c == "7") {
            int a = pickLocation(g, "  From: ");
            if (a < 0) continue;
            int b = pickLocation(g, "  To: ");
            if (b < 0) continue;
            renderRoute(g, findRoutes(g, a, b));
        } else if (c == "8") {
            int s = pickLocation(g, "  Start at: ");
            if (s < 0) continue;
            std::cout << DIM << "  Enter stops one per line (empty line to finish, max 12)." << R
                      << "\n";
            std::vector<int> stops;
            while (true) {
                std::string in = readLine("  Stop #" + std::to_string(stops.size() + 1) + ": ");
                if (in.empty()) break;
                int id = resolveAndReport(g, in);
                if (id >= 0) stops.push_back(id);
            }
            std::string back = lower(readLine("  Return to start? (y/n): "));
            renderTrip(g, planTrip(g, s, stops, back == "y" || back == "yes"));
        } else if (c == "9") {
            int s = pickLocation(g, "  I'm at: ");
            if (s < 0) continue;
            renderNearest(
                g, findNearest(g, s, readLine("  Looking for (Food/Medical/Parking/Sports/Hostel/...): ")));
        } else if (c == "10") {
            int a = pickLocation(g, "  Path end 1: ");
            if (a < 0) continue;
            int b = pickLocation(g, "  Path end 2: ");
            if (b < 0) continue;
            int r = g.toggleBlock(a, b);
            if (r < 0) {
                std::cout << RED << "  ✖ No direct path between them." << R << "\n";
            } else {
                std::cout << (r ? std::string(RED) +
                                      "  ⛔ Path BLOCKED (construction / waterlogging!). All routes now avoid it."
                                : std::string(GRN) + "  ✔ Path reopened.")
                          << R << "\n";
            }
        } else if (c == "11") {
            std::string w = readLine("  Remove (1) location or (2) path? ");
            if (w == "1") {
                int a = pickLocation(g, "  Location to remove: ");
                if (a >= 0) {
                    std::string nmv = g.nm(a);
                    g.removeLocation(a);
                    std::cout << GRN << "  ✔ Removed \"" << nmv << "\" and all its paths." << R
                              << "\n";
                }
            } else if (w == "2") {
                int a = pickLocation(g, "  Path end 1: ");
                if (a < 0) continue;
                int b = pickLocation(g, "  Path end 2: ");
                if (b < 0) continue;
                std::cout << (g.removePath(a, b) ? std::string(GRN) + "  ✔ Path removed."
                                                : std::string(RED) + "  ✖ No such path.")
                          << R << "\n";
            }
        } else if (c == "12") {
            renderAnalytics(g, computeAnalytics(g));
        } else if (c == "13") {
            std::string w = lower(readLine("  (s)ave or (l)oad? "));
            std::string f = readLine("  File name [campus.txt]: ");
            if (f.empty()) f = "campus.txt";
            if (w == "s") {
                std::cout << (saveGraph(g, f) ? std::string(GRN) + "  ✔ Saved to " + f
                                              : std::string(RED) + "  ✖ Could not write file")
                          << R << "\n";
            } else if (w == "l") {
                std::cout << (loadGraph(g, f) ? std::string(GRN) + "  ✔ Loaded " + f
                                              : std::string(RED) + "  ✖ File not found")
                          << R << "\n";
            }
        } else if (c == "14") {
            std::string f = readLine("  File name [campus.dot]: ");
            if (f.empty()) f = "campus.dot";
            if (exportDot(g, f)) {
                std::cout << GRN << "  ✔ Exported " << f << R
                          << "\n  Paste its contents into https://dreampuf.github.io/GraphvizOnline to see the map.\n";
            } else {
                std::cout << RED << "  ✖ Could not write file" << R << "\n";
            }
        } else if (c == "15") {
            runDemo(g);
        } else if (c == "16") {
            g.loadDefault();
            std::cout << GRN << "  ✔ Default campus restored." << R << "\n";
        } else if (c == "17") {
            gAnimate = !gAnimate;
            std::cout << "  Animation " << (gAnimate ? "ON" : "OFF") << "\n";
        } else {
            std::cout << YEL << "  Unknown option." << R << "\n";
        }
    }
    return 0;
}
