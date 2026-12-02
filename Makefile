CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -I.

ifeq ($(OS),Windows_NT)
  EXE := .exe
  WIN_LIBS := -lws2_32 -lwsock32
  WIN_DEFS := -D_WIN32_WINNT=0x0A00
  PTHREAD_FLAG := -pthread
else
  EXE :=
  WIN_LIBS :=
  WIN_DEFS :=
  PTHREAD_FLAG := -pthread
endif

CORE_SRCS := core/util.cpp core/graph.cpp core/algorithms.cpp core/storage.cpp
CORE_OBJS := $(CORE_SRCS:.cpp=.o)

CLI_SRCS := cli/render.cpp cli/main.cpp
CLI_OBJS := $(CLI_SRCS:.cpp=.o)

SERVER_SRCS := server/server.cpp
SERVER_OBJS := $(SERVER_SRCS:.cpp=.o)

TEST_SRCS := tests/test_core.cpp
TEST_OBJS := $(TEST_SRCS:.cpp=.o)

CLI_BIN := campus_cli$(EXE)
SERVER_BIN := campus_server$(EXE)
TEST_BIN := test_core$(EXE)

.PHONY: all cli server test clean

all: cli server test

cli: $(CLI_BIN)

server: $(SERVER_BIN)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(CLI_BIN): $(CORE_OBJS) $(CLI_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(SERVER_BIN): $(CORE_OBJS) $(SERVER_OBJS)
	$(CXX) $(CXXFLAGS) $(PTHREAD_FLAG) $^ -o $@ $(WIN_LIBS)

$(TEST_BIN): $(CORE_OBJS) $(TEST_OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@

server/%.o: server/%.cpp
	$(CXX) $(CXXFLAGS) -isystem third_party $(WIN_DEFS) $(PTHREAD_FLAG) -c $< -o $@

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
ifeq ($(OS),Windows_NT)
	@for %%f in ($(subst /,\,$(CORE_OBJS) $(CLI_OBJS) $(SERVER_OBJS) $(TEST_OBJS)) $(CLI_BIN) $(SERVER_BIN) $(TEST_BIN)) do @if exist "%%f" del /Q "%%f"
else
	rm -f $(CORE_OBJS) $(CLI_OBJS) $(SERVER_OBJS) $(TEST_OBJS) $(CLI_BIN) $(SERVER_BIN) $(TEST_BIN)
endif
