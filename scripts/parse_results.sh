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

echo "Testcase,Nodes,Time(ms)" > "$CSV_FILE"

shopt -s nullglob
for f in "${OUT_DIR}"/*.json; do
  [[ -s "$f" ]] || continue

  filename="$(basename "$f" .json)"
  test_name="${filename#${LIB_ARG}_}"
  test_name="${test_name%_bdd}"

  # Strip trailing commas that break strict JSON parsers
  clean_json="$(sed -E ':a;N;$!ba;s/,([[:space:]]*[}\]])/\1/g' "$f")"

  time_ms="$(printf '%s' "$clean_json" | jq -r '.benchmark."total time (ms)" // .benchmark.reachable."time (ms)" // empty' 2>/dev/null || true)"
  if [[ -z "$time_ms" || "$time_ms" == "null" ]]; then
    time_ms="$(grep -E '"total time \(ms\)"|"time \(ms\)"' "$f" | tail -n 1 | sed -E 's/.*:[[:space:]]*([0-9]+).*/\1/' || true)"
    [[ -z "$time_ms" ]] && time_ms="N/A"
  fi

  nodes="$(printf '%s' "$clean_json" | jq -r '
    (.benchmark // {}) | del(.inputs, .rebuild) |
    [
      .. | objects |
      (
        ."size[sum] (nodes)" //
        ."size[max] (nodes)" //
        ."final size (nodes)" //
        ."size (nodes)" //
        ."size"
      )
    ] | map(select(. != null)) | last // empty
  ' 2>/dev/null || true)"

  if [[ -z "$nodes" || "$nodes" == "null" ]]; then
    nodes="$(grep -E '"size\[sum\] \(nodes\)"|"size\[max\] \(nodes\)"|"final size \(nodes\)"|"size \(nodes\)"|"size"' "$f" | tail -n 1 | sed -E 's/.*:[[:space:]]*([0-9]+).*/\1/' || true)"
    [[ -z "$nodes" ]] && nodes="N/A"
  fi

  echo "${test_name},${nodes},${time_ms}" >> "$CSV_FILE"
done

echo "=============================="
echo " Results for: $LIB_ARG"
column -t -s, -R 2,3 "$CSV_FILE"
echo "=============================="