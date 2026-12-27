#!/usr/bin/env bash
set -uo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: $0 <library> [runs]" >&2
  exit 1
fi

LIB_ARG="$1"
RUNS="${2:-3}"
WARMUP=1
BIN_DIR="./bin"
OUT_DIR="./results_advanced/${LIB_ARG}"
BENCH_DIR="./benchmarks"

MEM_LIMIT_MB=2500
VIRTUAL_MEM_KB=12582912 # 12 GB
TIMEOUT_VAL="300s"      # 5 minutes

mkdir -p "$OUT_DIR"

CURRENT_PID=""

cleanup() {
  trap - SIGINT SIGTERM
  echo -e "\n\e[31m[ABORTED]\e[0m Terminating running benchmark processes..." >&2
  if [[ -n "$CURRENT_PID" ]]; then
    kill -9 -- -"$CURRENT_PID" 2>/dev/null || kill -9 "$CURRENT_PID" 2>/dev/null || true
  fi
  pkill -9 -f "^${BIN_DIR}/${LIB_ARG}_" 2>/dev/null || true
  exit 130
}

check_cancel() {
  local key=""
  if read -r -t 0.1 -n 1 -s key 2>/dev/null; then
    if [[ "$key" == "c" || "$key" == "C" ]]; then
      echo -e "\n\e[33m[STOPPED]\e[0m" >&2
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
echo " Library : $LIB_ARG (ADVANCED, suffix: *_$SUFFIX)"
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
    *"_apply_"*)        params="-f $BENCH_DIR/apply/078_v_Cell_B_EBOV.bdd -f $BENCH_DIR/apply/078_v_Cell_B_HIV.bdd -o or" ;;
    *"_cnf_"*)          params="-f $BENCH_DIR/cnf/mc2022_track1_000.cnf" ;;
    *"_game-of-life_"*) params="-n 5 -n 4 -s none" ;;
    *"_hamiltonian_"*)  params="-n 6 -n 5 -e binary" ;;
    *"_mcnet_"*)        params="-f $BENCH_DIR/mcnet/covid.sbml -a reachable" ;;
    *"_picotrav_"*)     params="-f $BENCH_DIR/picotrav/voter.blif -o df_level" ;;
    *"_qbf_"*)          params="-f $BENCH_DIR/qbf/NPN6_030ede30f2fcdb19_len_7.qcir -o df" ;;
    *"_queens_"*)       params="-n 12" ;;
    *"_relprod_"*)      params="-r $BENCH_DIR/relprod/2023__EisenbergMcGuire__eisenberg-mcguire_04/relation.bdd -s $BENCH_DIR/relprod/2023__EisenbergMcGuire__eisenberg-mcguire_04/states_all.bdd -o prev" ;;
    *"_tic-tac-toe_"*)  params="-n 30" ;;
  esac

  [[ -n "$params" ]] || continue

  printf "  %-35s " "$filename"

  ok=1
  status=0

  if [[ "$WARMUP" -gt 0 ]]; then
    timeout --preserve-status "$TIMEOUT_VAL" "$binary" -M "$MEM_LIMIT_MB" $params >/dev/null 2>&1 &
    CURRENT_PID=$!
    wait "$CURRENT_PID"
    status=$?
    CURRENT_PID=""
    if [[ $status -ne 0 ]]; then
      ok=0
    fi
    check_cancel
  fi

  if [[ $ok -eq 1 ]]; then
    for ((r = 1; r <= RUNS; r++)); do
      check_cancel
      out_file="$OUT_DIR/${filename}.run${r}.json"
      timeout --preserve-status "$TIMEOUT_VAL" "$binary" -M "$MEM_LIMIT_MB" $params > "$out_file" 2>/dev/null &
      CURRENT_PID=$!
      wait "$CURRENT_PID"
      status=$?
      CURRENT_PID=""
      if [[ $status -ne 0 ]]; then
        ok=0
        break
      fi
    done
  fi

  if [[ $ok -eq 1 ]]; then
    cp -f "$OUT_DIR/${filename}.run${RUNS}.json" "$OUT_DIR/${filename}.json"
    echo -e "\e[32m[OK]\e[0m ($RUNS runs)"
  elif [[ $status -eq 124 || $status -eq 143 ]]; then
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