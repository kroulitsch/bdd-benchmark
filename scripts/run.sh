#!/usr/bin/env bash
set -uo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: $0 <library>" >&2
  exit 1
fi

LIB_ARG="$1"
BIN_DIR="./bin"
OUT_DIR="./results/${LIB_ARG}"
BENCH_DIR="./benchmarks"

MEM_LIMIT_MB=8000
VIRTUAL_MEM_KB=12582912 # 12 GB
TIMEOUT_VAL="120s"

mkdir -p "$OUT_DIR"

cleanup() {
  trap - SIGINT SIGTERM
  echo -e "\n\e[31m[ABORTED]\e[0m Terminating running benchmark processes..." >&2
  pkill -9 -f "^${BIN_DIR}/${LIB_ARG}_" 2>/dev/null || true
  pkill -9 timeout 2>/dev/null || true
  exit 130
}

trap cleanup SIGINT SIGTERM

ulimit -v "$VIRTUAL_MEM_KB"

echo "======================================================"
echo " Library : $LIB_ARG"
echo " Memory  : ${MEM_LIMIT_MB} MB (virtual limit: 12 GB)"
echo " Timeout : $TIMEOUT_VAL"
echo " Output  : $OUT_DIR"
echo "======================================================"

shopt -s nullglob

for binary in "$BIN_DIR"/${LIB_ARG}_*_bdd; do
  filename="$(basename "$binary")"

  [[ -f "$binary" && -x "$binary" ]] || continue

  params=""
  case "$filename" in
    *"_apply_"*)       params="-f $BENCH_DIR/apply/x255.bdd -f $BENCH_DIR/apply/x0_xnor_x1.bdd -o or" ;;
    *"_cnf_"*)         params="-f $BENCH_DIR/cnf/sample.cnf" ;;
    *"_game-of-life_"*) params="-n 4 -n 3 -s none" ;;
    *"_hamiltonian_"*) params="-n 5 -n 4 -e binary" ;;
    *"_mcnet_"*)       params="-f $BENCH_DIR/mcnet/pyboolnet.b.sbml -a reachable" ;;
    *"_picotrav_"*)    params="-f $BENCH_DIR/picotrav/not_b.blif -o df_level" ;;
    *"_qbf_"*)         params="-f $BENCH_DIR/qbf/example_b.exists.qcir -o df" ;;
    *"_queens_"*)      params="-n 8" ;;
    *"_relprod_"*)     params="-r $BENCH_DIR/relprod/merge/relation.bdd -s $BENCH_DIR/relprod/merge/states_all.bdd -o prev" ;;
    *"_tic-tac-toe_"*) params="-n 20" ;;
  esac

  [[ -n "$params" ]] || continue

  printf "  %-30s " "$filename"

  timeout "$TIMEOUT_VAL" "$binary" -M "$MEM_LIMIT_MB" $params > "$OUT_DIR/${filename}.json" 2>/dev/null &
  wait $!
  status=$?

  if [[ $status -eq 0 || $status -eq 1 ]]; then
    echo -e "\e[32m[OK]\e[0m"
  elif [[ $status -eq 124 ]]; then
    echo -e "\e[33m[TIMEOUT]\e[0m"
  else
    echo -e "\e[31m[FAIL: $status]\e[0m"
  fi
done

echo "======================================================"
echo " Done. Results saved to $OUT_DIR"

if [[ -x "./parse_results.sh" ]]; then
  ./parse_results.sh "$LIB_ARG"
fi