#ifndef CAMPUS_NAV_CORE_TYPES_H
#define CAMPUS_NAV_CORE_TYPES_H

#include <string>
#include <vector>

namespace campus {

constexpr int INF = 1000000000;
constexpr double WALK_M_PER_MIN = 80.0;  // ~4.8 km/h walking speed
constexpr long long MAX_SIMPLE_ROUTES = 200000;
constexpr int MAX_TRIP_STOPS = 12;

// Singly linked list edge node owned by Graph.
struct Edge {
    int to;
    int w;  // metres
    bool blocked;
    Edge* next;
};

enum class ResolveStatus {
    Ok,
    NotFound,
    Ambiguous,
    BadId
};

struct ResolveResult {
    int id = -1;
    ResolveStatus status = ResolveStatus::NotFound;
    std::vector<int> suggestions;
    std::string query;
};

struct TraceDistChange {
    int node = -1;
    int dist = INF;
    int parent = -1;
};

struct TraceStep {
    int node = -1;
    std::string action;
    int level = -1;
    std::vector<int> frontier;
    std::vector<int> distances;
    std::vector<TraceDistChange> distChanges;
};

struct BfsResult {
    int start = -1;
    std::vector<int> order;
    std::vector<int> level;
    std::vector<std::vector<int>> queueSnapshots;
    int unreachable = 0;
    std::vector<TraceStep> trace;
};

struct DfsResult {
    int start = -1;
    std::vector<int> recursiveOrder;
    std::vector<int> iterativeOrder;
    std::vector<int> depth;
    std::vector<int> parent;
    bool same = false;
    std::vector<TraceStep> trace;
};

struct Route {
    int distance = 0;
    std::vector<int> path;
};

struct TurnStep {
    int from = -1;
    int to = -1;
    int distance = 0;
};

struct RouteResult {
    int from = -1;
    int to = -1;
    bool sameLocation = false;
    bool reachable = false;
    int blockedCount = 0;
    std::vector<int> shortest;
    std::vector<int> fewestHops;
    std::vector<int> firstFoundDfs;
    int distance = INF;
    std::vector<Route> allRoutes;
    long long totalRoutes = 0;
    bool capped = false;
    std::vector<TurnStep> turnByTurn;
    std::vector<TraceStep> dijkstraTrace;
};

struct TripPlan {
    int start = -1;
    bool returnToStart = false;
    std::vector<int> visitOrder;
    std::vector<std::vector<int>> legs;
    std::vector<int> legDistances;
    int total = 0;
    int naive = 0;
    int saved = 0;
    int savedPercent = 0;
    std::string error;
};

struct NearestHit {
    int id = -1;
    int distance = 0;
    std::vector<int> path;
};

struct NearestResult {
    int from = -1;
    std::string category;
    std::vector<NearestHit> hits;
    std::vector<std::string> knownCategories;
};

struct EdgeInfo {
    int u = -1;
    int v = -1;
    int w = 0;
};

struct AnalyticsResult {
    int V = 0;
    int E = 0;             // Legacy total paths (including blocked) for baseline parity
    int activeEdges = 0;   // Unblocked paths: E - blockedEdges
    int blockedEdges = 0;
    double density = 0.0;
    double avgDegree = 0.0;
    int hubId = -1;
    int hubDegree = 0;
    int components = 0;
    std::vector<std::vector<int>> componentGroups;
    int cycles = 0;        // Computed on unblocked edges: activeEdges - V + components
    std::vector<EdgeInfo> bridges;
    std::vector<int> articulationPoints;
    std::vector<EdgeInfo> mstEdges;
    int mstLength = 0;
    int totalLength = 0;   // Total metres of unblocked edges
};

struct AllPairsResult {
    std::vector<int> ids;
    // Direct matrix encoding: -1 = no direct path, -2 = blocked path, >= 0 = weight
    std::vector<std::vector<int>> direct;
    std::vector<std::vector<int>> dist;
};

}  // namespace campus

#endif  // CAMPUS_NAV_CORE_TYPES_H
