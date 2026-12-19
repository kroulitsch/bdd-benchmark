# BDD Benchmark Suite

Benchmarking suite for evaluating BDD libraries (Mata, CUDD, OxiDD, LibBDD, Adiar).

## Requirements

- **Compiler:** `g++-14`
- **Build tools:** CMake, Make
- **CLI utilities:** `jq`, `awk`, `column`

## Quick Start

```bash
# Configure (Release, GCC 14) and build all benchmarks into bin/
make config
make build

# Run all configured libraries (mata, cudd, oxidd, libbdd, adiar)
make run

# Compare Mata against the average/median of other libraries
make compare
```

## Makefile Targets

| Target | Description |
| :--- | :--- |
| `make config` | Configure CMake build (`CXX=g++-14`, `Release`). |
| `make build` | Build benchmarks in parallel (`-j4`) into `bin/`. |
| `make r-<lib>` | Run all benchmarks for `<lib>` and save JSON/CSV to `results/<lib>/`. |
| `make res-<lib>` | Parse existing JSON results and print the summary table for `<lib>`. |
| `make c-<lib>` | Compare `mata` (baseline) against `<lib>`. |
| `make run` | Run benchmarks for `mata`, `cudd`, `oxidd`, `libbdd`, and `adiar`. |
| `make compare` | Run missing benchmarks and compare `mata` against the other libraries. |
| `make clean-build` | Remove `build/` and Mata binaries (`bin/mata*`). |
| `make clean-results` | Remove all generated results (`results/`). |
| `make clean-results-<lib>` | Remove results for a specific library (`results/<lib>/`). |
| `make clean` | Clean build directory, Mata binaries, and all results. |

## Direct Script Usage

```bash
./scripts/run.sh <lib>
./scripts/parse_results.sh <lib>
./scripts/compare.sh <base_lib> <target_lib>
./scripts/compare_avg.sh <base_lib> <lib1> [lib2 ...]
```

## Output Structure

All outputs are stored under `./results/<lib>/`:
- `*.json` – raw benchmark output
- `results.csv` – parsed summary (`Testcase,Nodes,Time(ms)`)

## Known Issues

- **CUDD `game-of-life` runtime:** The `game-of-life` benchmark with CUDD takes ~5 seconds, whereas all other libraries complete it in ~30 ms. This is likely a bug or performance anomaly in the CUDD benchmark/implementation.