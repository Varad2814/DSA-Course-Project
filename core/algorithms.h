#ifndef CAMPUS_NAV_CORE_ALGORITHMS_H
#define CAMPUS_NAV_CORE_ALGORITHMS_H

#include "core/graph.h"
#include "core/types.h"

#include <string>
#include <vector>

namespace campus {

BfsResult runBfs(const Graph& g, int start);
DfsResult runDfs(const Graph& g, int start);

void dijkstra(const Graph& g,
              int start,
              std::vector<int>& dist,
              std::vector<int>& prev,
              std::vector<TraceStep>* trace = nullptr);

std::vector<int> buildPath(const std::vector<int>& prev, int s, int t);
std::vector<int> bfsPath(const Graph& g, int s, int t);
std::vector<int> dfsPath(const Graph& g, int s, int t);
int pathLength(const Graph& g, const std::vector<int>& path);

AllPairsResult computeAllPairs(const Graph& g);
RouteResult findRoutes(const Graph& g, int from, int to);
TripPlan planTrip(const Graph& g, int start, const std::vector<int>& stops, bool returnToStart);
NearestResult findNearest(const Graph& g, int from, const std::string& category);
AnalyticsResult computeAnalytics(const Graph& g);

}  // namespace campus

#endif  // CAMPUS_NAV_CORE_ALGORITHMS_H
