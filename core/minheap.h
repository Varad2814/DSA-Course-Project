#ifndef CAMPUS_NAV_CORE_MINHEAP_H
#define CAMPUS_NAV_CORE_MINHEAP_H

#include <cstddef>
#include <utility>
#include <vector>

namespace campus {

// Hand-written array-based binary MinHeap of (key, value) pairs.
class MinHeap {
    std::vector<std::pair<int, int>> a;

public:
    bool empty() const { return a.empty(); }
    std::size_t size() const { return a.size(); }

    void push(std::pair<int, int> x) {
        a.push_back(x);
        std::size_t i = a.size() - 1;
        while (i > 0) {
            std::size_t p = (i - 1) / 2;
            if (!(a[i] < a[p])) break;
            std::swap(a[i], a[p]);
            i = p;
        }
    }

    std::pair<int, int> pop() {
        std::pair<int, int> top = a[0];
        a[0] = a.back();
        a.pop_back();
        std::size_t i = 0;
        std::size_t n = a.size();
        while (true) {
            std::size_t l = 2 * i + 1;
            std::size_t r = l + 1;
            std::size_t m = i;
            if (l < n && a[l] < a[m]) m = l;
            if (r < n && a[r] < a[m]) m = r;
            if (m == i) break;
            std::swap(a[i], a[m]);
            i = m;
        }
        return top;
    }

    const std::vector<std::pair<int, int>>& raw() const { return a; }
};

}  // namespace campus

#endif  // CAMPUS_NAV_CORE_MINHEAP_H
