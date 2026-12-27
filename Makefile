.PHONY: all build config clean clean-build clean-results clean-results-advanced run run-advanced compare verify

LIBS := mata adiar cal cudd libbdd oxidd sylvan

all: config build

config:
	git submodule update --init --recursive
	CXX=g++-14 cmake -B build -DCMAKE_BUILD_TYPE=Release

build:
	@if [ ! -f build/CMakeCache.txt ]; then $(MAKE) config; fi
	cmake --build build -j4 -- --no-print-directory

clean: clean-build clean-results clean-results-advanced

clean-build:
	rm -rf build/
	rm -f bin/*

clean-results:
	rm -rf results/

clean-results-advanced:
	rm -rf results_advanced/

clean-results-%:
	rm -rf results/$*

clean-results-advanced-%:
	rm -rf results_advanced/$*

r-%:
	./scripts/run.sh $*

results/%:
	./scripts/run.sh $*

res-%: results/%
	./scripts/parse_results.sh $*

c-%: results/mata results/%
	./scripts/compare.sh mata $*

run: $(addprefix r-,$(LIBS))

compare: $(addprefix results/,$(LIBS))
	./scripts/compare_avg.sh $(LIBS)

ra-%:
	./scripts/run_advanced.sh $* 1

results_advanced/%:
	./scripts/run_advanced.sh $* 1

run-advanced: $(addprefix ra-,$(LIBS))

verify-%: results/
	./scripts/verify_results.sh $*
