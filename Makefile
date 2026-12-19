.PHONY: all build config clean clean-build clean-results run compare

all: build

config:
	CXX=g++-14 cmake -B build -DCMAKE_BUILD_TYPE=Release

build:
	@if [ ! -f build/CMakeCache.txt ]; then $(MAKE) config; fi
	cmake --build build -j4 -- --no-print-directory

clean: clean-build clean-results

clean-build:
	rm -rf build/
	rm -f bin/mata*

clean-results:
	rm -rf results/

clean-results-%:
	rm -rf results/$*

r-%:
	./scripts/run.sh $*
	./scripts/parse_results.sh $*

results/%:
	./scripts/run.sh $*

res-%: results/%
	./scripts/parse_results.sh $*

c-%: results/%
	./scripts/compare.sh mata $*

run: r-mata r-cudd r-oxidd r-libbdd r-adiar

compare: results/mata results/cudd results/oxidd results/libbdd results/adiar
	./scripts/compare_avg.sh mata cudd oxidd libbdd adiar