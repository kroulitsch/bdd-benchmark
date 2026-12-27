#!/usr/bin/env bash
set -euo pipefail

LIBS=("$@")
if [[ ${#LIBS[@]} -eq 0 ]]; then
  LIBS=(mata cudd oxidd libbdd adiar buddy)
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
    echo "Error: Missing results directory '$dir' (run './scripts/run.sh $name' first)." >&2
    exit 1
  fi

  if [[ ! -f "$csv" ]]; then
    if [[ -x "./scripts/parse_results.sh" ]]; then
      ./scripts/parse_results.sh "$name" >/dev/null 2>&1 || true
    elif [[ -x "./parse_results.sh" ]]; then
      ./parse_results.sh "$name" >/dev/null 2>&1 || true
    fi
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

echo "Testcase,${REF}_Time(ms),|,Avg_Time(ms),Med_Time(ms),|,vs_Avg,vs_Med,Libs" > "$TMP_TABLE"

awk -F, -v refcsv="$(csv_of "$REF")" '
function isnum(x) {
  return x ~ /^[0-9]+(\.[0-9]+)?$/
}
function fmt_time(x) {
  return (x == int(x)) ? sprintf("%d", x) : sprintf("%.2f", x)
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
function compare_speed(ref, other,   denom) {
  if (!isnum(ref) || !isnum(other)) return "N/A"
  if (ref == 0 && other == 0) return "~0ms"
  if (ref == other) return "1.0x SAME"
  if (ref < other) {
    denom = (ref < 1) ? 1 : ref
    return sprintf("%.2fx FASTER", other / denom)
  } else {
    denom = (other < 1) ? 1 : other
    return sprintf("%.2fx SLOWER", ref / denom)
  }
}
FNR == 1 { next }
FILENAME == refcsv {
  n++
  order[n] = $1
  rt[$1] = $2
  next
}
{
  if (isnum($2)) { ct[$1]++; tv[$1, ct[$1]] = $2 + 0; ts[$1] += $2 }
}
END {
  for (i = 1; i <= n; i++) {
    t = order[i]
    at = (ct[t] > 0) ? ts[t] / ct[t] : "N/A"
    mt = (ct[t] > 0) ? median_of(tv, t, ct[t]) : "N/A"
    at_s = (at != "N/A") ? fmt_time(at) : "N/A"
    mt_s = (mt != "N/A") ? fmt_time(mt) : "N/A"
    print t "," rt[t] ",|," at_s "," mt_s ",|," compare_speed(rt[t], at) "," compare_speed(rt[t], mt) "," (ct[t] + 0)
  }
}' "$(csv_of "$REF")" "${OTHER_CSVS[@]}" >> "$TMP_TABLE"

LINE="================================================================================================"
echo "$LINE"
echo " Comparison: $REF (baseline) vs ${OTHER_NAMES[*]}"
echo "$LINE"
column -t -s, -R 2,4,5,7,8,9 "$TMP_TABLE"
echo "$LINE"