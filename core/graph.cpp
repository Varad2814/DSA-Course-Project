#include "core/graph.h"
#include "core/util.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <stdexcept>

namespace campus {

namespace {

double clamp01(double v) {
    if (v < 0.0) return 0.0;
    if (v > 1.0) return 1.0;
    return v;
}

double clampLayout(double v) {
    if (v < 0.08) return 0.08;
    if (v > 0.92) return 0.92;
    return v;
}

}  // namespace

Edge* Graph::findEdgeMutable(int u, int v) const {
    if (u < 0 || u >= size()) return nullptr;
    for (Edge* e = head[u]; e; e = e->next) {
        if (e->to == v) return e;
    }
    return nullptr;
}

const Edge* Graph::findEdge(int u, int v) const {
    return findEdgeMutable(u, v);
}

void Graph::link(int u, int v, int w) {  // append at tail (keeps insertion order)
    Edge* e = new Edge{v, w, false, nullptr};
    if (!head[u]) {
        head[u] = e;
        return;
    }
    Edge* t = head[u];
    while (t->next) t = t->next;
    t->next = e;
}

void Graph::unlink(int u, int v) {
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

void Graph::clear() {
    for (auto& h : head) {
        while (h) {
            Edge* n = h->next;
            delete h;
            h = n;
        }
    }
    head.clear();
    name.clear();
    kind.clear();
    alive.clear();
    coordX.clear();
    coordY.clear();
    coordAssigned.clear();
}

int Graph::activeCount() const {
    int c = 0;
    for (char a : alive) c += a ? 1 : 0;
    return c;
}

int Graph::edgeCount() const {
    int c = 0;
    for (int u = 0; u < size(); u++) {
        if (alive[u]) {
            for (Edge* e = head[u]; e; e = e->next) c++;
        }
    }
    return c / 2;
}

int Graph::blockedCount() const {
    int c = 0;
    for (int u = 0; u < size(); u++) {
        if (alive[u]) {
            for (Edge* e = head[u]; e; e = e->next) {
                if (e->blocked) c++;
            }
        }
    }
    return c / 2;
}

int Graph::degree(int u) const {
    if (!isAlive(u)) return 0;
    int c = 0;
    for (Edge* e = head[u]; e; e = e->next) c++;
    return c;
}

int Graph::weight(int u, int v) const {
    const Edge* e = findEdge(u, v);
    return e ? e->w : INF;
}

bool Graph::isBlocked(int u, int v) const {
    const Edge* e = findEdge(u, v);
    return e ? e->blocked : false;
}

int Graph::idOf(const std::string& q) const {
    std::string l = lower(q);
    for (int i = 0; i < size(); i++) {
        if (alive[i] && lower(name[i]) == l) return i;
    }
    return -1;
}

ResolveResult Graph::resolve(const std::string& input) const {
    ResolveResult res;
    std::string s = trim(input);
    res.query = s;
    if (s.empty()) {
        res.status = ResolveStatus::NotFound;
        return res;
    }

    bool allDigits = std::all_of(s.begin(), s.end(), [](unsigned char c) {
        return std::isdigit(c) != 0;
    });
    if (allDigits) {
        try {
            int id = std::stoi(s);
            if (isAlive(id)) {
                res.id = id;
                res.status = ResolveStatus::Ok;
                return res;
            }
        } catch (const std::out_of_range&) {
            // Fall through to BadId
        } catch (const std::invalid_argument&) {
            // Fall through to BadId
        }
        res.status = ResolveStatus::BadId;
        return res;
    }

    int ex = idOf(s);
    if (ex >= 0) {
        res.id = ex;
        res.status = ResolveStatus::Ok;
        return res;
    }

    std::string l = lower(s);
    std::vector<int> sub;
    for (int i = 0; i < size(); i++) {
        if (alive[i] && lower(name[i]).find(l) != std::string::npos) {
            sub.push_back(i);
        }
    }
    if (sub.size() == 1) {
        res.id = sub[0];
        res.status = ResolveStatus::Ok;
        return res;
    }
    if (sub.size() > 1) {
        res.status = ResolveStatus::Ambiguous;
        res.suggestions = sub;
        return res;
    }

    int best = -1;
    int bd = 4;
    for (int i = 0; i < size(); i++) {
        if (alive[i]) {
            int d = editDistance(l, lower(name[i]));
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    }
    res.status = ResolveStatus::NotFound;
    if (best >= 0) res.suggestions.push_back(best);
    return res;
}

int Graph::addLocation(const std::string& n, const std::string& k, double xVal, double yVal) {
    std::string trimmedName = trim(n);
    std::string trimmedKind = trim(k);
    if (trimmedName.empty() || idOf(trimmedName) >= 0) return -1;

    name.push_back(trimmedName);
    kind.push_back(trimmedKind.empty() ? "General" : trimmedKind);
    head.push_back(nullptr);
    alive.push_back(1);

    if (std::isfinite(xVal) && std::isfinite(yVal) && xVal >= 0.0 && yVal >= 0.0) {
        coordX.push_back(clamp01(xVal));
        coordY.push_back(clamp01(yVal));
        coordAssigned.push_back(1);
    } else {
        coordX.push_back(0.5);
        coordY.push_back(0.5);
        coordAssigned.push_back(0);
    }
    return size() - 1;
}

bool Graph::updateLocation(int id,
                           const std::string* newName,
                           const std::string* newKind,
                           const double* newX,
                           const double* newY) {
    if (!isAlive(id)) return false;

    if (newName != nullptr) {
        std::string trimmed = trim(*newName);
        if (trimmed.empty()) return false;
        int existing = idOf(trimmed);
        if (existing >= 0 && existing != id) return false;
        name[id] = trimmed;
    }
    if (newKind != nullptr) {
        std::string trimmed = trim(*newKind);
        kind[id] = trimmed.empty() ? "General" : trimmed;
    }
    if (newX != nullptr && std::isfinite(*newX)) {
        coordX[id] = clamp01(*newX);
        coordAssigned[id] = 1;
    }
    if (newY != nullptr && std::isfinite(*newY)) {
        coordY[id] = clamp01(*newY);
        coordAssigned[id] = 1;
    }
    return true;
}

bool Graph::setCoords(int id, double xVal, double yVal) {
    if (!isAlive(id) || !std::isfinite(xVal) || !std::isfinite(yVal)) return false;
    coordX[id] = clamp01(xVal);
    coordY[id] = clamp01(yVal);
    coordAssigned[id] = 1;
    return true;
}

bool Graph::addPath(int u, int v, int w) {
    if (!isAlive(u) || !isAlive(v) || u == v || w <= 0) return false;
    Edge* e = findEdgeMutable(u, v);
    if (e) {  // update weight if it already exists
        e->w = w;
        findEdgeMutable(v, u)->w = w;
    } else {
        link(u, v, w);
        link(v, u, w);
    }
    return true;
}

bool Graph::removePath(int u, int v) {
    if (!isAlive(u) || !isAlive(v) || !findEdgeMutable(u, v)) return false;
    unlink(u, v);
    unlink(v, u);
    return true;
}

bool Graph::removeLocation(int u) {
    if (!isAlive(u)) return false;
    while (head[u]) removePath(u, head[u]->to);
    alive[u] = 0;
    return true;
}

int Graph::toggleBlock(int u, int v) {
    Edge* a = isAlive(u) && isAlive(v) ? findEdgeMutable(u, v) : nullptr;
    if (!a) return -1;
    a->blocked = !a->blocked;
    findEdgeMutable(v, u)->blocked = a->blocked;
    return a->blocked ? 1 : 0;
}

void Graph::autoLayout(bool onlyMissing) {
    std::vector<int> ids;
    for (int i = 0; i < size(); i++) {
        if (alive[i]) ids.push_back(i);
    }
    if (ids.empty()) return;

    std::vector<int> movable;
    if (onlyMissing) {
        for (int id : ids) {
            if (!coordAssigned[id]) movable.push_back(id);
        }
        if (movable.empty()) return;
    } else {
        movable = ids;
    }

    const double pi = 3.14159265358979323846;
    if (!onlyMissing) {
        double radius = ids.size() == 1 ? 0.0 : 0.34;
        for (std::size_t idx = 0; idx < ids.size(); idx++) {
            double ang = (2.0 * pi * static_cast<double>(idx)) / static_cast<double>(ids.size());
            coordX[ids[idx]] = 0.5 + radius * std::cos(ang);
            coordY[ids[idx]] = 0.5 + radius * std::sin(ang);
        }
    } else {
        // Seed missing vertices near centroid of anchored nodes with deterministic spread.
        double cx = 0.0;
        double cy = 0.0;
        int anchored = 0;
        for (int id : ids) {
            if (coordAssigned[id]) {
                cx += coordX[id];
                cy += coordY[id];
                anchored++;
            }
        }
        if (anchored > 0) {
            cx /= anchored;
            cy /= anchored;
        } else {
            cx = 0.5;
            cy = 0.5;
        }
        for (std::size_t idx = 0; idx < movable.size(); idx++) {
            double ang = (2.0 * pi * static_cast<double>(idx)) / static_cast<double>(movable.size());
            double rad = (anchored == 0 && movable.size() == 1) ? 0.0 : 0.16;
            coordX[movable[idx]] = clampLayout(cx + rad * std::cos(ang));
            coordY[movable[idx]] = clampLayout(cy + rad * std::sin(ang));
        }
    }

    int n = static_cast<int>(ids.size());
    if (n == 1) {
        coordX[ids[0]] = 0.5;
        coordY[ids[0]] = 0.5;
        coordAssigned[ids[0]] = 1;
        return;
    }

    double area = 0.65;
    double k = std::sqrt(area / static_cast<double>(n));
    const int iterations = 180;
    std::vector<double> dx(size(), 0.0);
    std::vector<double> dy(size(), 0.0);

    for (int it = 0; it < iterations; it++) {
        for (int id : movable) {
            dx[id] = 0.0;
            dy[id] = 0.0;
        }

        // Pairwise repulsion from all alive nodes onto movable nodes
        for (int u : movable) {
            for (int v : ids) {
                if (u == v) continue;
                double vx = coordX[u] - coordX[v];
                double vy = coordY[u] - coordY[v];
                double dist = std::sqrt(vx * vx + vy * vy);
                if (dist < 1e-4) {
                    vx = 0.01 * ((u % 3) - 1);
                    vy = 0.01 * ((v % 3) - 1);
                    if (vx == 0.0 && vy == 0.0) vx = 0.01;
                    dist = std::sqrt(vx * vx + vy * vy);
                }
                double force = (k * k) / dist;
                dx[u] += (vx / dist) * force;
                dy[u] += (vy / dist) * force;
            }
        }

        // Edge attraction toward neighbours
        for (int u : movable) {
            for (const Edge* e = head[u]; e; e = e->next) {
                int v = e->to;
                if (!isAlive(v)) continue;
                double vx = coordX[u] - coordX[v];
                double vy = coordY[u] - coordY[v];
                double dist = std::sqrt(vx * vx + vy * vy);
                if (dist < 1e-4) continue;
                double force = (dist * dist) / k;
                dx[u] -= (vx / dist) * force;
                dy[u] -= (vy / dist) * force;
            }
        }

        double temp = 0.08 * (1.0 - static_cast<double>(it) / static_cast<double>(iterations)) + 0.002;
        for (int u : movable) {
            // Mild gravity toward center so disconnected nodes don't hug corners
            dx[u] += (0.5 - coordX[u]) * 0.05;
            dy[u] += (0.5 - coordY[u]) * 0.05;

            double disp = std::sqrt(dx[u] * dx[u] + dy[u] * dy[u]);
            if (disp > 1e-6) {
                double step = std::min(disp, temp);
                coordX[u] = clampLayout(coordX[u] + (dx[u] / disp) * step);
                coordY[u] = clampLayout(coordY[u] + (dy[u] / disp) * step);
            }
        }
    }

    if (!onlyMissing && ids.size() > 1) {
        double minX = coordX[ids[0]], maxX = coordX[ids[0]];
        double minY = coordY[ids[0]], maxY = coordY[ids[0]];
        for (int id : ids) {
            minX = std::min(minX, coordX[id]);
            maxX = std::max(maxX, coordX[id]);
            minY = std::min(minY, coordY[id]);
            maxY = std::max(maxY, coordY[id]);
        }
        double spanX = maxX - minX;
        double spanY = maxY - minY;
        for (int id : ids) {
            if (spanX > 1e-4) coordX[id] = 0.08 + ((coordX[id] - minX) / spanX) * 0.84;
            if (spanY > 1e-4) coordY[id] = 0.10 + ((coordY[id] - minY) / spanY) * 0.80;
        }
    }

    for (int id : movable) {
        coordAssigned[id] = 1;
    }
}

void Graph::loadDefault() {
    clear();
    struct LocSpec {
        const char* name;
        const char* kind;
        double x;
        double y;
    };
    // Hand-picked coordinates normalised to [0, 1] matching approximate campus layout & edge lengths
    const LocSpec L[] = {
        {"Main Gate",      "Gate",     0.18, 0.62},
        {"Admin Block",    "Admin",    0.50, 0.28},
        {"Library",        "Academic", 0.48, 0.48},
        {"Canteen",        "Food",     0.38, 0.68},
        {"Lab Complex",    "Academic", 0.24, 0.34},
        {"Auditorium",     "Academic", 0.70, 0.26},
        {"Hostel",         "Hostel",   0.70, 0.84},
        {"Sports Ground",  "Sports",   0.88, 0.50},
        {"Medical Centre", "Medical",  0.08, 0.88},
        {"Parking",        "Parking",  0.12, 0.74},
        {"Innovation Hub", "Academic", 0.34, 0.46},
        {"Mess",           "Food",     0.66, 0.68},
    };
    for (const auto& l : L) addLocation(l.name, l.kind, l.x, l.y);

    struct PathSpec {
        const char* a;
        const char* b;
        int w;
    };
    const PathSpec ps[] = {
        {"Library",        "Canteen",        120},
        {"Library",        "Admin Block",     90},
        {"Canteen",        "Main Gate",      150},
        {"Admin Block",    "Lab Complex",    110},
        {"Main Gate",      "Lab Complex",    200},
        {"Main Gate",      "Parking",         80},
        {"Parking",        "Medical Centre", 100},
        {"Admin Block",    "Auditorium",     140},
        {"Auditorium",     "Sports Ground",  180},
        {"Library",        "Innovation Hub", 130},
        {"Innovation Hub", "Lab Complex",    100},
        {"Canteen",        "Hostel",         250},
        {"Hostel",         "Mess",            60},
        {"Mess",           "Sports Ground",  160},
        {"Canteen",        "Mess",           170},
        {"Hostel",         "Sports Ground",  220},
    };
    for (const auto& p : ps) addPath(idOf(p.a), idOf(p.b), p.w);
}

}  // namespace campus
