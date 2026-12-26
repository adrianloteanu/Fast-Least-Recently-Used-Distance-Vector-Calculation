CXXFLAGS ?= -std=c++14 -O3 -Wall -Wextra
CFLAGS ?= -O3
CORE = ldv_realoc.cpp ldv_suffix.h ldv_variants.h ldv_stream.h ldv_aligned.h ldv_packed.h ldv_analysis.h utils.h
BENCH = bench/wide.h bench/sweep.h bench/guard.h bench/bench.cpp bench/exact.h binary.h $(CORE)
SPLAY_DIR = $(LIBCACHE)/libCacheSim/dataStructure

.PHONY: all clean test unit-test bench bench-splay
all: ldv

ldv: main.cpp binary.h $(CORE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) main.cpp ldv_realoc.cpp $(LDFLAGS) -o $@

ldv-tests: tests/exact.cpp bench/exact.h bench/wide.h $(CORE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/exact.cpp ldv_realoc.cpp $(LDFLAGS) -o $@

ldv-unit: tests/unit.cpp bench/wide.h $(CORE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) tests/unit.cpp ldv_realoc.cpp $(LDFLAGS) -o $@

unit-test: ldv-unit
	./ldv-unit

test: unit-test ldv ldv-tests ldv-locality
	./ldv-tests
	python3 tests/cli.py ./ldv
	python3 tests/locality.py ./ldv-locality

bench: ldv-bench ldv-generate

ldv-bench: $(BENCH)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) bench/bench.cpp ldv_realoc.cpp $(LDFLAGS) -o $@

ldv-events: bench/events.cpp bench/sweep.h bench/guard.h binary.h $(CORE)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< ldv_realoc.cpp $(LDFLAGS) -o $@

ldv-locality: bench/locality.cpp bench/guard.h binary.h ldv_packed.h ldv_stream.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

ldv-compaction-work: bench/compaction_work.cpp bench/guard.h binary.h ldv_stream.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

ldv-work: bench/work.cpp bench/guard.h binary.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

ldv-generate: bench/generate.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

bench-splay: ldv-generate
	@test -f "$(SPLAY_DIR)/splay.c" || { echo 'Set LIBCACHE to a libCacheSim checkout'; exit 1; }
	$(CC) $(CFLAGS) -c "$(SPLAY_DIR)/splay.c" -o ldv-splay.o
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DWITH_LIBCACHE -I"$(SPLAY_DIR)" bench/bench.cpp ldv_realoc.cpp ldv-splay.o $(LDFLAGS) -o ldv-bench-splay

clean:
	rm -f ldv ldv-crossover-work ldv-champsim ldv-locality ldv-compaction-work ldv-events ldv-work ldv-unit ldv-tests ldv-generate ldv-bench ldv-bench-splay ldv-splay.o ldv_test ldv-iaf ldv-serial.cc

# The serial build does not need an OpenMP runtime. Omit its unused include
# from a temporary copy, leaving the upstream checkout untouched.
.PHONY: bench-iaf
bench-iaf:
	@test -f "$(IAF)/bounded_iaf.cc" || { echo 'Set IAF to an Increment-and-Freeze checkout'; exit 1; }
	sed '/^#include <omp.h>/d' "$(IAF)/increment_and_freeze.cc" > ldv-serial.cc
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++17 -Wno-unknown-pragmas -I"$(IAF)" bench/iaf.cpp ldv-serial.cc "$(IAF)/projection.cc" "$(IAF)/bounded_iaf.cc" $(LDFLAGS) -o ldv-iaf
	rm -f ldv-serial.cc

ldv-champsim: bench/champsim.cpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

ldv-crossover-work: bench/crossover_work.cpp bench/guard.h binary.h ldv_stream.h
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $< $(LDFLAGS) -o $@

.PHONY: crossover-test
crossover-test: test ldv-champsim ldv-generate
	python3 tests/crossover.py
