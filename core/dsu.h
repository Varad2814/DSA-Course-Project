#ifndef CAMPUS_NAV_CORE_DSU_H
#define CAMPUS_NAV_CORE_DSU_H

#include <utility>
#include <vector>

namespace campus {

// Hand-written Disjoint Set Union with path compression and union by rank.
class DSU {
    std::vector<int> p;
    std::vector<int> r;

public:
    explicit DSU(int n) : p(n), r(n, 0) {
        for (int i = 0; i < n; i++) p[i] = i;
    }

    int find(int x) { return p[x] == x ? x : p[x] = find(p[x]); }

    bool unite(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) return false;
        if (r[a] < r[b]) std::swap(a, b);
        p[b] = a;
        if (r[a] == r[b]) r[a]++;
        return true;
    }
};

}  // namespace campus

#endif  // CAMPUS_NAV_CORE_DSU_H
