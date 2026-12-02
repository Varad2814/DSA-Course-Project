# Campus Navigator

A modular C++17 graph algorithms and campus routing application with both an interactive terminal CLI and a browser-based web UI served over HTTP/JSON.

Built as a Data Structures & Algorithms course project using **hand-written core data structures** (`Graph` with singly linked adjacency lists, array-based binary `MinHeap`, and `DSU` with path compression + union by rank) and zero external framework dependencies.

---

## Architecture

```text
                  +-------------------------------+
                  |            web/               |
                  |  index.html, style.css, app.js|
                  +---------------+---------------+
                                  | HTTP / JSON (127.0.0.1:8080)
                                  v
+------------------+      +-------+---------------+
|      cli/        |      |       server/         |
|  main.cpp        |      |  server.cpp           |
|  render.h / .cpp |      |  (cpp-httplib + json) |
+--------+---------+      +-------+---------------+
         |                        |
         +-----------+------------+
                     |
                     v
+-------------------------------------------------+
|                     core/                       |
|  Zero <iostream>, zero sleeps, zero ANSI codes  |
|                                                 |
|  types.h       INF, Edge, TraceStep, results    |
|  minheap.h     Hand-written binary MinHeap      |
|  dsu.h         Hand-written Disjoint Set Union  |
|  util.h/.cpp   lower, trim, split, editDist,eta |
|  graph.h/.cpp  Linked-list Graph, resolve,      |
|                stable IDs, coords, autoLayout   |
|  algorithms.*  BFS, DFS, Dijkstra + trace,      |
|                Floyd-Warshall, allPaths,        |
|                Held-Karp TSP, nearest, Tarjan,  |
|                Kruskal MST                      |
|  storage.*     5-field & legacy 3-field load,   |
|                save, Graphviz DOT export        |
+-------------------------------------------------+

legacy/campus_nav.cpp   Original single-file version
tests/baseline.txt      Captured CLI baseline for parity diff
tests/test_core.cpp     C++ unit tests (incl. blocked-edge test)
tests/run_tests.sh      Shell verification script
third_party/            Vendored httplib.h & json.hpp
```

---

## Data Structures & Algorithms

- **Graph (`core/graph.h`)**: Vector of vertices (`name`, `kind`, `x`, `y`, `alive`) where each vertex points to a singly linked list of heap-allocated `Edge*` nodes. Deleted locations are tombstoned (`alive[u] = 0`) so vertex IDs remain stable across CLI and UI sessions.
- **MinHeap (`core/minheap.h`)**: Array-backed binary min-heap used by Dijkstra (`O((V + E) log V)`).
- **DSU (`core/dsu.h`)**: Disjoint Set Union with path compression and union by rank used by Kruskal's MST.
- **Algorithms (`core/algorithms.h`)**:
  - **BFS & DFS** (recursive + explicit-stack iterative parity check) with step-by-step `TraceStep` snapshots.
  - **Dijkstra** with step-by-step distance relaxation traces, **Fewest Hops (BFS)**, **First Found (DFS)**, and **All Simple Routes** backtracking (capped at `200,000` routes; API returns top 20 + `totalRoutes` + `capped`).
  - **Floyd–Warshall** all-pairs shortest distances.
  - **Held–Karp Bitmask DP** multi-stop trip planner (TSP up to 12 stops, optional return to start).
  - **Nearest Facility** search by category via Dijkstra.
  - **Campus Analytics**: connected components, density, average degree, busiest hub, Tarjan bridges & articulation points, Kruskal MST.
    - *Blocked-edge cycle fix*: `analytics()` preserves legacy `V`, `E` (including blocked paths), `density`, `avgDegree`, and `hubId` for strict baseline parity, while also reporting `activeEdges` (`E - blockedEdges`) and `blockedEdges`. Independent cycles are computed from unblocked edges (`cycles = activeEdges - V + components`) so blocked edges do not inflate cycle counts when components are computed on unblocked edges.

---

## Building & Running

All targets compile cleanly under C++17 with `-Wall -Wextra -Wpedantic`.

### Windows (MSYS2 UCRT64 / MinGW-w64)

Ensure `C:\msys64\ucrt64\bin` is ahead of any legacy MinGW installation on `PATH`. The Windows build defines `_WIN32_WINNT=0x0A00` and links `-lws2_32 -lwsock32` for `cpp-httplib`.

**Using `mingw32-make`:**
```powershell
mingw32-make all
.\test_core.exe
.\campus_cli.exe       # Terminal CLI (options 0–17)
.\campus_server.exe    # Web server at http://127.0.0.1:8080
```

**Using CMake:**
```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
ctest --test-dir build --output-on-failure
.\build\campus_cli.exe
.\build\campus_server.exe
```

> **Note on Sanitizers (Windows):** AddressSanitizer / UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`) are not available on Windows MinGW GCC, so sanitizer verification is skipped on Windows while keeping `-Wall -Wextra -Wpedantic` completely clean.

### Linux

**Using `make`:**
```bash
make all
./test_core
./campus_cli
./campus_server
```

**Using CMake:**
```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

**Optional ASan/UBSan run (Linux/WSL):**
```bash
g++ -std=c++17 -g -O1 -fsanitize=address,undefined -Wall -Wextra -Wpedantic -I. \
  core/util.cpp core/graph.cpp core/algorithms.cpp core/storage.cpp \
  cli/render.cpp cli/main.cpp -o campus_cli_asan
printf "17\n15\n0\n" | ./campus_cli_asan
```

### macOS

```bash
make all       # or: cmake -S . -B build && cmake --build build
./test_core
./campus_cli
./campus_server
```

--- 

--- TO Run on powershell ... 
 $env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
.\campus_server.exe 

Use |^ that 
---

## Save File Format

- **Locations:** `L|name|category|x|y` (`x`, `y` normalized in `[0, 1]`). Legacy 3-field lines (`L|name|category`) are still accepted by `loadGraph()` and automatically placed via force-directed `autoLayout(true)`.
- **Paths:** `P|nameA|nameB|metres|blocked(0/1)`.
- **Filename safety:** In the HTTP API (`POST /api/save`, `POST /api/load`), filenames are restricted to `[A-Za-z0-9._-]` (no slashes, no `..`, no absolute paths) and stored under `data/` (default `campus.txt`). The terminal CLI retains unrestricted file paths for backwards compatibility.

---

## HTTP API Reference (`127.0.0.1:8080`)

| Method | Endpoint | Request Body / Query | Description |
| --- | --- | --- | --- |
| `GET` | `/api/graph` | — | Full graph (`locations`, `paths`, `stats`) |
| `POST` | `/api/location` | `{name, kind, x?, y?}` | Add location (`201`, auto-layout if `x,y` omitted) |
| `PATCH` | `/api/location/:id` | `{x?, y?, name?, kind?}` | Update coordinates, name, or category |
| `DELETE` | `/api/location/:id` | — | Tombstone location and unlink incident paths |
| `POST` | `/api/path` | `{a, b, w}` | Add or update bidirectional path weight (`w > 0`) |
| `DELETE` | `/api/path` | `{a, b}` or `?a=..&b=..` | Remove path between `a` and `b` |
| `POST` | `/api/path/block` | `{a, b}` | Toggle blocked flag on path |
| `GET` | `/api/bfs` | `?start=ID` | Run BFS (`order`, `level`, `queueSnapshots`, `trace`) |
| `GET` | `/api/dfs` | `?start=ID` | Run DFS (`recursiveOrder`, `iterativeOrder`, `same`, `trace`) |
| `GET` | `/api/route` | `?from=ID&to=ID` | Dijkstra + BFS + DFS + top 20 `allRoutes`, `totalRoutes`, `capped`, `trace` |
| `POST` | `/api/trip` | `{start, stops:[ids], returnToStart}` | Held–Karp TSP multi-stop tour (max 12 stops) |
| `GET` | `/api/nearest` | `?from=ID&category=X` | Top 3 nearest reachable locations of category `X` |
| `GET` | `/api/analytics` | — | Components, `activeEdges`, `blockedEdges`, `cycles`, bridges, articulation points, MST |
| `GET` | `/api/allpairs` | — | Direct adjacency matrix + Floyd–Warshall shortest distances |
| `POST` | `/api/save` | `{file}` | Save graph to `data/<file>` (default `campus.txt`) |
| `POST` | `/api/load` | `{file}` | Load graph from `data/<file>` (supports 3- or 5-field `L\|`) |
| `GET` | `/api/export/dot` | — | Export Graphviz `.dot` text (`text/plain`) |
| `POST` | `/api/reset` | — | Reset graph to default 12-node campus |
| `GET` | `/api/resolve` | `?q=text` | Fuzzy / ID / prefix location resolver (`Ok`, `Ambiguous`, `NotFound`, `BadId`) |
