#!/usr/bin/env bash
set -euo pipefail

LIBS=("$@")
if [[ ${#LIBS[@]} -eq 0 ]]; then
  LIBS=(mata cudd oxidd libbdd adiar)
fi

if [[ ${#LIBS[@]} -lt 2 ]]; then
  echo "Usage: $0 <ref_library> <other_library> [other_library ...]" >&2
  exit 1
fi

REF="${LIBS[0]}"
OTHER_NAMES=("${LIBS[@]:1}")

csv_of() {
  echo "./results/${1}/results.csv"
}

for name in "${LIBS[@]}"; do
  dir="./results/${name}"
  csv="$(csv_of "$name")"

  if [[ ! -d "$dir" ]]; then
    echo "Error: Missing results directory '$dir' (run './run.sh $name' first)." >&2
    exit 1
  fi

  if [[ ! -f "$csv" ]]; then
    ./parse_results.sh "$name" >/dev/null 2>&1 || true
  fi

  if [[ ! -f "$csv" ]]; then
    echo "Error: Failed to generate '$csv'." >&2
    exit 1
  fi
done

OTHER_CSVS=()
for name in "${OTHER_NAMES[@]}"; do
  OTHER_CSVS+=("$(csv_of "$name")")
done

TMP_TABLE="$(mktemp)"
trap 'rm -f "$TMP_TABLE"' EXIT

echo "Testcase,${REF}_Nodes,${REF}_Time(ms),|,Med_Nodes,Avg_Time(ms),Med_Time(ms),|,Nodes_Diff,vs_Avg,vs_Med,Libs" > "$TMP_TABLE"

awk -F, -v refcsv="$(csv_of "$REF")" '
function isnum(x) {
  return x ~ /^[0-9]+(\.[0-9]+)?$/
}
function median_of(a, t, k,   i, j, x, tmp) {
  for (i = 1; i <= k; i++) tmp[i] = a[t, i] + 0
  for (i = 2; i <= k; i++) {
    x = tmp[i]
    for (j = i - 1; j >= 1 && tmp[j] > x; j--) tmp[j + 1] = tmp[j]
    tmp[j + 1] = x
  }
  return (k % 2) ? tmp[(k + 1) / 2] : (tmp[k / 2] + tmp[k / 2 + 1]) / 2
}
function compare_speed(ref, other,   d, denom) {
  if (!isnum(ref) || !isnum(other)) return "N/A"
  d = ref - other
  if (d < 0) d = -d
  if (d <= 10 || ref == other) return "1.0x SAME"
  if (ref < other) {
    denom = (ref < 1) ? 1 : ref
    return sprintf("%.1fx FASTER", other / denom)
  } else {
    denom = (other < 1) ? 1 : other
    return sprintf("%.1fx SLOWER", ref / denom)
  }
}
FNR == 1 { next }
FILENAME == refcsv {
  n++
  order[n] = $1
  rn[$1] = $2
  rt[$1] = $3
  next
}
{
  if (isnum($2)) { cn[$1]++; nv[$1, cn[$1]] = $2 + 0 }
  if (isnum($3)) { ct[$1]++; tv[$1, ct[$1]] = $3 + 0; ts[$1] += $3 }
}
END {
  for (i = 1; i <= n; i++) {
    t = order[i]
    mn = (cn[t] > 0) ? int(median_of(nv, t, cn[t]) + 0.5) : "N/A"
    at = (ct[t] > 0) ? int(ts[t] / ct[t] + 0.5) : "N/A"
    mt = (ct[t] > 0) ? int(median_of(tv, t, ct[t]) + 0.5) : "N/A"
    nd = (isnum(rn[t]) && mn != "N/A") ? rn[t] - mn : "N/A"
    print t "," rn[t] "," rt[t] ",|," mn "," at "," mt ",|," nd "," compare_speed(rt[t], at) "," compare_speed(rt[t], mt) "," (ct[t] + 0)
  }
}' "$(csv_of "$REF")" "${OTHER_CSVS[@]}" >> "$TMP_TABLE"

LINE="======================================================================================================================="
echo "$LINE"
echo " Comparison: $REF (baseline) vs ${OTHER_NAMES[*]}"
echo "$LINE"
column -t -s, -R 2,3,5,6,7,9,10,11,12 "$TMP_TABLE"
echo "$LINE"