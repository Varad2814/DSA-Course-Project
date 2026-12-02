#include "core/algorithms.h"
#include "core/dsu.h"
#include "core/minheap.h"
#include "core/util.h"

#include <algorithm>
#include <functional>
#include <queue>
#include <stack>

namespace campus {

namespace {

std::vector<int> snapshotQueue(std::queue<int> q) {
    std::vector<int> out;
    out.reserve(q.size());
    while (!q.empty()) {
        out.push_back(q.front());
        q.pop();
    }
    return out;
}

std::vector<int> snapshotHeapNodes(const MinHeap& h, const std::vector<int>& dist) {
    std::vector<int> nodes;
    for (const auto& item : h.raw()) {
        if (item.first == dist[item.second] &&
            std::find(nodes.begin(), nodes.end(), item.second) == nodes.end()) {
            nodes.push_back(item.second);
        }
    }
    return nodes;
}

}  // namespace

BfsResult runBfs(const Graph& g, int start) {
    BfsResult res;
    res.start = start;
    if (!g.isAlive(start)) return res;

    int n = g.size();
    res.level.assign(n, -1);
    std::queue<int> q;
    res.level[start] = 0;
    q.push(start);

    while (!q.empty()) {
        int u = q.front();
        q.pop();
        res.order.push_back(u);
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (!e->blocked && res.level[e->to] < 0) {
                res.level[e->to] = res.level[u] + 1;
                q.push(e->to);
            }
        }
        std::vector<int> snap = snapshotQueue(q);
        res.queueSnapshots.push_back(snap);

        TraceStep step;
        step.node = u;
        step.action = "visit";
        step.level = res.level[u];
        step.frontier = snap;
        res.trace.push_back(std::move(step));
    }

    int unreach = 0;
    for (int i = 0; i < n; i++) {
        if (g.isAlive(i) && res.level[i] < 0) unreach++;
    }
    res.unreachable = unreach;
    return res;
}

DfsResult runDfs(const Graph& g, int start) {
    DfsResult res;
    res.start = start;
    if (!g.isAlive(start)) return res;

    int n = g.size();
    std::vector<char> vis(n, 0);
    res.depth.assign(n, -1);
    res.parent.assign(n, -1);
    std::vector<int> callStack;

    std::function<void(int, int, int)> go = [&](int u, int d, int p) {
        vis[u] = 1;
        res.depth[u] = d;
        res.parent[u] = p;
        res.recursiveOrder.push_back(u);
        callStack.push_back(u);

        TraceStep step;
        step.node = u;
        step.action = "visit";
        step.level = d;
        step.frontier = callStack;
        res.trace.push_back(std::move(step));

        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (!e->blocked && !vis[e->to]) {
                go(e->to, d + 1, u);
            }
        }
        callStack.pop_back();
    };
    go(start, 0, -1);

    // Iterative version with an explicit stack matching recursive traversal order
    std::vector<char> v2(n, 0);
    std::stack<int> st;
    st.push(start);
    while (!st.empty()) {
        int u = st.top();
        st.pop();
        if (v2[u]) continue;
        v2[u] = 1;
        res.iterativeOrder.push_back(u);
        std::vector<int> nb;
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (!e->blocked && !v2[e->to]) nb.push_back(e->to);
        }
        for (int i = static_cast<int>(nb.size()) - 1; i >= 0; i--) st.push(nb[i]);
    }

    res.same = (res.recursiveOrder == res.iterativeOrder);
    return res;
}

void dijkstra(const Graph& g,
              int start,
              std::vector<int>& dist,
              std::vector<int>& prev,
              std::vector<TraceStep>* trace) {
    int n = g.size();
    dist.assign(n, INF);
    prev.assign(n, -1);
    if (!g.isAlive(start)) return;

    MinHeap h;
    dist[start] = 0;
    h.push({0, start});
    while (!h.empty()) {
        std::pair<int, int> top = h.pop();
        int du = top.first;
        int u = top.second;
        if (du > dist[u]) continue;

        std::vector<TraceDistChange> changes;
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (e->blocked) continue;
            if (du + e->w < dist[e->to]) {
                dist[e->to] = du + e->w;
                prev[e->to] = u;
                h.push({dist[e->to], e->to});
                if (trace != nullptr) {
                    changes.push_back({e->to, dist[e->to], u});
                }
            }
        }

        if (trace != nullptr) {
            TraceStep step;
            step.node = u;
            step.action = "visit";
            step.level = du;
            step.frontier = snapshotHeapNodes(h, dist);
            step.distances = dist;
            step.distChanges = std::move(changes);
            trace->push_back(std::move(step));
        }
    }
}

std::vector<int> buildPath(const std::vector<int>& prev, int s, int t) {
    if (s < 0 || t < 0 || t >= static_cast<int>(prev.size())) return {};
    std::vector<int> path;
    for (int v = t; v != -1; v = prev[v]) path.push_back(v);
    std::reverse(path.begin(), path.end());
    if (path.empty() || path[0] != s) return {};
    return path;
}

std::vector<int> bfsPath(const Graph& g, int s, int t) {
    if (!g.isAlive(s) || !g.isAlive(t)) return {};
    int n = g.size();
    std::vector<int> prev(n, -1);
    std::vector<char> vis(n, 0);
    std::queue<int> q;
    q.push(s);
    vis[s] = 1;
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (!e->blocked && !vis[e->to]) {
                vis[e->to] = 1;
                prev[e->to] = u;
                q.push(e->to);
            }
        }
    }
    return buildPath(prev, s, t);
}

std::vector<int> dfsPath(const Graph& g, int s, int t) {
    if (!g.isAlive(s) || !g.isAlive(t)) return {};
    int n = g.size();
    std::vector<char> vis(n, 0);
    std::vector<int> cur;
    std::vector<int> found;
    std::function<bool(int)> go = [&](int u) {
        vis[u] = 1;
        cur.push_back(u);
        if (u == t) {
            found = cur;
            return true;
        }
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (!e->blocked && !vis[e->to] && go(e->to)) return true;
        }
        cur.pop_back();
        return false;
    };
    go(s);
    return found;
}

int pathLength(const Graph& g, const std::vector<int>& path) {
    int total = 0;
    for (std::size_t i = 0; i + 1 < path.size(); i++) {
        total += g.weight(path[i], path[i + 1]);
    }
    return total;
}

AllPairsResult computeAllPairs(const Graph& g) {
    AllPairsResult res;
    for (int i = 0; i < g.size(); i++) {
        if (g.isAlive(i)) res.ids.push_back(i);
    }
    int n = static_cast<int>(res.ids.size());
    if (n == 0) return res;

    res.direct.assign(n, std::vector<int>(n, -1));
    res.dist.assign(n, std::vector<int>(n, INF));
    for (int a = 0; a < n; a++) {
        res.direct[a][a] = 0;
        res.dist[a][a] = 0;
        for (int b = 0; b < n; b++) {
            if (a == b) continue;
            const Edge* e = g.findEdge(res.ids[a], res.ids[b]);
            if (!e) {
                res.direct[a][b] = -1;
            } else if (e->blocked) {
                res.direct[a][b] = -2;
            } else {
                res.direct[a][b] = e->w;
                res.dist[a][b] = e->w;
            }
        }
    }

    // Floyd-Warshall on non-blocked edges
    for (int k = 0; k < n; k++) {
        for (int i = 0; i < n; i++) {
            for (int j = 0; j < n; j++) {
                if (res.dist[i][k] < INF && res.dist[k][j] < INF &&
                    res.dist[i][k] + res.dist[k][j] < res.dist[i][j]) {
                    res.dist[i][j] = res.dist[i][k] + res.dist[k][j];
                }
            }
        }
    }
    return res;
}

RouteResult findRoutes(const Graph& g, int from, int to) {
    RouteResult res;
    res.from = from;
    res.to = to;
    res.blockedCount = g.blockedCount();
    if (!g.isAlive(from) || !g.isAlive(to)) return res;

    if (from == to) {
        res.sameLocation = true;
        res.reachable = true;
        res.distance = 0;
        return res;
    }

    std::vector<int> d;
    std::vector<int> p;
    dijkstra(g, from, d, p, &res.dijkstraTrace);
    if (d[to] >= INF) {
        res.reachable = false;
        return res;
    }

    res.reachable = true;
    res.distance = d[to];
    res.shortest = buildPath(p, from, to);
    res.fewestHops = bfsPath(g, from, to);
    res.firstFoundDfs = dfsPath(g, from, to);

    // Enumerate simple routes via backtracking (capped at MAX_SIMPLE_ROUTES)
    int n = g.size();
    std::vector<Route> all;
    std::vector<int> cur{from};
    std::vector<char> vis(n, 0);
    vis[from] = 1;
    long long cnt = 0;
    bool hitCap = false;

    std::function<void(int, int)> go = [&](int u, int distAcc) {
        if (cnt > MAX_SIMPLE_ROUTES) {
            hitCap = true;
            return;
        }
        if (u == to) {
            all.push_back({distAcc, cur});
            cnt++;
            return;
        }
        for (const Edge* e = g.edges(u); e; e = e->next) {
            if (!e->blocked && !vis[e->to]) {
                vis[e->to] = 1;
                cur.push_back(e->to);
                go(e->to, distAcc + e->w);
                cur.pop_back();
                vis[e->to] = 0;
            }
        }
    };
    go(from, 0);

    std::sort(all.begin(), all.end(), [](const Route& a, const Route& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.path.size() < b.path.size();
    });

    res.totalRoutes = static_cast<long long>(all.size());
    res.capped = hitCap;
    res.allRoutes = std::move(all);

    for (std::size_t i = 0; i + 1 < res.shortest.size(); i++) {
        int u = res.shortest[i];
        int v = res.shortest[i + 1];
        res.turnByTurn.push_back({u, v, g.weight(u, v)});
    }
    return res;
}

TripPlan planTrip(const Graph& g, int start, const std::vector<int>& stopsIn, bool returnToStart) {
    TripPlan plan;
    plan.start = start;
    plan.returnToStart = returnToStart;
    if (!g.isAlive(start)) {
        plan.error = "Invalid start location.";
        return plan;
    }

    std::vector<int> st;
    for (int s : stopsIn) {
        if (g.isAlive(s) && s != start && std::find(st.begin(), st.end(), s) == st.end()) {
            st.push_back(s);
        }
    }
    int m = static_cast<int>(st.size());
    if (m == 0) {
        plan.error = "Add at least one stop different from the start.";
        return plan;
    }
    if (m > MAX_TRIP_STOPS) {
        plan.error = "Max 12 stops (2^12 * 12 DP states).";
        return plan;
    }

    std::vector<int> nodes{start};
    nodes.insert(nodes.end(), st.begin(), st.end());
    int k = m + 1;
    std::vector<std::vector<int>> D(k);
    std::vector<std::vector<int>> P(k);
    for (int i = 0; i < k; i++) dijkstra(g, nodes[i], D[i], P[i]);

    auto dist = [&](int a, int b) { return D[a][nodes[b]]; };
    for (int i = 0; i < k; i++) {
        for (int j = 0; j < k; j++) {
            if (dist(i, j) >= INF) {
                plan.error = g.nm(nodes[i]) + " and " + g.nm(nodes[j]) +
                             " are not connected (blocked path?).";
                return plan;
            }
        }
    }

    int FULL = 1 << m;
    std::vector<std::vector<int>> dp(FULL, std::vector<int>(m, INF));
    std::vector<std::vector<int>> par(FULL, std::vector<int>(m, -1));
    for (int j = 0; j < m; j++) dp[1 << j][j] = dist(0, j + 1);

    for (int mask = 1; mask < FULL; mask++) {
        for (int j = 0; j < m; j++) {
            if (!(mask & (1 << j)) || dp[mask][j] >= INF) continue;
            for (int nx = 0; nx < m; nx++) {
                if (mask & (1 << nx)) continue;
                int nm = mask | (1 << nx);
                int c = dp[mask][j] + dist(j + 1, nx + 1);
                if (c < dp[nm][nx]) {
                    dp[nm][nx] = c;
                    par[nm][nx] = j;
                }
            }
        }
    }

    int bj = -1;
    int bc = INF;
    for (int j = 0; j < m; j++) {
        int c = dp[FULL - 1][j] + (returnToStart ? dist(j + 1, 0) : 0);
        if (c < bc) {
            bc = c;
            bj = j;
        }
    }

    std::vector<int> ord;
    int mask = FULL - 1;
    int j = bj;
    while (j != -1) {
        ord.push_back(j);
        int pj = par[mask][j];
        mask ^= (1 << j);
        j = pj;
    }
    std::reverse(ord.begin(), ord.end());

    std::vector<int> seq{0};
    for (int o : ord) seq.push_back(o + 1);
    if (returnToStart) seq.push_back(0);

    int naive = 0;
    for (int i = 0; i < m; i++) naive += dist(i, i + 1);
    if (returnToStart) naive += dist(m, 0);

    for (int idx : seq) plan.visitOrder.push_back(nodes[idx]);
    for (std::size_t i = 0; i + 1 < seq.size(); i++) {
        std::vector<int> leg = buildPath(P[seq[i]], nodes[seq[i]], nodes[seq[i + 1]]);
        plan.legDistances.push_back(pathLength(g, leg));
        plan.legs.push_back(std::move(leg));
    }

    plan.total = bc;
    plan.naive = naive;
    plan.saved = naive > bc ? (naive - bc) : 0;
    plan.savedPercent = (naive > bc && naive > 0) ? (100 * (naive - bc) / naive) : 0;
    return plan;
}

NearestResult findNearest(const Graph& g, int from, const std::string& category) {
    NearestResult res;
    res.from = from;
    res.category = category;
    if (!g.isAlive(from)) return res;

    std::vector<int> d;
    std::vector<int> p;
    dijkstra(g, from, d, p);

    std::vector<std::pair<int, int>> matches;
    std::string targetCat = lower(category);
    for (int i = 0; i < g.size(); i++) {
        if (g.isAlive(i) && i != from && lower(g.kd(i)) == targetCat && d[i] < INF) {
            matches.push_back({d[i], i});
        }
    }
    std::sort(matches.begin(), matches.end());

    for (std::size_t i = 0; i < matches.size() && i < 3; i++) {
        int id = matches[i].second;
        res.hits.push_back({id, matches[i].first, buildPath(p, from, id)});
    }

    for (int i = 0; i < g.size(); i++) {
        if (g.isAlive(i) &&
            std::find(res.knownCategories.begin(), res.knownCategories.end(), g.kd(i)) ==
                res.knownCategories.end()) {
            res.knownCategories.push_back(g.kd(i));
        }
    }
    return res;
}

AnalyticsResult computeAnalytics(const Graph& g) {
    AnalyticsResult res;
    int n = g.size();
    res.V = g.activeCount();
    // Keep legacy E / density / avgDegree / hubDegree behaviour (including blocked edges)
    // for strict baseline parity, while exposing activeEdges & blockedEdges separately.
    res.E = g.edgeCount();
    res.blockedEdges = g.blockedCount();
    res.activeEdges = res.E - res.blockedEdges;

    if (res.V > 1) {
        res.density = (2.0 * res.E) / (res.V * (res.V - 1.0));
        res.avgDegree = (2.0 * res.E) / static_cast<double>(res.V);
    }

    int hub = -1;
    for (int i = 0; i < n; i++) {
        if (g.isAlive(i) && (hub < 0 || g.degree(i) > g.degree(hub))) hub = i;
    }
    res.hubId = hub;
    res.hubDegree = hub >= 0 ? g.degree(hub) : 0;

    // Connected components on unblocked edges
    std::vector<int> comp(n, -1);
    int C = 0;
    for (int i = 0; i < n; i++) {
        if (!g.isAlive(i) || comp[i] >= 0) continue;
        res.componentGroups.push_back({});
        std::queue<int> q;
        q.push(i);
        comp[i] = C;
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            res.componentGroups[C].push_back(u);
            for (const Edge* e = g.edges(u); e; e = e->next) {
                if (!e->blocked && comp[e->to] < 0) {
                    comp[e->to] = C;
                    q.push(e->to);
                }
            }
        }
        C++;
    }
    res.components = C;

    // Deliberate fix over legacy single-file code: compute independent cycles from
    // activeEdges (unblocked edges) rather than total E, because components C is computed
    // on unblocked edges. When blockedEdges == 0 this is identical to E - V + C.
    res.cycles = res.activeEdges - res.V + res.components;

    // Tarjan bridges + articulation points on unblocked edges
    std::vector<int> tin(n, -1);
    std::vector<int> low(n, 0);
    std::vector<char> art(n, 0);
    int timer = 0;
    std::function<void(int, int)> go = [&](int u, int p) {
        tin[u] = low[u] = timer++;
        int children = 0;
        for (const Edge* e = g.edges(u); e; e = e->next) {
            int v = e->to;
            if (e->blocked || v == p) continue;
            if (tin[v] != -1) {
                low[u] = std::min(low[u], tin[v]);
            } else {
                go(v, u);
                low[u] = std::min(low[u], low[v]);
                if (low[v] > tin[u]) res.bridges.push_back({u, v, e->w});
                if (p != -1 && low[v] >= tin[u]) art[u] = 1;
                children++;
            }
        }
        if (p == -1 && children > 1) art[u] = 1;
    };
    for (int i = 0; i < n; i++) {
        if (g.isAlive(i) && tin[i] == -1) go(i, -1);
    }
    for (int i = 0; i < n; i++) {
        if (art[i]) res.articulationPoints.push_back(i);
    }

    // Kruskal MST on unblocked edges using hand-written DSU
    struct E3 {
        int w;
        int u;
        int v;
    };
    std::vector<E3> es;
    int total = 0;
    for (int u = 0; u < n; u++) {
        if (g.isAlive(u)) {
            for (const Edge* e = g.edges(u); e; e = e->next) {
                if (u < e->to && !e->blocked) {
                    es.push_back({e->w, u, e->to});
                    total += e->w;
                }
            }
        }
    }
    std::sort(es.begin(), es.end(), [](const E3& a, const E3& b) { return a.w < b.w; });

    DSU dsu(n);
    int mst = 0;
    for (const auto& e : es) {
        if (dsu.unite(e.u, e.v)) {
            mst += e.w;
            res.mstEdges.push_back({e.u, e.v, e.w});
        }
    }
    res.mstLength = mst;
    res.totalLength = total;
    return res;
}

}  // namespace campus
