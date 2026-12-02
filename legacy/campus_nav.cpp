// ============================================================================
//  CAMPUS NAVIGATOR  -  "Google Maps" for your campus
//  DSA Course Project  |  Graph (array of singly linked lists) in C++17
//
//  Data structures built from scratch:
//    * Graph          : array (vector) of vertices + singly linked list per vertex
//    * MinHeap        : array-based binary heap (used by Dijkstra)
//    * DSU            : disjoint set union (used by Kruskal MST)
//  Algorithms:
//    BFS, DFS (recursive + iterative), Dijkstra, all-simple-paths backtracking,
//    Floyd-Warshall, Held-Karp bitmask DP (multi-stop trip planner / TSP),
//    Tarjan bridges + articulation points, connected components, Kruskal MST
//
//  Compile :  g++ -std=c++17 -O2 -Wall -Wextra campus_nav.cpp -o campus_nav
//  Run     :  ./campus_nav        (Windows: campus_nav.exe)
//
//  NOTE: The default campus map and distances are ILLUSTRATIVE. Edit them (or
//  use the menu / save file) to match the real VIT Pune layout.
// ============================================================================

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <queue>
#include <sstream>
#include <stack>
#include <string>
#include <vector>

using namespace std;

// ----------------------------------------------------------------------------
//  Terminal colours + small helpers
// ----------------------------------------------------------------------------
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
using namespace col;

static const int INF = 1000000000;
static const double WALK_M_PER_MIN = 80.0;  // ~4.8 km/h walking speed
static bool gAnimate = true;

static void initTerminal() {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD m = 0;
    if (GetConsoleMode(h, &m)) SetConsoleMode(h, m | 0x0004);  // enable ANSI colours
#endif
}

static void pauseMs(int ms) {
    if (gAnimate) {
        cout.flush();
#ifdef _WIN32
        Sleep(ms);  // portable: works on every MinGW / MSVC setup
#else
        usleep(ms * 1000);
#endif
    }
}

static string lower(string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

static string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static int editDistance(const string& a, const string& b) {
    vector<vector<int>> d(a.size() + 1, vector<int>(b.size() + 1));
    for (size_t i = 0; i <= a.size(); i++) d[i][0] = (int)i;
    for (size_t j = 0; j <= b.size(); j++) d[0][j] = (int)j;
    for (size_t i = 1; i <= a.size(); i++)
        for (size_t j = 1; j <= b.size(); j++)
            d[i][j] = min({d[i - 1][j] + 1, d[i][j - 1] + 1,
                           d[i - 1][j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
    return d[a.size()][b.size()];
}

static string readLine(const string& prompt) {
    cout << prompt;
    cout.flush();
    string s;
    if (!getline(cin, s)) {
        cout << "\n";
        exit(0);
    }
    return trim(s);
}

static int askInt(const string& prompt, int def = -1) {
    string s = readLine(prompt);
    try {
        return stoi(s);
    } catch (...) {
        return def;
    }
}

static vector<string> split(const string& s, char sep) {
    vector<string> out;
    string cur;
    stringstream ss(s);
    while (getline(ss, cur, sep)) out.push_back(cur);
    return out;
}

static void heading(const string& t) {
    cout << "\n" << B << CYN << "  ══ " << t << " ══" << R << "\n\n";
}

// ----------------------------------------------------------------------------
//  Custom DS #1: array-based binary MinHeap of (key, value)
// ----------------------------------------------------------------------------
class MinHeap {
    vector<pair<int, int>> a;

public:
    bool empty() const { return a.empty(); }
    void push(pair<int, int> x) {
        a.push_back(x);
        size_t i = a.size() - 1;
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (!(a[i] < a[p])) break;
            swap(a[i], a[p]);
            i = p;
        }
    }
    pair<int, int> pop() {
        pair<int, int> top = a[0];
        a[0] = a.back();
        a.pop_back();
        size_t i = 0, n = a.size();
        while (true) {
            size_t l = 2 * i + 1, r = l + 1, m = i;
            if (l < n && a[l] < a[m]) m = l;
            if (r < n && a[r] < a[m]) m = r;
            if (m == i) break;
            swap(a[i], a[m]);
            i = m;
        }
        return top;
    }
};

// ----------------------------------------------------------------------------
//  Custom DS #2: Disjoint Set Union
// ----------------------------------------------------------------------------
class DSU {
    vector<int> p, r;

public:
    explicit DSU(int n) : p(n), r(n, 0) {
        for (int i = 0; i < n; i++) p[i] = i;
    }
    int find(int x) { return p[x] == x ? x : p[x] = find(p[x]); }
    bool unite(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) return false;
        if (r[a] < r[b]) swap(a, b);
        p[b] = a;
        if (r[a] == r[b]) r[a]++;
        return true;
    }
};

// ----------------------------------------------------------------------------
//  The Graph: array of vertices, each with a singly linked list of edges
// ----------------------------------------------------------------------------
struct Edge {
    int to;
    int w;  // metres
    bool blocked;
    Edge* next;
};

class Graph {
    vector<string> name, kind;
    vector<Edge*> head;  // head[u] = first node of u's adjacency linked list
    vector<char> alive;

    Edge* findEdge(int u, int v) const {
        for (Edge* e = head[u]; e; e = e->next)
            if (e->to == v) return e;
        return nullptr;
    }
    void link(int u, int v, int w) {  // append at tail (keeps insertion order)
        Edge* e = new Edge{v, w, false, nullptr};
        if (!head[u]) {
            head[u] = e;
            return;
        }
        Edge* t = head[u];
        while (t->next) t = t->next;
        t->next = e;
    }
    void unlink(int u, int v) {
        Edge** pp = &head[u];
        while (*pp) {
            if ((*pp)->to == v) {
                Edge* d = *pp;
                *pp = d->next;
                delete d;
                return;
            }
            pp = &(*pp)->next;
        }
    }

public:
    Graph() = default;
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;
    ~Graph() { clear(); }

    void clear() {
        for (auto& h : head)
            while (h) {
                Edge* n = h->next;
                delete h;
                h = n;
            }
        head.clear();
        name.clear();
        kind.clear();
        alive.clear();
    }

    int size() const { return (int)name.size(); }
    bool isAlive(int i) const { return i >= 0 && i < size() && alive[i]; }
    const string& nm(int i) const { return name[i]; }
    const string& kd(int i) const { return kind[i]; }
    const Edge* edges(int u) const { return head[u]; }

    int activeCount() const {
        int c = 0;
        for (char a : alive) c += a ? 1 : 0;
        return c;
    }
    int edgeCount() const {
        int c = 0;
        for (int u = 0; u < size(); u++)
            if (alive[u])
                for (Edge* e = head[u]; e; e = e->next) c++;
        return c / 2;
    }
    int blockedCount() const {
        int c = 0;
        for (int u = 0; u < size(); u++)
            if (alive[u])
                for (Edge* e = head[u]; e; e = e->next)
                    if (e->blocked) c++;
        return c / 2;
    }
    int degree(int u) const {
        int c = 0;
        for (Edge* e = head[u]; e; e = e->next) c++;
        return c;
    }

    // ---------------- lookup ----------------
    int idOf(const string& q) const {  // exact, case-insensitive
        string l = lower(q);
        for (int i = 0; i < size(); i++)
            if (alive[i] && lower(name[i]) == l) return i;
        return -1;
    }

    // Friendly resolver: id number, exact, unique substring, or "did you mean?"
    int resolve(const string& input) const {
        string s = trim(input);
        if (s.empty()) return -1;
        if (all_of(s.begin(), s.end(), [](unsigned char c) { return isdigit(c); })) {
            int id = stoi(s);
            if (isAlive(id)) return id;
            cout << RED << "  ✖ No location with id " << id << R << "\n";
            return -1;
        }
        int ex = idOf(s);
        if (ex >= 0) return ex;
        string l = lower(s);
        vector<int> sub;
        for (int i = 0; i < size(); i++)
            if (alive[i] && lower(name[i]).find(l) != string::npos) sub.push_back(i);
        if (sub.size() == 1) return sub[0];
        if (sub.size() > 1) {
            cout << YEL << "  ⚠ Ambiguous, did you mean: ";
            for (size_t i = 0; i < sub.size(); i++) cout << name[sub[i]] << (i + 1 < sub.size() ? ", " : "");
            cout << R << "\n";
            return -1;
        }
        int best = -1, bd = 4;
        for (int i = 0; i < size(); i++)
            if (alive[i]) {
                int d = editDistance(l, lower(name[i]));
                if (d < bd) bd = d, best = i;
            }
        if (best >= 0)
            cout << YEL << "  ⚠ \"" << s << "\" not found. Did you mean \"" << name[best] << "\"?" << R << "\n";
        else
            cout << RED << "  ✖ Location \"" << s << "\" not found." << R << "\n";
        return -1;
    }

    int pick(const string& prompt) const { return resolve(readLine(prompt)); }

    // ---------------- mutation ----------------
    int addLocation(const string& n, const string& k) {
        if (n.empty() || idOf(n) >= 0) return -1;
        name.push_back(n);
        kind.push_back(k.empty() ? "General" : k);
        head.push_back(nullptr);
        alive.push_back(1);
        return size() - 1;
    }

    bool addPath(int u, int v, int w) {
        if (!isAlive(u) || !isAlive(v) || u == v || w <= 0) return false;
        Edge* e = findEdge(u, v);
        if (e) {  // update weight if it already exists
            e->w = w;
            findEdge(v, u)->w = w;
        } else {
            link(u, v, w);
            link(v, u, w);
        }
        return true;
    }

    bool removePath(int u, int v) {
        if (!isAlive(u) || !isAlive(v) || !findEdge(u, v)) return false;
        unlink(u, v);
        unlink(v, u);
        return true;
    }

    bool removeLocation(int u) {
        if (!isAlive(u)) return false;
        while (head[u]) removePath(u, head[u]->to);
        alive[u] = 0;
        return true;
    }

    int toggleBlock(int u, int v) {  // returns 1 blocked, 0 open, -1 no such path
        Edge* a = isAlive(u) && isAlive(v) ? findEdge(u, v) : nullptr;
        if (!a) return -1;
        a->blocked = !a->blocked;
        findEdge(v, u)->blocked = a->blocked;
        return a->blocked ? 1 : 0;
    }

    int weight(int u, int v) const {
        Edge* e = findEdge(u, v);
        return e ? e->w : INF;
    }

    // ---------------- display ----------------
    void display() const {
        heading("CAMPUS GRAPH  (array of linked lists)");
        for (int u = 0; u < size(); u++) {
            if (!alive[u]) continue;
            cout << "  " << B << "[" << setw(2) << u << "] " << left << setw(18) << name[u] << right << R << DIM
                 << setw(9) << left << kind[u] << right << R << " ";
            for (Edge* e = head[u]; e; e = e->next) {
                if (e->blocked)
                    cout << RED << "──▶ [" << name[e->to] << " | " << e->w << "m ✖]" << R << " ";
                else
                    cout << GRN << "──▶" << R << " [" << name[e->to] << " | " << e->w << "m] ";
            }
            cout << DIM << "──▶ NULL" << R << "\n";
        }
        cout << "\n  " << DIM << "V = " << activeCount() << ", E = " << edgeCount() << ", blocked paths = " << blockedCount()
             << R << "\n";
    }

    void matrixView() const {
        vector<int> ids;
        for (int i = 0; i < size(); i++)
            if (alive[i]) ids.push_back(i);
        int n = (int)ids.size();
        if (n == 0) return;

        heading("ADJACENCY MATRIX (direct paths, metres)");
        cout << "      ";
        for (int j : ids) cout << setw(5) << j;
        cout << "\n";
        for (int i : ids) {
            cout << "  " << setw(3) << i << " ";
            for (int j : ids) {
                if (i == j)
                    cout << DIM << setw(5) << "0" << R;
                else {
                    Edge* e = findEdge(i, j);
                    if (!e)
                        cout << DIM << setw(5) << "." << R;
                    else if (e->blocked)
                        cout << RED << setw(5) << "X" << R;
                    else
                        cout << GRN << setw(5) << e->w << R;
                }
            }
            cout << "\n";
        }

        // Floyd-Warshall on non-blocked edges
        vector<vector<int>> D(n, vector<int>(n, INF));
        for (int a = 0; a < n; a++) {
            D[a][a] = 0;
            for (int b = 0; b < n; b++) {
                Edge* e = a == b ? nullptr : findEdge(ids[a], ids[b]);
                if (e && !e->blocked) D[a][b] = e->w;
            }
        }
        for (int k = 0; k < n; k++)
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++)
                    if (D[i][k] < INF && D[k][j] < INF && D[i][k] + D[k][j] < D[i][j]) D[i][j] = D[i][k] + D[k][j];

        heading("ALL-PAIRS SHORTEST DISTANCES  (Floyd–Warshall, metres)");
        cout << "      ";
        for (int j : ids) cout << setw(5) << j;
        cout << "\n";
        for (int a = 0; a < n; a++) {
            cout << "  " << setw(3) << ids[a] << " ";
            for (int b = 0; b < n; b++) {
                if (D[a][b] >= INF)
                    cout << RED << setw(5) << "--" << R;
                else
                    cout << setw(5) << D[a][b];
            }
            cout << "  " << DIM << name[ids[a]] << R << "\n";
        }
    }

    // ---------------- traversals ----------------
    void bfs(int s) const {
        heading("BFS from " + name[s] + "  (queue-based, level by level)");
        int n = size();
        vector<int> lvl(n, -1);
        queue<int> q;
        lvl[s] = 0;
        q.push(s);
        vector<int> order;
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            order.push_back(u);
            for (const Edge* e = head[u]; e; e = e->next)
                if (!e->blocked && lvl[e->to] < 0) {
                    lvl[e->to] = lvl[u] + 1;
                    q.push(e->to);
                }
            cout << "  " << GRN << "visit " << R << B << left << setw(18) << name[u] << right << R << DIM << "level "
                 << lvl[u] << "   queue: [";
            queue<int> c = q;
            while (!c.empty()) {
                cout << name[c.front()] << (c.size() > 1 ? ", " : "");
                c.pop();
            }
            cout << "]" << R << "\n";
            pauseMs(120);
        }
        cout << "\n  " << B << "Traversal order: " << R;
        for (size_t i = 0; i < order.size(); i++) cout << name[order[i]] << (i + 1 < order.size() ? " → " : "");
        cout << "\n\n  " << B << "Walking-distance rings (hops from " << name[s] << "):" << R << "\n";
        int maxL = 0;
        for (int v : order) maxL = max(maxL, lvl[v]);
        for (int L = 0; L <= maxL; L++) {
            cout << "    ring " << L << ": ";
            bool first = true;
            for (int v : order)
                if (lvl[v] == L) {
                    cout << (first ? "" : ", ") << name[v];
                    first = false;
                }
            cout << "\n";
        }
        int unreach = 0;
        for (int i = 0; i < n; i++)
            if (alive[i] && lvl[i] < 0) unreach++;
        if (unreach) cout << "\n  " << YEL << "⚠ " << unreach << " location(s) not reachable from here." << R << "\n";
    }

    void dfs(int s) const {
        heading("DFS from " + name[s] + "  (recursive, shown as a tree)");
        int n = size();
        vector<char> vis(n, 0);
        vector<int> rec;
        function<void(int, int)> go = [&](int u, int depth) {
            vis[u] = 1;
            rec.push_back(u);
            cout << "  " << string(depth * 3, ' ') << (depth ? "└─ " : "") << B << name[u] << R << "\n";
            pauseMs(100);
            for (const Edge* e = head[u]; e; e = e->next)
                if (!e->blocked && !vis[e->to]) go(e->to, depth + 1);
        };
        go(s, 0);

        // iterative version with an explicit stack
        vector<char> v2(n, 0);
        vector<int> it;
        stack<int> st;
        st.push(s);
        while (!st.empty()) {
            int u = st.top();
            st.pop();
            if (v2[u]) continue;
            v2[u] = 1;
            it.push_back(u);
            vector<int> nb;
            for (const Edge* e = head[u]; e; e = e->next)
                if (!e->blocked && !v2[e->to]) nb.push_back(e->to);
            for (int i = (int)nb.size() - 1; i >= 0; i--) st.push(nb[i]);
        }
        cout << "\n  " << B << "Recursive order : " << R;
        for (size_t i = 0; i < rec.size(); i++) cout << name[rec[i]] << (i + 1 < rec.size() ? " → " : "");
        cout << "\n  " << B << "Iterative order : " << R;
        for (size_t i = 0; i < it.size(); i++) cout << name[it[i]] << (i + 1 < it.size() ? " → " : "");
        cout << "\n  " << (rec == it ? string(GRN) + "✔ Both versions give the same order (stack == recursion)" : string(RED) + "✖ mismatch")
             << R << "\n";
    }

    // ---------------- shortest paths ----------------
    void dijkstra(int s, vector<int>& d, vector<int>& p) const {
        int n = size();
        d.assign(n, INF);
        p.assign(n, -1);
        MinHeap h;
        d[s] = 0;
        h.push({0, s});
        while (!h.empty()) {
            pair<int, int> top = h.pop();
            int du = top.first, u = top.second;
            if (du > d[u]) continue;
            for (const Edge* e = head[u]; e; e = e->next) {
                if (e->blocked) continue;
                if (du + e->w < d[e->to]) {
                    d[e->to] = du + e->w;
                    p[e->to] = u;
                    h.push({d[e->to], e->to});
                }
            }
        }
    }

    static vector<int> build(const vector<int>& p, int s, int t) {
        vector<int> path;
        for (int v = t; v != -1; v = p[v]) path.push_back(v);
        reverse(path.begin(), path.end());
        if (path.empty() || path[0] != s) return {};
        return path;
    }

    vector<int> bfsPath(int s, int t) const {
        int n = size();
        vector<int> prev(n, -1);
        vector<char> vis(n, 0);
        queue<int> q;
        q.push(s);
        vis[s] = 1;
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            for (const Edge* e = head[u]; e; e = e->next)
                if (!e->blocked && !vis[e->to]) {
                    vis[e->to] = 1;
                    prev[e->to] = u;
                    q.push(e->to);
                }
        }
        return build(prev, s, t);
    }

    vector<int> dfsPath(int s, int t) const {
        int n = size();
        vector<char> vis(n, 0);
        vector<int> cur, found;
        function<bool(int)> go = [&](int u) {
            vis[u] = 1;
            cur.push_back(u);
            if (u == t) {
                found = cur;
                return true;
            }
            for (const Edge* e = head[u]; e; e = e->next)
                if (!e->blocked && !vis[e->to] && go(e->to)) return true;
            cur.pop_back();
            return false;
        };
        go(s);
        return found;
    }

    int pathLength(const vector<int>& path) const {
        int t = 0;
        for (size_t i = 0; i + 1 < path.size(); i++) t += weight(path[i], path[i + 1]);
        return t;
    }

    string pathStr(const vector<int>& path) const {
        string s;
        for (size_t i = 0; i < path.size(); i++) s += name[path[i]] + (i + 1 < path.size() ? " → " : "");
        return s;
    }

    static string eta(int metres) {
        double mins = metres / WALK_M_PER_MIN;
        ostringstream o;
        if (mins < 1.0)
            o << (int)(mins * 60 + 0.5) << " sec";
        else
            o << fixed << setprecision(1) << mins << " min";
        return o.str();
    }

    void showRoute(const string& label, const vector<int>& path, const char* colour) const {
        cout << "  " << B << colour << label << R << "\n";
        if (path.empty()) {
            cout << "     " << RED << "no route found" << R << "\n\n";
            return;
        }
        int d = pathLength(path);
        cout << "     " << pathStr(path) << "\n     " << DIM << d << " m  |  " << path.size() - 1 << " hop(s)  |  walk ≈ "
             << eta(d) << R << "\n\n";
    }

    void allPaths(int s, int t, int show) const {
        int n = size();
        vector<pair<int, vector<int>>> res;
        vector<int> cur{s};
        vector<char> vis(n, 0);
        vis[s] = 1;
        long long cnt = 0;
        function<void(int, int)> go = [&](int u, int d) {
            if (cnt > 200000) return;
            if (u == t) {
                res.push_back({d, cur});
                cnt++;
                return;
            }
            for (const Edge* e = head[u]; e; e = e->next)
                if (!e->blocked && !vis[e->to]) {
                    vis[e->to] = 1;
                    cur.push_back(e->to);
                    go(e->to, d + e->w);
                    cur.pop_back();
                    vis[e->to] = 0;
                }
        };
        go(s, 0);
        typedef pair<int, vector<int>> Route;
        sort(res.begin(), res.end(), [](const Route& a, const Route& b) {
            return a.first != b.first ? a.first < b.first : a.second.size() < b.second.size();
        });
        cout << "  " << B << MAG << "ALL simple routes (backtracking): " << res.size() << " found" << R << "\n";
        for (int i = 0; i < (int)res.size() && i < show; i++)
            cout << "     #" << i + 1 << "  " << setw(5) << res[i].first << " m  " << DIM << pathStr(res[i].second) << R << "\n";
        if ((int)res.size() > show) cout << "     " << DIM << "... and " << res.size() - show << " more" << R << "\n";
        cout << "\n";
    }

    void routeAll(int s, int t) const {
        heading("ROUTE: " + name[s] + "  →  " + name[t]);
        if (s == t) {
            cout << "  You are already there 🙂\n";
            return;
        }
        vector<int> d, p;
        dijkstra(s, d, p);
        if (d[t] >= INF) {
            cout << "  " << RED << "✖ No route exists between these locations." << R << "\n";
            if (blockedCount()) cout << "  " << YEL << "Tip: " << blockedCount() << " path(s) are blocked. Unblock one with menu option 10." << R << "\n";
            return;
        }
        vector<int> best = build(p, s, t);
        showRoute("★ SHORTEST DISTANCE  (Dijkstra + min-heap)", best, GRN);
        showRoute("◆ FEWEST HOPS  (BFS)", bfsPath(s, t), CYN);
        showRoute("◇ FIRST ROUTE FOUND  (DFS - not optimal!)", dfsPath(s, t), YEL);
        allPaths(s, t, 5);

        cout << "  " << B << "Turn-by-turn (shortest route):" << R << "\n";
        for (size_t i = 0; i + 1 < best.size(); i++)
            cout << "     " << i + 1 << ". Walk " << setw(3) << weight(best[i], best[i + 1]) << " m from " << name[best[i]]
                 << " to " << B << name[best[i + 1]] << R << "\n";
        cout << "     " << GRN << "🏁 Arrived at " << name[t] << R << "\n";
    }

    // ---------------- multi-stop trip planner (Held-Karp TSP) ----------------
    void plan(int start, const vector<int>& stopsIn, bool back) const {
        heading("TRIP PLANNER  (Held–Karp bitmask DP)");
        vector<int> st;
        for (int s : stopsIn)
            if (s != start && std::find(st.begin(), st.end(), s) == st.end()) st.push_back(s);
        int m = (int)st.size();
        if (m == 0) {
            cout << "  Add at least one stop different from the start.\n";
            return;
        }
        if (m > 12) {
            cout << RED << "  ✖ Max 12 stops (2^12 * 12 DP states)." << R << "\n";
            return;
        }
        vector<int> nodes{start};
        nodes.insert(nodes.end(), st.begin(), st.end());
        int k = m + 1;
        vector<vector<int>> D(k), P(k);
        for (int i = 0; i < k; i++) dijkstra(nodes[i], D[i], P[i]);
        auto dist = [&](int a, int b) { return D[a][nodes[b]]; };
        for (int i = 0; i < k; i++)
            for (int j = 0; j < k; j++)
                if (dist(i, j) >= INF) {
                    cout << RED << "  ✖ " << name[nodes[i]] << " and " << name[nodes[j]] << " are not connected (blocked path?)." << R << "\n";
                    return;
                }
        int FULL = 1 << m;
        vector<vector<int>> dp(FULL, vector<int>(m, INF)), par(FULL, vector<int>(m, -1));
        for (int j = 0; j < m; j++) dp[1 << j][j] = dist(0, j + 1);
        for (int mask = 1; mask < FULL; mask++)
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
        int bj = -1, bc = INF;
        for (int j = 0; j < m; j++) {
            int c = dp[FULL - 1][j] + (back ? dist(j + 1, 0) : 0);
            if (c < bc) bc = c, bj = j;
        }
        vector<int> ord;
        int mask = FULL - 1, j = bj;
        while (j != -1) {
            ord.push_back(j);
            int pj = par[mask][j];
            mask ^= (1 << j);
            j = pj;
        }
        reverse(ord.begin(), ord.end());
        vector<int> seq{0};
        for (int o : ord) seq.push_back(o + 1);
        if (back) seq.push_back(0);

        int naive = 0;
        for (int i = 0; i < m; i++) naive += dist(i, i + 1);
        if (back) naive += dist(m, 0);

        cout << "  " << B << "Visit order: " << R;
        for (size_t i = 0; i < seq.size(); i++) cout << name[nodes[seq[i]]] << (i + 1 < seq.size() ? " → " : "");
        cout << "\n\n";
        for (size_t i = 0; i + 1 < seq.size(); i++) {
            vector<int> leg = build(P[seq[i]], nodes[seq[i]], nodes[seq[i + 1]]);
            cout << "   Leg " << i + 1 << ": " << pathStr(leg) << DIM << "  (" << pathLength(leg) << " m)" << R << "\n";
        }
        cout << "\n  " << B << GRN << "Total: " << bc << " m  (walk ≈ " << eta(bc) << ")" << R << "\n";
        if (naive > bc)
            cout << "  " << CYN << "You'd walk " << naive << " m in the order you typed. Optimised route saves " << naive - bc << " m ("
                 << (100 * (naive - bc) / naive) << "%)." << R << "\n";
        else
            cout << "  " << CYN << "Your order was already optimal 👏" << R << "\n";
    }

    // ---------------- nearest facility ----------------
    void nearest(int s, const string& category) const {
        heading("NEAREST \"" + category + "\" FROM " + name[s]);
        vector<int> d, p;
        dijkstra(s, d, p);
        vector<pair<int, int>> r;
        for (int i = 0; i < size(); i++)
            if (alive[i] && i != s && lower(kind[i]) == lower(category) && d[i] < INF) r.push_back({d[i], i});
        sort(r.begin(), r.end());
        if (r.empty()) {
            cout << "  Nothing of that category is reachable. Known categories: ";
            vector<string> ks;
            for (int i = 0; i < size(); i++)
                if (alive[i] && std::find(ks.begin(), ks.end(), kind[i]) == ks.end()) ks.push_back(kind[i]);
            for (size_t i = 0; i < ks.size(); i++) cout << ks[i] << (i + 1 < ks.size() ? ", " : "");
            cout << "\n";
            return;
        }
        for (size_t i = 0; i < r.size() && i < 3; i++)
            cout << "   " << i + 1 << ". " << B << name[r[i].second] << R << "  " << r[i].first << " m  (≈ " << eta(r[i].first) << ")\n"
                 << "      " << DIM << pathStr(build(p, s, r[i].second)) << R << "\n";
    }

    // ---------------- analytics ----------------
    void analytics() const {
        heading("CAMPUS ANALYTICS");
        int n = size(), V = activeCount(), E = edgeCount();

        // connected components
        vector<int> comp(n, -1);
        int C = 0;
        vector<vector<int>> groups;
        for (int i = 0; i < n; i++) {
            if (!alive[i] || comp[i] >= 0) continue;
            groups.push_back({});
            queue<int> q;
            q.push(i);
            comp[i] = C;
            while (!q.empty()) {
                int u = q.front();
                q.pop();
                groups[C].push_back(u);
                for (const Edge* e = head[u]; e; e = e->next)
                    if (!e->blocked && comp[e->to] < 0) {
                        comp[e->to] = C;
                        q.push(e->to);
                    }
            }
            C++;
        }
        cout << "  " << B << "Locations: " << R << V << "   " << B << "Paths: " << R << E << "   " << B << "Blocked: " << R << blockedCount() << "\n";
        if (V > 1) cout << "  " << B << "Density: " << R << fixed << setprecision(2) << (2.0 * E) / (V * (V - 1.0)) << "   " << B << "Avg degree: " << R << (2.0 * E) / V << "\n";
        int hub = -1;
        for (int i = 0; i < n; i++)
            if (alive[i] && (hub < 0 || degree(i) > degree(hub))) hub = i;
        if (hub >= 0) cout << "  " << B << "Busiest hub: " << R << name[hub] << " (" << degree(hub) << " paths)\n";
        cout << "  " << B << "Connected components: " << R << C << (C == 1 ? "  " + string(GRN) + "✔ whole campus is connected" : "  " + string(RED) + "✖ campus is split!") << R << "\n";
        if (C > 1)
            for (int c = 0; c < C; c++) {
                cout << "     group " << c + 1 << ": ";
                for (size_t i = 0; i < groups[c].size(); i++) cout << name[groups[c][i]] << (i + 1 < groups[c].size() ? ", " : "");
                cout << "\n";
            }
        int cycles = E - V + C;
        cout << "  " << B << "Independent cycles (loops): " << R << cycles << (cycles > 0 ? "  (graph contains cycles)" : "  (it's a forest)") << "\n";

        // Tarjan bridges + articulation points
        vector<int> tin(n, -1), low(n, 0);
        vector<char> art(n, 0);
        vector<pair<int, int>> bridges;
        int timer = 0;
        function<void(int, int)> go = [&](int u, int p) {
            tin[u] = low[u] = timer++;
            int children = 0;
            for (const Edge* e = head[u]; e; e = e->next) {
                int v = e->to;
                if (e->blocked || v == p) continue;
                if (tin[v] != -1)
                    low[u] = min(low[u], tin[v]);
                else {
                    go(v, u);
                    low[u] = min(low[u], low[v]);
                    if (low[v] > tin[u]) bridges.push_back({u, v});
                    if (p != -1 && low[v] >= tin[u]) art[u] = 1;
                    children++;
                }
            }
            if (p == -1 && children > 1) art[u] = 1;
        };
        for (int i = 0; i < n; i++)
            if (alive[i] && tin[i] == -1) go(i, -1);

        cout << "\n  " << B << RED << "Critical paths (bridges): closing any of these disconnects part of campus" << R << "\n";
        if (bridges.empty()) cout << "     none - campus has redundancy 👍\n";
        for (auto& b : bridges) cout << "     ✖ " << name[b.first] << " — " << name[b.second] << DIM << "  (" << weight(b.first, b.second) << " m)" << R << "\n";
        cout << "  " << B << RED << "Critical locations (articulation points):" << R << "\n";
        bool any = false;
        for (int i = 0; i < n; i++)
            if (art[i]) {
                cout << "     ⚠ " << name[i] << "\n";
                any = true;
            }
        if (!any) cout << "     none\n";

        // Kruskal MST
        struct E3 { int w, u, v; };
        vector<E3> es;
        int total = 0;
        for (int u = 0; u < n; u++)
            if (alive[u])
                for (const Edge* e = head[u]; e; e = e->next)
                    if (u < e->to && !e->blocked) {
                        es.push_back({e->w, u, e->to});
                        total += e->w;
                    }
        sort(es.begin(), es.end(), [](const E3& a, const E3& b) { return a.w < b.w; });
        DSU dsu(n);
        int mst = 0;
        cout << "\n  " << B << BLU << "Minimum spanning tree (Kruskal) - cheapest set of paths keeping everything connected" << R << "\n";
        for (auto& e : es)
            if (dsu.unite(e.u, e.v)) {
                mst += e.w;
                cout << "     " << name[e.u] << " — " << name[e.v] << DIM << "  (" << e.w << " m)" << R << "\n";
            }
        cout << "     " << B << "MST length: " << mst << " m" << R << " out of " << total << " m total (" << total - mst
             << " m is redundant, but useful for shortcuts)\n";
    }

    // ---------------- persistence ----------------
    bool save(const string& f) const {
        ofstream o(f);
        if (!o) return false;
        o << "# Campus Navigator save file\n# L|name|category\n# P|nameA|nameB|metres|blocked(0/1)\n";
        for (int i = 0; i < size(); i++)
            if (alive[i]) o << "L|" << name[i] << "|" << kind[i] << "\n";
        for (int u = 0; u < size(); u++)
            if (alive[u])
                for (const Edge* e = head[u]; e; e = e->next)
                    if (u < e->to) o << "P|" << name[u] << "|" << name[e->to] << "|" << e->w << "|" << (e->blocked ? 1 : 0) << "\n";
        return true;
    }

    bool load(const string& f) {
        ifstream in(f);
        if (!in) return false;
        clear();
        string line;
        while (getline(in, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;
            auto p = split(line, '|');
            try {
                if (p[0] == "L" && p.size() >= 3)
                    addLocation(p[1], p[2]);
                else if (p[0] == "P" && p.size() >= 5) {
                    int a = idOf(p[1]), b = idOf(p[2]);
                    if (addPath(a, b, stoi(p[3])) && stoi(p[4]) == 1) toggleBlock(a, b);
                }
            } catch (...) {
            }
        }
        return true;
    }

    bool exportDot(const string& f) const {
        ofstream o(f);
        if (!o) return false;
        o << "graph Campus {\n  layout=neato; overlap=false; splines=true;\n  node [shape=box, style=\"rounded,filled\", fillcolor=\"#e8f0fe\", fontname=\"Helvetica\"];\n";
        for (int i = 0; i < size(); i++)
            if (alive[i]) o << "  \"" << name[i] << "\" [tooltip=\"" << kind[i] << "\"];\n";
        for (int u = 0; u < size(); u++)
            if (alive[u])
                for (const Edge* e = head[u]; e; e = e->next)
                    if (u < e->to)
                        o << "  \"" << name[u] << "\" -- \"" << name[e->to] << "\" [label=\"" << e->w << "m\"" << (e->blocked ? ", color=red, style=dashed" : "") << "];\n";
        o << "}\n";
        return true;
    }

    void loadDefault() {
        clear();
        const char* L[][2] = {{"Main Gate", "Gate"},       {"Admin Block", "Admin"},       {"Library", "Academic"},
                              {"Canteen", "Food"},          {"Lab Complex", "Academic"},    {"Auditorium", "Academic"},
                              {"Hostel", "Hostel"},         {"Sports Ground", "Sports"},    {"Medical Centre", "Medical"},
                              {"Parking", "Parking"},       {"Innovation Hub", "Academic"}, {"Mess", "Food"}};
        for (auto& l : L) addLocation(l[0], l[1]);
        struct P { const char *a, *b; int w; };
        P ps[] = {{"Library", "Canteen", 120},   {"Library", "Admin Block", 90},    {"Canteen", "Main Gate", 150},
                  {"Admin Block", "Lab Complex", 110}, {"Main Gate", "Lab Complex", 200}, {"Main Gate", "Parking", 80},
                  {"Parking", "Medical Centre", 100},  {"Admin Block", "Auditorium", 140}, {"Auditorium", "Sports Ground", 180},
                  {"Library", "Innovation Hub", 130},  {"Innovation Hub", "Lab Complex", 100}, {"Canteen", "Hostel", 250},
                  {"Hostel", "Mess", 60},        {"Mess", "Sports Ground", 160},  {"Canteen", "Mess", 170},
                  {"Hostel", "Sports Ground", 220}};
        for (auto& p : ps) addPath(idOf(p.a), idOf(p.b), p.w);
    }
};

// ----------------------------------------------------------------------------
//  UI
// ----------------------------------------------------------------------------
static void banner() {
    cout << CYN << B << R;
    cout << CYN << B
         << "\n   ╔═══════════════════════════════════════════════════════════╗\n"
         << "   ║   🗺️   C A M P U S   N A V I G A T O R                      ║\n"
         << "   ║   Graph • BFS • DFS • Dijkstra • TSP • Tarjan • Kruskal   ║\n"
         << "   ╚═══════════════════════════════════════════════════════════╝" << R << "\n";
}

static void menu(const Graph& g) {
    cout << "\n" << DIM << "  ─────────────────────────────────────────────────────────────" << R << "\n";
    cout << "  " << DIM << "Locations: " << g.activeCount() << "   Paths: " << g.edgeCount() << "   Blocked: " << g.blockedCount()
         << "   Animation: " << (gAnimate ? "on" : "off") << R << "\n\n";
    cout << "   " << B << " 1" << R << "  Add location            " << B << " 2" << R << "  Add / update path\n"
         << "   " << B << " 3" << R << "  Display graph           " << B << " 4" << R << "  Matrix + all-pairs table\n"
         << "   " << B << " 5" << R << "  BFS                     " << B << " 6" << R << "  DFS\n"
         << "   " << B << " 7" << R << "  Find path (A → B)       " << B << " 8" << R << "  Multi-stop trip planner\n"
         << "   " << B << " 9" << R << "  Nearest facility        " << B << "10" << R << "  Block / unblock path\n"
         << "   " << B << "11" << R << "  Remove location / path  " << B << "12" << R << "  Campus analytics\n"
         << "   " << B << "13" << R << "  Save / Load file        " << B << "14" << R << "  Export Graphviz (.dot)\n"
         << "   " << B << "15" << R << "  Auto demo               " << B << "16" << R << "  Reset to default campus\n"
         << "   " << B << "17" << R << "  Toggle animation        " << B << " 0" << R << "  Exit\n";
    cout << DIM << "  (type a location by name, part of a name, or its [id])" << R << "\n";
}

static void demo(Graph& g) {
    int mg = g.idOf("Main Gate"), ss = g.idOf("Sports Ground"), lib = g.idOf("Library");
    int hub = g.idOf("Innovation Hub"), med = g.idOf("Medical Centre"), hos = g.idOf("Hostel");
    if (mg < 0 || ss < 0 || lib < 0 || hub < 0 || med < 0 || hos < 0) {
        cout << YEL << "  Demo needs the default campus. Use option 16 to reset it first." << R << "\n";
        return;
    }
    g.display();
    g.bfs(mg);
    g.dfs(mg);
    g.routeAll(mg, ss);
    g.plan(mg, {lib, hub, med, hos, ss}, true);
    g.nearest(lib, "Food");
    g.analytics();
}

int main() {
    initTerminal();
    Graph g;
    g.loadDefault();
    banner();

    while (true) {
        menu(g);
        string c = readLine("\n  ➤ Choose: ");

        if (c == "0") {
            cout << "\n  Safe travels! 👋\n\n";
            break;
        } else if (c == "1") {
            string n = readLine("  Location name: ");
            string k = readLine("  Category (Academic/Food/Hostel/Sports/Medical/Parking/Admin/Gate/...): ");
            if (n.empty())
                cout << RED << "  ✖ Name cannot be empty." << R << "\n";
            else if (g.addLocation(n, k) < 0)
                cout << RED << "  ✖ A location with that name already exists." << R << "\n";
            else
                cout << GRN << "  ✔ Added \"" << n << "\"." << R << "\n";
        } else if (c == "2") {
            int a = g.pick("  From: ");
            if (a < 0) continue;
            int b = g.pick("  To: ");
            if (b < 0) continue;
            int w = askInt("  Distance in metres: ");
            if (g.addPath(a, b, w))
                cout << GRN << "  ✔ Path " << g.nm(a) << " ⇄ " << g.nm(b) << " (" << w << " m) saved." << R << "\n";
            else
                cout << RED << "  ✖ Invalid (same location, or distance not a positive number)." << R << "\n";
        } else if (c == "3") {
            g.display();
        } else if (c == "4") {
            g.matrixView();
        } else if (c == "5") {
            int s = g.pick("  Start BFS from: ");
            if (s >= 0) g.bfs(s);
        } else if (c == "6") {
            int s = g.pick("  Start DFS from: ");
            if (s >= 0) g.dfs(s);
        } else if (c == "7") {
            int a = g.pick("  From: ");
            if (a < 0) continue;
            int b = g.pick("  To: ");
            if (b < 0) continue;
            g.routeAll(a, b);
        } else if (c == "8") {
            int s = g.pick("  Start at: ");
            if (s < 0) continue;
            cout << DIM << "  Enter stops one per line (empty line to finish, max 12)." << R << "\n";
            vector<int> stops;
            while (true) {
                string in = readLine("  Stop #" + to_string(stops.size() + 1) + ": ");
                if (in.empty()) break;
                int id = g.resolve(in);
                if (id >= 0) stops.push_back(id);
            }
            string back = lower(readLine("  Return to start? (y/n): "));
            g.plan(s, stops, back == "y" || back == "yes");
        } else if (c == "9") {
            int s = g.pick("  I'm at: ");
            if (s < 0) continue;
            g.nearest(s, readLine("  Looking for (Food/Medical/Parking/Sports/Hostel/...): "));
        } else if (c == "10") {
            int a = g.pick("  Path end 1: ");
            if (a < 0) continue;
            int b = g.pick("  Path end 2: ");
            if (b < 0) continue;
            int r = g.toggleBlock(a, b);
            if (r < 0)
                cout << RED << "  ✖ No direct path between them." << R << "\n";
            else
                cout << (r ? string(RED) + "  ⛔ Path BLOCKED (construction / waterlogging!). All routes now avoid it."
                           : string(GRN) + "  ✔ Path reopened.")
                     << R << "\n";
        } else if (c == "11") {
            string w = readLine("  Remove (1) location or (2) path? ");
            if (w == "1") {
                int a = g.pick("  Location to remove: ");
                if (a >= 0) {
                    string nmv = g.nm(a);
                    g.removeLocation(a);
                    cout << GRN << "  ✔ Removed \"" << nmv << "\" and all its paths." << R << "\n";
                }
            } else if (w == "2") {
                int a = g.pick("  Path end 1: ");
                if (a < 0) continue;
                int b = g.pick("  Path end 2: ");
                if (b < 0) continue;
                cout << (g.removePath(a, b) ? string(GRN) + "  ✔ Path removed." : string(RED) + "  ✖ No such path.") << R << "\n";
            }
        } else if (c == "12") {
            g.analytics();
        } else if (c == "13") {
            string w = lower(readLine("  (s)ave or (l)oad? "));
            string f = readLine("  File name [campus.txt]: ");
            if (f.empty()) f = "campus.txt";
            if (w == "s")
                cout << (g.save(f) ? string(GRN) + "  ✔ Saved to " + f : string(RED) + "  ✖ Could not write file") << R << "\n";
            else if (w == "l")
                cout << (g.load(f) ? string(GRN) + "  ✔ Loaded " + f : string(RED) + "  ✖ File not found") << R << "\n";
        } else if (c == "14") {
            string f = readLine("  File name [campus.dot]: ");
            if (f.empty()) f = "campus.dot";
            if (g.exportDot(f))
                cout << GRN << "  ✔ Exported " << f << R << "\n  Paste its contents into https://dreampuf.github.io/GraphvizOnline to see the map.\n";
            else
                cout << RED << "  ✖ Could not write file" << R << "\n";
        } else if (c == "15") {
            demo(g);
        } else if (c == "16") {
            g.loadDefault();
            cout << GRN << "  ✔ Default campus restored." << R << "\n";
        } else if (c == "17") {
            gAnimate = !gAnimate;
            cout << "  Animation " << (gAnimate ? "ON" : "OFF") << "\n";
        } else {
            cout << YEL << "  Unknown option." << R << "\n";
        }
    }
    return 0;
}
