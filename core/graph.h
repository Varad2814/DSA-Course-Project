#ifndef CAMPUS_NAV_CORE_GRAPH_H
#define CAMPUS_NAV_CORE_GRAPH_H

#include "core/types.h"

#include <string>
#include <vector>

namespace campus {

// Campus graph stored as a vector of vertices with singly linked adjacency lists.
// Vertex IDs are monotonically assigned and tombstoned on removal (alive[u] = 0)
// so IDs remain stable for CLI and UI references.
class Graph {
    std::vector<std::string> name;
    std::vector<std::string> kind;
    std::vector<Edge*> head;  // head[u] = first node of u's adjacency linked list
    std::vector<char> alive;
    std::vector<double> coordX;
    std::vector<double> coordY;
    std::vector<char> coordAssigned;

    Edge* findEdgeMutable(int u, int v) const;
    void link(int u, int v, int w);
    void unlink(int u, int v);

public:
    Graph() = default;
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;
    ~Graph() { clear(); }

    void clear();

    int size() const { return static_cast<int>(name.size()); }
    bool isAlive(int i) const { return i >= 0 && i < size() && alive[i]; }
    const std::string& nm(int i) const { return name[i]; }
    const std::string& kd(int i) const { return kind[i]; }
    double x(int i) const { return coordX[i]; }
    double y(int i) const { return coordY[i]; }
    bool hasCoords(int i) const { return isAlive(i) && coordAssigned[i] != 0; }
    const Edge* edges(int u) const { return head[u]; }
    const Edge* findEdge(int u, int v) const;

    int activeCount() const;
    int edgeCount() const;
    int blockedCount() const;
    int degree(int u) const;
    int weight(int u, int v) const;
    bool isBlocked(int u, int v) const;

    // Lookup
    int idOf(const std::string& q) const;
    ResolveResult resolve(const std::string& input) const;

    // Mutation
    int addLocation(const std::string& n, const std::string& k, double x = -1.0, double y = -1.0);
    bool updateLocation(int id,
                        const std::string* newName,
                        const std::string* newKind,
                        const double* newX,
                        const double* newY);
    bool setCoords(int id, double x, double y);
    bool addPath(int u, int v, int w);
    bool removePath(int u, int v);
    bool removeLocation(int u);
    int toggleBlock(int u, int v);  // returns 1 blocked, 0 open, -1 no such path

    // Layout & default data
    void autoLayout(bool onlyMissing = false);
    void loadDefault();
};

}  // namespace campus

#endif  // CAMPUS_NAV_CORE_GRAPH_H
