#include "core/algorithms.h"
#include "core/dsu.h"
#include "core/graph.h"
#include "core/minheap.h"
#include "core/storage.h"
#include "core/util.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace campus;

static void testDataStructures() {
    MinHeap h;
    assert(h.empty());
    h.push({30, 1});
    h.push({10, 2});
    h.push({20, 3});
    assert(h.pop().second == 2);
    assert(h.pop().second == 3);
    assert(h.pop().second == 1);
    assert(h.empty());

    DSU dsu(4);
    assert(dsu.unite(0, 1));
    assert(dsu.unite(2, 3));
    assert(!dsu.unite(0, 1));
    assert(dsu.unite(1, 2));
    assert(dsu.find(0) == dsu.find(3));
}

static void testStableIdsAndResolve() {
    Graph g;
    int a = g.addLocation("Alpha", "Gate", 0.1, 0.2);
    int b = g.addLocation("Beta", "Food", 0.3, 0.4);
    int c = g.addLocation("Gamma", "Academic", 0.5, 0.6);
    assert(a == 0 && b == 1 && c == 2);
    assert(g.addLocation("alpha", "Gate") == -1);  // case-insensitive unique
    assert(g.addPath(a, b, 100));
    assert(g.addPath(b, c, 50));

    assert(g.removeLocation(b));
    assert(!g.isAlive(b));
    assert(g.isAlive(c));
    assert(g.nm(c) == "Gamma");
    int d = g.addLocation("Delta", "Sports");
    assert(d == 3);  // never reuse tombstoned ID 1

    g.autoLayout(true);
    assert(g.x(d) >= 0.0 && g.x(d) <= 1.0);
    assert(g.y(d) >= 0.0 && g.y(d) <= 1.0);

    // Resolve checks
    assert(g.resolve("0").status == ResolveStatus::Ok);
    assert(g.resolve("1").status == ResolveStatus::BadId);
    assert(g.resolve("999999999999999999").status == ResolveStatus::BadId);
    assert(g.resolve("gam").id == c);
    assert(g.resolve("Gamx").status == ResolveStatus::NotFound);
    assert(!g.resolve("Gamx").suggestions.empty());
    assert(g.resolve("a").status == ResolveStatus::Ambiguous);  // Alpha, Gamma, Delta
    assert(g.resolve("").query.empty());

    std::string newName = "Delta Hall";
    double nx = 0.85;
    double ny = 0.25;
    assert(g.updateLocation(d, &newName, nullptr, &nx, &ny));
    assert(g.nm(d) == "Delta Hall");
    assert(g.x(d) == 0.85 && g.y(d) == 0.25);
    std::string dupName = "alpha";
    assert(!g.updateLocation(d, &dupName, nullptr, nullptr, nullptr));
}

static void testDefaultCampusBaselineAlgorithms() {
    Graph g;
    g.loadDefault();
    assert(g.activeCount() == 12);
    assert(g.edgeCount() == 16);
    assert(g.blockedCount() == 0);

    int mg = g.idOf("Main Gate");
    int ss = g.idOf("Sports Ground");
    int lib = g.idOf("Library");
    int hub = g.idOf("Innovation Hub");
    int med = g.idOf("Medical Centre");
    int hos = g.idOf("Hostel");

    BfsResult bfs = runBfs(g, mg);
    assert(bfs.order.size() == 12);
    assert(bfs.trace.size() == 12);
    assert(bfs.unreachable == 0);

    DfsResult dfs = runDfs(g, mg);
    assert(dfs.same);
    assert(dfs.recursiveOrder.size() == 12);
    assert(dfs.trace.size() == 12);

    RouteResult route = findRoutes(g, mg, ss);
    assert(route.reachable);
    assert(route.distance == 480);
    assert(route.shortest.size() == 4);
    assert(route.fewestHops.size() == 4);
    assert(pathLength(g, route.fewestHops) == 620);
    assert(route.firstFoundDfs.size() == 6);
    assert(pathLength(g, route.firstFoundDfs) == 680);
    assert(route.totalRoutes == 16);
    assert(!route.capped);
    assert(!route.dijkstraTrace.empty());

    TripPlan trip = planTrip(g, mg, {lib, hub, med, hos, ss}, true);
    assert(trip.error.empty());
    assert(trip.total == 1800);
    assert(trip.naive == 2140);
    assert(trip.saved == 340);
    assert(trip.savedPercent == 15);

    std::vector<int> tooMany;
    for (int i = 0; i < 13; i++) tooMany.push_back(i + 100);
    // Add 13 distinct alive stops on a tiny test graph to test MAX_TRIP_STOPS
    Graph g14;
    int s0 = g14.addLocation("S0", "Gate");
    std::vector<int> s13;
    for (int i = 1; i <= 13; i++) {
        int id = g14.addLocation("S" + std::to_string(i), "Academic");
        g14.addPath(s0, id, 10);
        s13.push_back(id);
    }
    TripPlan over = planTrip(g14, s0, s13, false);
    assert(!over.error.empty());

    NearestResult nr = findNearest(g, lib, "Food");
    assert(nr.hits.size() == 2);
    assert(g.nm(nr.hits[0].id) == "Canteen" && nr.hits[0].distance == 120);
    assert(g.nm(nr.hits[1].id) == "Mess" && nr.hits[1].distance == 290);

    AllPairsResult ap = computeAllPairs(g);
    assert(ap.ids.size() == 12);
    assert(ap.dist[mg][ss] == 480);
    assert(ap.dist[hos][g.idOf("Mess")] == 60);

    AnalyticsResult an = computeAnalytics(g);
    assert(an.V == 12);
    assert(an.E == 16);
    assert(an.activeEdges == 16);
    assert(an.blockedEdges == 0);
    assert(an.components == 1);
    assert(an.cycles == 5);
    assert(an.bridges.size() == 2);
    assert(an.articulationPoints.size() == 2);
    assert(an.mstLength == 1280);
    assert(an.totalLength == 2260);
}

static void testBlockedEdgeAnalyticsAndRouting() {
    Graph g;
    g.loadDefault();
    int cant = g.idOf("Canteen");
    int mess = g.idOf("Mess");
    int mg = g.idOf("Main Gate");
    int ss = g.idOf("Sports Ground");

    // Block Canteen <-> Mess (170m), which breaks the original 480m shortest route
    assert(g.toggleBlock(cant, mess) == 1);

    AnalyticsResult an = computeAnalytics(g);
    assert(an.V == 12);
    assert(an.E == 16);             // legacy total paths preserved
    assert(an.blockedEdges == 1);
    assert(an.activeEdges == 15);
    assert(an.components == 1);
    assert(an.cycles == 15 - 12 + 1);  // cycles computed from activeEdges (4, not 5)

    RouteResult r = findRoutes(g, mg, ss);
    assert(r.reachable);
    // Shortest route avoids Canteen <-> Mess (170m) and takes 620m instead of 480m
    assert(r.distance == 620);
}

static void testStorageAndLegacyFormat() {
    const std::string tmpFile = "_tmp_legacy.txt";
    {
        std::ofstream out(tmpFile);
        out << "# Legacy 3-field locations\n"
            << "L|Gate|Gate\n"
            << "L|Cafe|Food\n"
            << "L|Hall|Academic\n"
            << "P|Gate|Cafe|50|0\n"
            << "P|Cafe|Hall|80|1\n";
    }
    Graph g;
    assert(loadGraph(g, tmpFile));
    assert(g.activeCount() == 3);
    assert(g.edgeCount() == 2);
    assert(g.blockedCount() == 1);
    for (int i = 0; i < g.size(); i++) {
        assert(g.hasCoords(i));
        assert(g.x(i) >= 0.0 && g.x(i) <= 1.0);
        assert(g.y(i) >= 0.0 && g.y(i) <= 1.0);
    }

    const std::string tmp5 = "_tmp_v5.txt";
    assert(saveGraph(g, tmp5));
    Graph g2;
    assert(loadGraph(g2, tmp5));
    assert(g2.activeCount() == 3);
    assert(g2.blockedCount() == 1);
    assert(toDotString(g2).find("style=dashed") != std::string::npos);

    std::remove(tmpFile.c_str());
    std::remove(tmp5.c_str());
}

int main() {
    testDataStructures();
    testStableIdsAndResolve();
    testDefaultCampusBaselineAlgorithms();
    testBlockedEdgeAnalyticsAndRouting();
    testStorageAndLegacyFormat();
    std::cout << "All core unit tests passed.\n";
    return 0;
}
