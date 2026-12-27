#!/usr/bin/env bash
set -uo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: $0 <library> [runs]" >&2
  exit 1
fi

LIB_ARG="$1"
RUNS="${2:-1}"
WARMUP=0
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

check_cancel() {
  local key=""
  if read -r -t 0.1 -n 1 -s key 2>/dev/null; then
    if [[ "$key" == "c" || "$key" == "C" ]]; then
      cleanup
    fi
  fi
}

trap cleanup SIGINT SIGTERM

ulimit -v "$VIRTUAL_MEM_KB"

case "$LIB_ARG" in
  cudd|cal|sylvan|oxidd) SUFFIX="bcdd" ;;
  *)                     SUFFIX="bdd" ;;
esac

echo "======================================================"
echo " Library : $LIB_ARG (BASIC, suffix: *_$SUFFIX)"
echo " Runs    : $WARMUP warmup + $RUNS measured"
echo " Memory  : ${MEM_LIMIT_MB} MB (virtual limit: 12 GB)"
echo " Timeout : $TIMEOUT_VAL"
echo " Output  : $OUT_DIR"
echo "======================================================"

shopt -s nullglob

for binary in "$BIN_DIR"/${LIB_ARG}_*_${SUFFIX}; do
  check_cancel

  filename="$(basename "$binary")"
  [[ -f "$binary" && -x "$binary" ]] || continue

  params=""
  case "$filename" in
    *"_apply_"*)        params="-f $BENCH_DIR/apply/x255.bdd -f $BENCH_DIR/apply/x0_xnor_x1.bdd -o or" ;;
    *"_cnf_"*)          params="-f $BENCH_DIR/cnf/sample.cnf" ;;
    *"_game-of-life_"*) params="-n 4 -n 3 -s none" ;;
    *"_hamiltonian_"*)  params="-n 5 -n 4 -e binary" ;;
    *"_mcnet_"*)        params="-f $BENCH_DIR/mcnet/pyboolnet.b.sbml -a reachable" ;;
    *"_picotrav_"*)     params="-f $BENCH_DIR/picotrav/not_b.blif -o df_level" ;;
    *"_qbf_"*)          params="-f $BENCH_DIR/qbf/example_b.exists.qcir -o df" ;;
    *"_queens_"*)       params="-n 8" ;;
    *"_relprod_"*)      params="-r $BENCH_DIR/relprod/merge/relation.bdd -s $BENCH_DIR/relprod/merge/states_all.bdd -o prev" ;;
    *"_tic-tac-toe_"*)  params="-n 20" ;;
  esac

  [[ -n "$params" ]] || continue

  printf "  %-35s " "$filename"

  if [[ "$WARMUP" -gt 0 ]]; then
    timeout "$TIMEOUT_VAL" "$binary" -M "$MEM_LIMIT_MB" $params >/dev/null 2>&1 || true
    check_cancel
  fi

  ok=1
  status=0
  t_start=$(date +%s%N)
  for ((r = 1; r <= RUNS; r++)); do
    out_file="$OUT_DIR/${filename}.run${r}.json"
    timeout "$TIMEOUT_VAL" "$binary" -M "$MEM_LIMIT_MB" $params > "$out_file" 2>/dev/null &
    wait $!
    status=$?
    if [[ $status -ne 0 ]]; then
      ok=0
      break
    fi
  done
  t_end=$(date +%s%N)
  elapsed_ms=$(( (t_end - t_start) / 1000000 ))

  if [[ $ok -eq 1 ]]; then
    cp -f "$OUT_DIR/${filename}.run${RUNS}.json" "$OUT_DIR/${filename}.json"
    echo "$elapsed_ms" > "$OUT_DIR/${filename}.wall_ms"
    echo -e "\e[32m[OK]\e[0m (${elapsed_ms} ms total for $RUNS runs)"
  elif [[ $status -eq 124 ]]; then
    echo -e "\e[33m[TIMEOUT]\e[0m"
  else
    echo -e "\e[31m[FAIL: $status]\e[0m"
  fi
done

echo "======================================================"
echo " Done. Results saved to $OUT_DIR"

if [[ -x "./scripts/parse_results.sh" ]]; then
  ./scripts/parse_results.sh "$LIB_ARG"
elif [[ -x "./parse_results.sh" ]]; then
  ./parse_results.sh "$LIB_ARG"
fi