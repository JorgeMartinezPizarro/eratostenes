CXX ?= g++
CXXFLAGS_COMMON   := -std=c++20 -Wall -Wextra -pthread
# -static-libgcc/-static-libstdc++ on release and portable (not debug, which
# links the sanitizers' runtime): the binary then runs where the libstdc++ is
# older than the compiler's (e.g. the Docker runtime stage).
STATIC := -static-libgcc -static-libstdc++
SANITIZE := -fsanitize=address,undefined
EXE :=
# Windows (MSYS2 UCRT64 shell, MinGW-w64 GCC): everything linked in
# statically, winpthread too, so the .exe runs on any Windows without
# MSYS2's DLLs; MinGW has no sanitizer runtime, so debug is just -O0 -g.
ifeq ($(OS),Windows_NT)
STATIC := -static
SANITIZE :=
EXE := .exe
endif
CXXFLAGS_RELEASE  := $(CXXFLAGS_COMMON) -O3 -march=native -flto=auto $(STATIC)
CXXFLAGS_PORTABLE := $(CXXFLAGS_COMMON) -O3 $(STATIC)
CXXFLAGS_DEBUG    := $(CXXFLAGS_COMMON) -O0 -g $(SANITIZE)

BIN     := eratostenes$(EXE)
BIN_DEBUG := eratostenes_debug$(EXE)
BIN_COUNT := count$(EXE)
SRC_DIR := src
SRCS    := $(wildcard $(SRC_DIR)/*.cpp)
HEADERS := $(wildcard $(SRC_DIR)/*.hpp)

# One obj/<compiler>/<profile>/ per compiler and build profile: profiles
# differ in flags, and the same checkout is built from WSL (Debian's GCC) and
# from MSYS2 (MinGW GCC), whose objects and LTO bytecode can't be mixed
# ("bytecode stream ... generated with LTO version 16.0 instead of 14.0").
BUILD_TAG := $(shell $(CXX) -dumpmachine)-$(shell $(CXX) -dumpversion)
OBJ_DIR_RELEASE  := obj/$(BUILD_TAG)/release
OBJ_DIR_PORTABLE := obj/$(BUILD_TAG)/portable
OBJ_DIR_DEBUG    := obj/$(BUILD_TAG)/debug

OBJS_RELEASE  := $(SRCS:$(SRC_DIR)/%.cpp=$(OBJ_DIR_RELEASE)/%.o)
OBJS_PORTABLE := $(SRCS:$(SRC_DIR)/%.cpp=$(OBJ_DIR_PORTABLE)/%.o)
OBJS_DEBUG    := $(SRCS:$(SRC_DIR)/%.cpp=$(OBJ_DIR_DEBUG)/%.o)

COMPOSE := docker compose -f docker/docker-compose.yml
# The dev image has no .git: hand the benchmark scripts the host's commit
# (scripts/machine_info.sh prints it above every table).
GIT_DESC := $(shell git describe --always --dirty 2>/dev/null || echo "?")
COMPOSE_ENV := -e ERATOSTENES_COMMIT=$(GIT_DESC)

.PHONY: all portable debug clean fclean re docker run variant \
        test test-count benchmark benchmark-tails benchmark-count benchmark-mini benchmark-ab benchmark-print docker-dev docker-test \
        docker-benchmark docker-benchmark-tails docker-benchmark-mini docker-benchmark-ab \
        docker-benchmark-print

# --- release (default) ---
all: $(BIN) $(BIN_COUNT)

$(BIN): $(OBJS_RELEASE)
	$(CXX) $(CXXFLAGS_RELEASE) -o $@ $(OBJS_RELEASE)

# count: pi(N) by Gourdon's algorithm, or (--lmo, --legendre, --groups) by
# inclusion-exclusion over the primes up to y plus the products of two primes
# above it (src/count/count.cpp), on eratostenes' base-prime sieve. Its own
# program, one file: src/count/ stays out of SRCS.
$(BIN_COUNT): $(SRC_DIR)/count/count.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS_RELEASE) -I$(SRC_DIR) -o $@ $<
ifneq ($(BIN_COUNT),count)
.PHONY: count
count: $(BIN_COUNT)
endif

# A test binary with extra compile flags, for an A/B against the normal one
# (sparse_tier.hpp's ERA_* knobs or any compiler flag). Always rebuilt:
#   make variant DEFS=-DERA_ACT_IDX=0
#   BIN_B=./eratostenes_variant make benchmark-ab
BIN_VARIANT := eratostenes_variant$(EXE)
$(BIN_VARIANT): $(SRC_DIR)/main.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS_RELEASE) $(DEFS) -o $@ $(SRC_DIR)/main.cpp
variant:
	$(MAKE) -B $(BIN_VARIANT) DEFS="$(DEFS)"

$(OBJ_DIR_RELEASE)/%.o: $(SRC_DIR)/%.cpp $(HEADERS) | $(OBJ_DIR_RELEASE)
	$(CXX) $(CXXFLAGS_RELEASE) -c $< -o $@

# --- portable: no -march=native, for a binary you'll copy to another machine ---
portable: $(OBJS_PORTABLE)
	$(CXX) $(CXXFLAGS_PORTABLE) -o $(BIN) $(OBJS_PORTABLE)

$(OBJ_DIR_PORTABLE)/%.o: $(SRC_DIR)/%.cpp $(HEADERS) | $(OBJ_DIR_PORTABLE)
	$(CXX) $(CXXFLAGS_PORTABLE) -c $< -o $@

# --- debug: ASan/UBSan ---
debug: $(OBJS_DEBUG)
	$(CXX) $(CXXFLAGS_DEBUG) -o $(BIN_DEBUG) $(OBJS_DEBUG)

$(OBJ_DIR_DEBUG)/%.o: $(SRC_DIR)/%.cpp $(HEADERS) | $(OBJ_DIR_DEBUG)
	$(CXX) $(CXXFLAGS_DEBUG) -c $< -o $@

$(OBJ_DIR_RELEASE) $(OBJ_DIR_PORTABLE) $(OBJ_DIR_DEBUG):
	mkdir -p $@

clean:
	rm -f $(BIN_VARIANT); rm -rf obj

fclean: clean
	rm -f $(BIN) $(BIN_DEBUG) $(BIN_COUNT)

re: fclean all

docker:
	$(COMPOSE) build eratostenes dev

# Runs the binary inside the image. Every option goes in ARGS (see --help).
# Example: make run ARGS="1e10 -t 8"
# Example: make run ARGS="1e15 --start 990e12 --debug-idle"
run:
	$(COMPOSE) run --rm eratostenes $(ARGS)

# Correctness against primecount: counts, tails, --print output, argument
# errors (scripts/test.sh). THREADS=N fixes the thread count.
test: $(BIN) $(BIN_COUNT)
	./scripts/test.sh

# count term by term (scripts/test_count.sh): its variants (vector paths,
# no hyperbola, other kernels, every size threshold lowered) built side by
# side, each term equal across them and B/Phi0/Sigma equal to primecount's.
# CASES/VARIANTS/THREADS/TERMS/DEEP from the environment.
# Example: CASES="1e23" VARIANTS="default nowalk" TERMS=0 make test-count
test-count:
	bash scripts/test_count.sh

# eratostenes vs primesieve, count mode (scripts/benchmark.sh): the tables
# of docs/BENCHMARK.md and the README. THREADS/SEGMENT/REPS/WARMUP from
# the environment.
benchmark:
	./scripts/benchmark.sh

# Top of the range vs primesieve (scripts/benchmark_tails.sh): the last 1e11
# numbers below 1e13..1e18, same threads for both, counts cross-checked.
# THREADS/REPS/NS/WIDTH/WARMUP from the environment.
# Example: REPS=2 THREADS=2 make benchmark-tails
benchmark-tails: $(BIN)
	bash scripts/benchmark_tails.sh

# count against primecount (scripts/benchmark_count.sh): pi(N) at
# 1e10..1e18, same threads for both, every result cross-checked; a markdown
# table of the mean times. NS/REPS/THREADS/COUNT_ARGS/WARMUP from the
# environment or the command line.
# Example: make benchmark-count NS="1e16 1e17 1e18" REPS=3
benchmark-count: $(BIN_COUNT)
	bash scripts/benchmark_count.sh

# Short diagnosis of a machine (scripts/benchmark_mini.sh): caches per
# sysfs, the automatic choices, and a sweep of segment, sparse cutoff and
# prefetch over the last 1e10 below 1e13, against primesieve.
# N/WIDTH/THREADS/SEGMENTS from the environment.
benchmark-mini: $(BIN)
	bash scripts/benchmark_mini.sh

# Interleaved A/B of two eratostenes runs on the tail of one or more N
# (scripts/benchmark_ab.sh): each side a binary and options; perf stat
# cycles:u/instructions:u where perf is available, wall time otherwise.
#   B="--tune sparse=1/2" make benchmark-ab
#   BIN_A=/tmp/era_A/eratostenes NS="1e15 1e17" make benchmark-ab
# BIN_A/BIN_B/A/B/NS/WIDTH/THREADS/REPS/EVENTS/PERF/WARMUP from the environment.
benchmark-ab: $(BIN)
	bash scripts/benchmark_ab.sh

# --print against primesieve --print (scripts/benchmark_print.sh): to /dev/null,
# to a file and to a file flushed to the disk, both programs run from and
# writing to /tmp; the outputs are compared. NS/TARGETS/THREADS/REPS/DIR from
# the environment.
benchmark-print:
	bash scripts/benchmark_print.sh

# --- the same targets inside Docker (docker/Dockerfile's `dev` stage), built
# with the container's gcc for its CPU. The environment variables above are
# forwarded when set (e.g. THREADS=8 make docker-benchmark).
docker-dev:
	$(COMPOSE) build dev

docker-test: docker-dev
	$(COMPOSE) run --rm -e THREADS dev make test

docker-benchmark: docker-dev
	$(COMPOSE) run --rm -e THREADS -e SEGMENT -e REPS -e WARMUP $(COMPOSE_ENV) dev make benchmark

docker-benchmark-tails: docker-dev
	$(COMPOSE) run --rm -e THREADS -e REPS -e NS -e WIDTH -e SEGMENT -e WARMUP $(COMPOSE_ENV) dev make benchmark-tails

docker-benchmark-mini: docker-dev
	$(COMPOSE) run --rm -e THREADS -e N -e WIDTH -e SEGMENTS $(COMPOSE_ENV) dev make benchmark-mini

docker-benchmark-ab: docker-dev
	$(COMPOSE) run --rm -e THREADS -e N -e NS -e WIDTH -e REPS -e A -e B -e BIN_A -e BIN_B -e EVENTS -e PERF -e WARMUP $(COMPOSE_ENV) dev make benchmark-ab

docker-benchmark-print: docker-dev
	$(COMPOSE) run --rm -e THREADS -e NS -e TARGETS -e REPS -e DIR $(COMPOSE_ENV) dev make benchmark-print
