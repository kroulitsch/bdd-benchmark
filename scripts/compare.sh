#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 2 ]]; then
  echo "Usage: $0 <base_library> <target_library>" >&2
  echo "Example: $0 mata mata_bdd" >&2
  exit 1
fi

LIB1="$1"
LIB2="$2"

CSV1="./results/${LIB1}/results.csv"
CSV2="./results/${LIB2}/results.csv"

for lib in "$LIB1" "$LIB2"; do
  csv="./results/${lib}/results.csv"
  if [[ ! -f "$csv" ]]; then
    ./parse_results.sh "$lib" >/dev/null 2>&1 || true
  fi
  if [[ ! -f "$csv" ]]; then
    echo "Error: Missing input CSV '$csv' (run './run.sh $lib' first)." >&2
    exit 1
  fi
done

TMP_TABLE="$(mktemp)"
trap 'rm -f "$TMP_TABLE"' EXIT

echo "Testcase,${LIB1}_Nodes,${LIB1}_Time(ms),|,${LIB2}_Nodes,${LIB2}_Time(ms),|,Nodes_Diff,Ratio,Status" > "$TMP_TABLE"

join -t, <(tail -n +2 "$CSV1" | sort) <(tail -n +2 "$CSV2" | sort) | while IFS=, read -r test_name n1 t1 n2 t2; do
  if [[ "$n1" =~ ^[0-9]+$ && "$n2" =~ ^[0-9]+$ ]]; then
    nodes_diff=$((n1 - n2))
  else
    nodes_diff="N/A"
  fi

  if [[ "$t1" =~ ^[0-9]+$ && "$t2" =~ ^[0-9]+$ ]]; then
    read -r ratio status <<< "$(awk -v t1="$t1" -v t2="$t2" '
      BEGIN {
        diff = (t1 > t2) ? (t1 - t2) : (t2 - t1)
        if (diff <= 10 || t1 == t2) {
          printf "1.0x SAME"
        } else if (t1 < t2) {
          denom = (t1 == 0) ? 1 : t1
          printf "%.1fx FASTER", t2 / denom
        } else {
          denom = (t2 == 0) ? 1 : t2
          printf "%.1fx SLOWER", t1 / denom
        }
      }')"
  else
    ratio="N/A"
    status="N/A"
  fi

  echo "${test_name},${n1},${t1},|,${n2},${t2},|,${nodes_diff},${ratio},${status}" >> "$TMP_TABLE"
done

LINE="==========================================================================================================="
echo "$LINE"
echo " Comparison: $LIB1 (baseline) vs $LIB2"
echo "$LINE"
column -t -s, -R 2,3,5,6,8,9 "$TMP_TABLE"
echo "$LINE"