#ifndef CAMPUS_NAV_CORE_STORAGE_H
#define CAMPUS_NAV_CORE_STORAGE_H

#include "core/graph.h"

#include <string>

namespace campus {

bool saveGraph(const Graph& g, const std::string& filename);
bool loadGraph(Graph& g, const std::string& filename);
std::string toDotString(const Graph& g);
bool exportDot(const Graph& g, const std::string& filename);

}  // namespace campus

#endif  // CAMPUS_NAV_CORE_STORAGE_H
