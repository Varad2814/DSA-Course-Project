#ifndef CAMPUS_NAV_CLI_RENDER_H
#define CAMPUS_NAV_CLI_RENDER_H

#include "core/graph.h"
#include "core/types.h"

#include <string>

namespace campus {
namespace cli {

namespace col {
constexpr const char* R   = "\033[0m";
constexpr const char* B   = "\033[1m";
constexpr const char* DIM = "\033[2m";
constexpr const char* RED = "\033[31m";
constexpr const char* GRN = "\033[32m";
constexpr const char* YEL = "\033[33m";
constexpr const char* BLU = "\033[34m";
constexpr const char* MAG = "\033[35m";
constexpr const char* CYN = "\033[36m";
}  // namespace col

extern bool gAnimate;

void initTerminal();
void pauseMs(int ms);

std::string readLine(const std::string& prompt);
int askInt(const std::string& prompt, int def = -1);
int pickLocation(const Graph& g, const std::string& prompt);
int resolveAndReport(const Graph& g, const std::string& input);

void heading(const std::string& title);
void banner();
void menu(const Graph& g);

void renderGraph(const Graph& g);
void renderMatrix(const Graph& g, const AllPairsResult& ap);
void renderBfs(const Graph& g, const BfsResult& res);
void renderDfs(const Graph& g, const DfsResult& res);
void renderRoute(const Graph& g, const RouteResult& res);
void renderTrip(const Graph& g, const TripPlan& plan);
void renderNearest(const Graph& g, const NearestResult& res);
void renderAnalytics(const Graph& g, const AnalyticsResult& res);

}  // namespace cli
}  // namespace campus

#endif  // CAMPUS_NAV_CLI_RENDER_H
