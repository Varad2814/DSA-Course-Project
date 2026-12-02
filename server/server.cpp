#include "core/algorithms.h"
#include "core/graph.h"
#include "core/storage.h"
#include "core/types.h"
#include "core/util.h"

#include <httplib.h>
#include <json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;
using namespace campus;

httplib::Server* gServerPtr = nullptr;

void handleSignal(int) {
    if (gServerPtr) gServerPtr->stop();
}

void sendJson(httplib::Response& res, int status, const json& body) {
    res.status = status;
    res.set_content(body.dump(), "application/json; charset=utf-8");
}

void sendError(httplib::Response& res, int status, const std::string& msg) {
    sendJson(res, status, json{{"error", msg}});
}

bool parseIntStrict(const std::string& s, int& out) {
    if (s.empty()) return false;
    std::size_t idx = 0;
    try {
        long long v = std::stoll(s, &idx, 10);
        if (idx != s.size()) return false;
        if (v < -2147483648LL || v > 2147483647LL) return false;
        out = static_cast<int>(v);
        return true;
    } catch (...) {
        return false;
    }
}

bool isSafeFilename(const std::string& name) {
    if (name.empty() || name.size() > 128) return false;
    if (name == "." || name == "..") return false;
    if (name.find("..") != std::string::npos) return false;
    for (unsigned char c : name) {
        bool ok = std::isalnum(c) != 0 || c == '.' || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

json locationToJson(const Graph& g, int id) {
    return json{
        {"id", id},
        {"name", g.nm(id)},
        {"kind", g.kd(id)},
        {"x", g.x(id)},
        {"y", g.y(id)},
    };
}

json graphToJson(const Graph& g) {
    json locs = json::array();
    json paths = json::array();
    for (int i = 0; i < g.size(); i++) {
        if (g.isAlive(i)) locs.push_back(locationToJson(g, i));
    }
    for (int u = 0; u < g.size(); u++) {
        if (!g.isAlive(u)) continue;
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (u < e->to) {
                paths.push_back(json{
                    {"a", u},
                    {"b", e->to},
                    {"w", e->w},
                    {"blocked", e->blocked},
                });
            }
        }
    }
    return json{
        {"locations", locs},
        {"paths", paths},
        {"stats",
         {
             {"locations", g.activeCount()},
             {"paths", g.edgeCount()},
             {"blocked", g.blockedCount()},
         }},
    };
}

json traceToJson(const std::vector<TraceStep>& trace) {
    json arr = json::array();
    for (const auto& step : trace) {
        json item{
            {"node", step.node},
            {"action", step.action},
            {"level", step.level},
            {"frontier", step.frontier},
        };
        if (!step.distances.empty()) {
            json distArr = json::array();
            for (int d : step.distances) {
                if (d >= INF) {
                    distArr.push_back(nullptr);
                } else {
                    distArr.push_back(d);
                }
            }
            item["distances"] = distArr;
        }
        if (!step.distChanges.empty()) {
            json changes = json::array();
            for (const auto& ch : step.distChanges) {
                changes.push_back(json{
                    {"node", ch.node},
                    {"dist", ch.dist},
                    {"parent", ch.parent},
                });
            }
            item["distChanges"] = changes;
        }
        arr.push_back(std::move(item));
    }
    return arr;
}

std::string resolveStatusStr(ResolveStatus st) {
    switch (st) {
        case ResolveStatus::Ok:
            return "Ok";
        case ResolveStatus::NotFound:
            return "NotFound";
        case ResolveStatus::Ambiguous:
            return "Ambiguous";
        case ResolveStatus::BadId:
            return "BadId";
    }
    return "NotFound";
}

bool parseJsonBody(const httplib::Request& req, json& out, httplib::Response& res) {
    if (req.body.empty()) {
        sendError(res, 400, "Request body is required.");
        return false;
    }
    try {
        out = json::parse(req.body);
        if (!out.is_object()) {
            sendError(res, 400, "JSON body must be an object.");
            return false;
        }
        return true;
    } catch (const json::exception&) {
        sendError(res, 400, "Malformed JSON body.");
        return false;
    }
}

std::string findWebDir() {
    if (fs::exists("web/index.html")) return "./web";
    if (fs::exists("../web/index.html")) return "../web";
    return "./web";
}

}  // namespace

int main() {
    Graph g;
    g.loadDefault();
    std::mutex mtx;

    httplib::Server svr;
    gServerPtr = &svr;
    std::signal(SIGINT, handleSignal);
    std::signal(SIGTERM, handleSignal);

    std::string webDir = findWebDir();
    if (!svr.set_mount_point("/", webDir)) {
        std::cerr << "Warning: could not mount web directory: " << webDir << "\n";
    }

    svr.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
        try {
            if (ep) std::rethrow_exception(ep);
        } catch (const std::exception& e) {
            sendError(res, 500, std::string("Internal error: ") + e.what());
            return;
        } catch (...) {
        }
        sendError(res, 500, "Unknown internal error.");
    });

    // GET /api/graph
    svr.Get("/api/graph", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mtx);
        sendJson(res, 200, graphToJson(g));
    });

    // POST /api/location
    svr.Post("/api/location", [&](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;
        if (!body.contains("name") || !body["name"].is_string()) {
            sendError(res, 400, "Field 'name' must be a non-empty string.");
            return;
        }
        std::string name = trim(body["name"].get<std::string>());
        if (name.empty()) {
            sendError(res, 400, "Location name cannot be empty.");
            return;
        }
        std::string kind = "General";
        if (body.contains("kind") && !body["kind"].is_null()) {
            if (!body["kind"].is_string()) {
                sendError(res, 400, "Field 'kind' must be a string.");
                return;
            }
            kind = body["kind"].get<std::string>();
        }

        double x = -1.0;
        double y = -1.0;
        bool hasX = body.contains("x") && !body["x"].is_null();
        bool hasY = body.contains("y") && !body["y"].is_null();
        if (hasX != hasY) {
            sendError(res, 400, "Provide both 'x' and 'y', or omit both.");
            return;
        }
        if (hasX && hasY) {
            if (!body["x"].is_number() || !body["y"].is_number()) {
                sendError(res, 400, "Fields 'x' and 'y' must be numbers.");
                return;
            }
            x = body["x"].get<double>();
            y = body["y"].get<double>();
            if (!std::isfinite(x) || !std::isfinite(y) || x < 0.0 || x > 1.0 || y < 0.0 || y > 1.0) {
                sendError(res, 400, "Coordinates 'x' and 'y' must be within [0, 1].");
                return;
            }
        }

        std::lock_guard<std::mutex> lock(mtx);
        if (g.idOf(name) >= 0) {
            sendError(res, 409, "A location with that name already exists.");
            return;
        }
        int id = g.addLocation(name, kind, x, y);
        if (id < 0) {
            sendError(res, 400, "Could not add location.");
            return;
        }
        if (!hasX) g.autoLayout(true);
        sendJson(res, 201, json{{"location", locationToJson(g, id)}});
    });

    // PATCH /api/location/:id
    svr.Patch(R"(/api/location/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
        int id = -1;
        if (!parseIntStrict(req.matches[1], id)) {
            sendError(res, 400, "Invalid location id.");
            return;
        }
        json body;
        if (!parseJsonBody(req, body, res)) return;

        bool hasName = body.contains("name");
        bool hasKind = body.contains("kind");
        bool hasX = body.contains("x");
        bool hasY = body.contains("y");
        if (!hasName && !hasKind && !hasX && !hasY) {
            sendError(res, 400, "Provide at least one of 'name', 'kind', 'x', or 'y'.");
            return;
        }

        std::string newName;
        std::string newKind;
        double newX = 0.0;
        double newY = 0.0;

        if (hasName) {
            if (!body["name"].is_string()) {
                sendError(res, 400, "Field 'name' must be a string.");
                return;
            }
            newName = trim(body["name"].get<std::string>());
            if (newName.empty()) {
                sendError(res, 400, "Location name cannot be empty.");
                return;
            }
        }
        if (hasKind) {
            if (!body["kind"].is_string()) {
                sendError(res, 400, "Field 'kind' must be a string.");
                return;
            }
            newKind = body["kind"].get<std::string>();
        }
        if (hasX) {
            if (!body["x"].is_number()) {
                sendError(res, 400, "Field 'x' must be a number.");
                return;
            }
            newX = body["x"].get<double>();
            if (!std::isfinite(newX) || newX < 0.0 || newX > 1.0) {
                sendError(res, 400, "Coordinate 'x' must be within [0, 1].");
                return;
            }
        }
        if (hasY) {
            if (!body["y"].is_number()) {
                sendError(res, 400, "Field 'y' must be a number.");
                return;
            }
            newY = body["y"].get<double>();
            if (!std::isfinite(newY) || newY < 0.0 || newY > 1.0) {
                sendError(res, 400, "Coordinate 'y' must be within [0, 1].");
                return;
            }
        }

        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(id)) {
            sendError(res, 404, "Location not found.");
            return;
        }
        if (hasName) {
            int existing = g.idOf(newName);
            if (existing >= 0 && existing != id) {
                sendError(res, 409, "Another location with that name already exists.");
                return;
            }
        }
        bool ok = g.updateLocation(id,
                                   hasName ? &newName : nullptr,
                                   hasKind ? &newKind : nullptr,
                                   hasX ? &newX : nullptr,
                                   hasY ? &newY : nullptr);
        if (!ok) {
            sendError(res, 400, "Could not update location.");
            return;
        }
        sendJson(res, 200, json{{"location", locationToJson(g, id)}});
    });

    // DELETE /api/location/:id
    svr.Delete(R"(/api/location/(\d+))", [&](const httplib::Request& req, httplib::Response& res) {
        int id = -1;
        if (!parseIntStrict(req.matches[1], id)) {
            sendError(res, 400, "Invalid location id.");
            return;
        }
        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(id)) {
            sendError(res, 404, "Location not found.");
            return;
        }
        g.removeLocation(id);
        sendJson(res, 200, json{{"ok", true}, {"id", id}});
    });

    // POST /api/path
    svr.Post("/api/path", [&](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;
        if (!body.contains("a") || !body["a"].is_number_integer() ||
            !body.contains("b") || !body["b"].is_number_integer() ||
            !body.contains("w") || !body["w"].is_number_integer()) {
            sendError(res, 400, "Fields 'a', 'b', and 'w' must be integers.");
            return;
        }
        int a = body["a"].get<int>();
        int b = body["b"].get<int>();
        int w = body["w"].get<int>();
        if (a == b) {
            sendError(res, 400, "Endpoints 'a' and 'b' must be different locations.");
            return;
        }
        if (w <= 0) {
            sendError(res, 400, "Weight 'w' must be a positive integer.");
            return;
        }

        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(a) || !g.isAlive(b)) {
            sendError(res, 404, "One or both locations do not exist.");
            return;
        }
        if (!g.addPath(a, b, w)) {
            sendError(res, 400, "Failed to add or update path.");
            return;
        }
        sendJson(res, 200, json{
            {"path",
             {
                 {"a", a},
                 {"b", b},
                 {"w", w},
                 {"blocked", g.isBlocked(a, b)},
             }},
        });
    });

    // DELETE /api/path
    svr.Delete("/api/path", [&](const httplib::Request& req, httplib::Response& res) {
        int a = -1;
        int b = -1;
        if (!req.body.empty()) {
            json body;
            if (!parseJsonBody(req, body, res)) return;
            if (!body.contains("a") || !body["a"].is_number_integer() ||
                !body.contains("b") || !body["b"].is_number_integer()) {
                sendError(res, 400, "Fields 'a' and 'b' must be integers.");
                return;
            }
            a = body["a"].get<int>();
            b = body["b"].get<int>();
        } else if (req.has_param("a") && req.has_param("b")) {
            if (!parseIntStrict(req.get_param_value("a"), a) ||
                !parseIntStrict(req.get_param_value("b"), b)) {
                sendError(res, 400, "Query params 'a' and 'b' must be integers.");
                return;
            }
        } else {
            sendError(res, 400, "Provide JSON body {a, b} or query params ?a=..&b=..");
            return;
        }

        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(a) || !g.isAlive(b)) {
            sendError(res, 404, "One or both locations do not exist.");
            return;
        }
        if (!g.removePath(a, b)) {
            sendError(res, 404, "No direct path exists between these locations.");
            return;
        }
        sendJson(res, 200, json{{"ok", true}, {"a", a}, {"b", b}});
    });

    // POST /api/path/block
    svr.Post("/api/path/block", [&](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;
        if (!body.contains("a") || !body["a"].is_number_integer() ||
            !body.contains("b") || !body["b"].is_number_integer()) {
            sendError(res, 400, "Fields 'a' and 'b' must be integers.");
            return;
        }
        int a = body["a"].get<int>();
        int b = body["b"].get<int>();

        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(a) || !g.isAlive(b)) {
            sendError(res, 404, "One or both locations do not exist.");
            return;
        }
        int r = g.toggleBlock(a, b);
        if (r < 0) {
            sendError(res, 404, "No direct path exists between these locations.");
            return;
        }
        sendJson(res, 200, json{{"a", a}, {"b", b}, {"blocked", r == 1}});
    });

    // GET /api/bfs?start=ID
    svr.Get("/api/bfs", [&](const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("start")) {
            sendError(res, 400, "Query parameter 'start' is required.");
            return;
        }
        int start = -1;
        if (!parseIntStrict(req.get_param_value("start"), start)) {
            sendError(res, 400, "Query parameter 'start' must be an integer.");
            return;
        }
        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(start)) {
            sendError(res, 404, "Start location not found.");
            return;
        }
        BfsResult b = runBfs(g, start);
        sendJson(res, 200, json{
            {"start", b.start},
            {"order", b.order},
            {"level", b.level},
            {"queueSnapshots", b.queueSnapshots},
            {"unreachable", b.unreachable},
            {"trace", traceToJson(b.trace)},
        });
    });

    // GET /api/dfs?start=ID
    svr.Get("/api/dfs", [&](const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("start")) {
            sendError(res, 400, "Query parameter 'start' is required.");
            return;
        }
        int start = -1;
        if (!parseIntStrict(req.get_param_value("start"), start)) {
            sendError(res, 400, "Query parameter 'start' must be an integer.");
            return;
        }
        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(start)) {
            sendError(res, 404, "Start location not found.");
            return;
        }
        DfsResult d = runDfs(g, start);
        sendJson(res, 200, json{
            {"start", d.start},
            {"recursiveOrder", d.recursiveOrder},
            {"iterativeOrder", d.iterativeOrder},
            {"depth", d.depth},
            {"parent", d.parent},
            {"same", d.same},
            {"trace", traceToJson(d.trace)},
        });
    });

    // GET /api/route?from=ID&to=ID
    svr.Get("/api/route", [&](const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("from") || !req.has_param("to")) {
            sendError(res, 400, "Query parameters 'from' and 'to' are required.");
            return;
        }
        int from = -1;
        int to = -1;
        if (!parseIntStrict(req.get_param_value("from"), from) ||
            !parseIntStrict(req.get_param_value("to"), to)) {
            sendError(res, 400, "Query parameters 'from' and 'to' must be integers.");
            return;
        }
        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(from) || !g.isAlive(to)) {
            sendError(res, 404, "One or both locations do not exist.");
            return;
        }
        RouteResult r = findRoutes(g, from, to);

        json topRoutes = json::array();
        const std::size_t maxReturn = 20;
        for (std::size_t i = 0; i < r.allRoutes.size() && i < maxReturn; i++) {
            topRoutes.push_back(json{
                {"distance", r.allRoutes[i].distance},
                {"eta", eta(r.allRoutes[i].distance)},
                {"path", r.allRoutes[i].path},
            });
        }

        json turns = json::array();
        for (const auto& t : r.turnByTurn) {
            turns.push_back(json{
                {"from", t.from},
                {"to", t.to},
                {"distance", t.distance},
            });
        }

        int fewestDist = r.fewestHops.empty() ? 0 : pathLength(g, r.fewestHops);
        int dfsDist = r.firstFoundDfs.empty() ? 0 : pathLength(g, r.firstFoundDfs);

        sendJson(res, 200, json{
            {"from", r.from},
            {"to", r.to},
            {"sameLocation", r.sameLocation},
            {"reachable", r.reachable},
            {"blockedCount", r.blockedCount},
            {"distance", r.reachable ? json(r.distance) : json(nullptr)},
            {"eta", r.reachable ? json(eta(r.distance)) : json(nullptr)},
            {"shortest", r.shortest},
            {"fewestHops", r.fewestHops},
            {"fewestHopsDistance", r.fewestHops.empty() ? json(nullptr) : json(fewestDist)},
            {"fewestHopsEta", r.fewestHops.empty() ? json(nullptr) : json(eta(fewestDist))},
            {"firstFoundDfs", r.firstFoundDfs},
            {"firstFoundDfsDistance", r.firstFoundDfs.empty() ? json(nullptr) : json(dfsDist)},
            {"firstFoundDfsEta", r.firstFoundDfs.empty() ? json(nullptr) : json(eta(dfsDist))},
            {"allRoutes", topRoutes},
            {"totalRoutes", r.totalRoutes},
            {"capped", r.capped},
            {"turnByTurn", turns},
            {"trace", traceToJson(r.dijkstraTrace)},
        });
    });

    // POST /api/trip
    svr.Post("/api/trip", [&](const httplib::Request& req, httplib::Response& res) {
        json body;
        if (!parseJsonBody(req, body, res)) return;
        if (!body.contains("start") || !body["start"].is_number_integer()) {
            sendError(res, 400, "Field 'start' must be an integer.");
            return;
        }
        if (!body.contains("stops") || !body["stops"].is_array()) {
            sendError(res, 400, "Field 'stops' must be an array of location ids.");
            return;
        }
        bool returnToStart = false;
        if (body.contains("returnToStart") && !body["returnToStart"].is_null()) {
            if (!body["returnToStart"].is_boolean()) {
                sendError(res, 400, "Field 'returnToStart' must be a boolean.");
                return;
            }
            returnToStart = body["returnToStart"].get<bool>();
        }

        int start = body["start"].get<int>();
        std::vector<int> stops;
        for (const auto& item : body["stops"]) {
            if (!item.is_number_integer()) {
                sendError(res, 400, "Every entry in 'stops' must be an integer id.");
                return;
            }
            stops.push_back(item.get<int>());
        }

        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(start)) {
            sendError(res, 404, "Start location not found.");
            return;
        }
        for (int sid : stops) {
            if (!g.isAlive(sid)) {
                sendError(res, 404, "Stop location id " + std::to_string(sid) + " not found.");
                return;
            }
        }

        TripPlan plan = planTrip(g, start, stops, returnToStart);
        if (!plan.error.empty()) {
            sendError(res, 400, plan.error);
            return;
        }

        json legs = json::array();
        for (std::size_t i = 0; i < plan.legs.size(); i++) {
            const auto& leg = plan.legs[i];
            legs.push_back(json{
                {"from", leg.empty() ? -1 : leg.front()},
                {"to", leg.empty() ? -1 : leg.back()},
                {"distance", plan.legDistances[i]},
                {"path", leg},
            });
        }

        sendJson(res, 200, json{
            {"start", plan.start},
            {"returnToStart", plan.returnToStart},
            {"visitOrder", plan.visitOrder},
            {"legs", legs},
            {"total", plan.total},
            {"eta", eta(plan.total)},
            {"naive", plan.naive},
            {"saved", plan.saved},
            {"savedPercent", plan.savedPercent},
        });
    });

    // GET /api/nearest?from=ID&category=X
    svr.Get("/api/nearest", [&](const httplib::Request& req, httplib::Response& res) {
        if (!req.has_param("from") || !req.has_param("category")) {
            sendError(res, 400, "Query parameters 'from' and 'category' are required.");
            return;
        }
        int from = -1;
        if (!parseIntStrict(req.get_param_value("from"), from)) {
            sendError(res, 400, "Query parameter 'from' must be an integer.");
            return;
        }
        std::string category = trim(req.get_param_value("category"));
        if (category.empty()) {
            sendError(res, 400, "Query parameter 'category' cannot be empty.");
            return;
        }

        std::lock_guard<std::mutex> lock(mtx);
        if (!g.isAlive(from)) {
            sendError(res, 404, "Origin location not found.");
            return;
        }
        NearestResult nr = findNearest(g, from, category);
        json hits = json::array();
        for (const auto& h : nr.hits) {
            hits.push_back(json{
                {"id", h.id},
                {"name", g.nm(h.id)},
                {"kind", g.kd(h.id)},
                {"distance", h.distance},
                {"eta", eta(h.distance)},
                {"path", h.path},
            });
        }
        sendJson(res, 200, json{
            {"from", nr.from},
            {"category", nr.category},
            {"hits", hits},
            {"knownCategories", nr.knownCategories},
        });
    });

    // GET /api/analytics
    svr.Get("/api/analytics", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mtx);
        AnalyticsResult a = computeAnalytics(g);
        json bridges = json::array();
        for (const auto& b : a.bridges) {
            bridges.push_back(json{{"u", b.u}, {"v", b.v}, {"w", b.w}});
        }
        json mst = json::array();
        for (const auto& e : a.mstEdges) {
            mst.push_back(json{{"u", e.u}, {"v", e.v}, {"w", e.w}});
        }
        sendJson(res, 200, json{
            {"V", a.V},
            {"E", a.E},
            {"activeEdges", a.activeEdges},
            {"blockedEdges", a.blockedEdges},
            {"density", a.density},
            {"avgDegree", a.avgDegree},
            {"hubId", a.hubId >= 0 ? json(a.hubId) : json(nullptr)},
            {"hubName", a.hubId >= 0 ? json(g.nm(a.hubId)) : json(nullptr)},
            {"hubDegree", a.hubDegree},
            {"components", a.components},
            {"componentGroups", a.componentGroups},
            {"cycles", a.cycles},
            {"bridges", bridges},
            {"articulationPoints", a.articulationPoints},
            {"mstEdges", mst},
            {"mstLength", a.mstLength},
            {"totalLength", a.totalLength},
        });
    });

    // GET /api/allpairs
    svr.Get("/api/allpairs", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mtx);
        AllPairsResult ap = computeAllPairs(g);
        json names = json::array();
        for (int id : ap.ids) names.push_back(g.nm(id));
        json dists = json::array();
        for (const auto& row : ap.dist) {
            json r = json::array();
            for (int v : row) {
                if (v >= INF)
                    r.push_back(nullptr);
                else
                    r.push_back(v);
            }
            dists.push_back(std::move(r));
        }
        sendJson(res, 200, json{
            {"ids", ap.ids},
            {"names", names},
            {"direct", ap.direct},
            {"dist", dists},
        });
    });

    // POST /api/save
    svr.Post("/api/save", [&](const httplib::Request& req, httplib::Response& res) {
        std::string file = "campus.txt";
        if (!req.body.empty()) {
            json body;
            if (!parseJsonBody(req, body, res)) return;
            if (body.contains("file") && !body["file"].is_null()) {
                if (!body["file"].is_string()) {
                    sendError(res, 400, "Field 'file' must be a string.");
                    return;
                }
                std::string raw = trim(body["file"].get<std::string>());
                if (!raw.empty()) file = raw;
            }
        }
        if (!isSafeFilename(file)) {
            sendError(res, 400, "Invalid filename. Use only [A-Za-z0-9._-] with no paths or '..'.");
            return;
        }
        std::error_code ec;
        fs::create_directories("data", ec);
        if (ec) {
            sendError(res, 500, "Could not create data/ directory.");
            return;
        }
        std::string fullPath = "data/" + file;
        std::lock_guard<std::mutex> lock(mtx);
        if (!saveGraph(g, fullPath)) {
            sendError(res, 500, "Could not write file.");
            return;
        }
        sendJson(res, 200, json{{"ok", true}, {"file", file}, {"path", fullPath}});
    });

    // POST /api/load
    svr.Post("/api/load", [&](const httplib::Request& req, httplib::Response& res) {
        std::string file = "campus.txt";
        if (!req.body.empty()) {
            json body;
            if (!parseJsonBody(req, body, res)) return;
            if (body.contains("file") && !body["file"].is_null()) {
                if (!body["file"].is_string()) {
                    sendError(res, 400, "Field 'file' must be a string.");
                    return;
                }
                std::string raw = trim(body["file"].get<std::string>());
                if (!raw.empty()) file = raw;
            }
        }
        if (!isSafeFilename(file)) {
            sendError(res, 400, "Invalid filename. Use only [A-Za-z0-9._-] with no paths or '..'.");
            return;
        }
        std::string fullPath = "data/" + file;
        std::lock_guard<std::mutex> lock(mtx);
        if (!loadGraph(g, fullPath)) {
            sendError(res, 404, "File not found in data/.");
            return;
        }
        sendJson(res, 200, json{{"ok", true}, {"file", file}, {"graph", graphToJson(g)}});
    });

    // GET /api/export/dot
    svr.Get("/api/export/dot", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mtx);
        res.status = 200;
        res.set_content(toDotString(g), "text/plain; charset=utf-8");
    });

    // POST /api/reset
    svr.Post("/api/reset", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(mtx);
        g.loadDefault();
        sendJson(res, 200, json{{"ok", true}, {"graph", graphToJson(g)}});
    });

    // GET /api/resolve?q=text
    svr.Get("/api/resolve", [&](const httplib::Request& req, httplib::Response& res) {
        std::string q = req.has_param("q") ? req.get_param_value("q") : "";
        std::lock_guard<std::mutex> lock(mtx);
        ResolveResult r = g.resolve(q);
        json suggestions = json::array();
        for (int sid : r.suggestions) {
            if (g.isAlive(sid)) suggestions.push_back(locationToJson(g, sid));
        }
        sendJson(res, 200, json{
            {"query", r.query},
            {"id", r.id},
            {"status", resolveStatusStr(r.status)},
            {"suggestions", suggestions},
        });
    });

    std::cout << "Campus Navigator HTTP server listening on http://127.0.0.1:8080\n";
    std::cout << "Serving static files from: " << webDir << "\n";
    if (!svr.listen("127.0.0.1", 8080)) {
        std::cerr << "Failed to bind 127.0.0.1:8080\n";
        return 1;
    }
    return 0;
}
