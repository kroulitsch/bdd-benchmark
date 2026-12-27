#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: $0 <library>" >&2
  exit 1
fi

LIB_ARG="$1"
OUT_DIR="./results/${LIB_ARG}"
CSV_FILE="${OUT_DIR}/results.csv"

if [[ ! -d "$OUT_DIR" ]]; then
  echo "Error: Directory '$OUT_DIR' does not exist." >&2
  exit 1
fi

extract_time() {
  local f="$1"
  local clean_json
  clean_json="$(sed -E ':a;N;$!ba;s/,([[:space:]]*[}\]])/\1/g' "$f")"
  local t
  t="$(printf '%s' "$clean_json" | jq -r '.benchmark."total time (ms)" // .benchmark.reachable."time (ms)" // empty' 2>/dev/null || true)"
  if [[ -z "$t" || "$t" == "null" ]]; then
    t="$(grep -E '"total time \(ms\)"|"time \(ms\)"' "$f" | tail -n 1 | sed -E 's/.*:[[:space:]]*([0-9]+(\.[0-9]+)?).*/\1/' || true)"
  fi
  printf '%s' "$t"
}

calc_avg() {
  if [[ $# -eq 0 ]]; then
    echo "N/A"
    return
  fi
  printf '%s\n' "$@" | awk '
    { sum += $1; count++ }
    END {
      if (count == 0) { print "N/A"; exit }
      avg = sum / count
      if (avg == int(avg)) {
        printf "%d\n", avg
      } else {
        printf "%.2f\n", avg
      }
    }'
}

echo "Testcase,Time(ms),Runs" > "$CSV_FILE"

shopt -s nullglob
for f in "${OUT_DIR}"/*.json; do
  [[ -s "$f" ]] || continue

  [[ "$f" == *.run[0-9]*.json ]] && continue

  base="$(basename "$f" .json)"
  test_name="${base#${LIB_ARG}_}"
  test_name="${test_name%_bcdd}"
  test_name="${test_name%_bdd}"

  run_files=("${OUT_DIR}/${base}".run[0-9]*.json)
  times=()
  if [[ ${#run_files[@]} -gt 0 ]]; then
    for rf in "${run_files[@]}"; do
      [[ -s "$rf" ]] || continue
      t="$(extract_time "$rf")"
      [[ -n "$t" && "$t" != "null" ]] && times+=("$t")
    done
  else
    t="$(extract_time "$f")"
    [[ -n "$t" && "$t" != "null" ]] && times+=("$t")
  fi

  time_val="$(calc_avg "${times[@]}")"
  num_runs="${#times[@]}"

  echo "${test_name},${time_val},${num_runs}" >> "$CSV_FILE"
done

echo "=============================="
echo " Results for: $LIB_ARG (avg per run from JSON)"
column -t -s, -R 2,3 "$CSV_FILE"
echo "=============================="