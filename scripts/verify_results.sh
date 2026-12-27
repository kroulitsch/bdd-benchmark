#!/usr/bin/env bash
set -euo pipefail

REF_LIB="${1:-cudd}"
LIBS=("mata" "cudd" "buddy" "sylvan" "cal" "oxidd" "adiar" "libbdd")

python3 - "$REF_LIB" "${LIBS[@]}" <<'EOF'
import glob, json, os, re, sys

ref_lib = sys.argv[1]
all_libs = sys.argv[2:]
ref_dir = f"./results/{ref_lib}"

if not os.path.isdir(ref_dir):
    print(f"Error: Reference directory '{ref_dir}' does not exist.", file=sys.stderr)
    sys.exit(1)

# Pouze knihovny, které mají ve složce results nějaká data (v pořadí, ref první)
libs = [ref_lib] + [l for l in all_libs if l != ref_lib and os.path.isdir(f"./results/{l}")]

def extract_val(path):
    try:
        with open(path, "r", encoding="utf-8", errors="ignore") as fh:
            raw = fh.read()
        clean = re.sub(r",\s*([}\]])", r"\1", raw)
        data = json.loads(clean)
    except Exception:
        return None, None

    b = data.get("benchmark", {})
    if not isinstance(b, dict):
        return None, None

    if isinstance(b.get("satcount"), dict) and "result" in b["satcount"]:
        return "satcount", str(b["satcount"]["result"])
    if isinstance(b.get("relprod"), dict) and "satcount" in b["relprod"]:
        return "relprod.satcount", str(b["relprod"]["satcount"])
    if isinstance(b.get("apply"), dict) and "satcount" in b["apply"]:
        return "apply.satcount", str(b["apply"]["satcount"])
    if isinstance(b.get("reachability"), dict) and "satcount (states)" in b["reachability"]:
        return "reach.satcount", str(b["reachability"]["satcount (states)"])
    if "satisfiable" in b:
        return "satisfiable", str(b["satisfiable"]).lower()
    return None, None

def find_json(lib, test_name):
    matches = [
        p for p in glob.glob(f"./results/{lib}/{lib}_{test_name}_*.json")
        if not re.search(r"\.run\d+\.json$", p)
    ]
    return sorted(matches)[0] if matches else None

ref_files = sorted(
    p for p in glob.glob(f"{ref_dir}/*.json")
    if not re.search(r"\.run\d+\.json$", p) and os.path.getsize(p) > 0
)

GREEN  = "\033[32m"
RED    = "\033[31m"
YELLOW = "\033[33m"
DIM    = "\033[2m"
BOLD   = "\033[1m"
RESET  = "\033[0m"

COL_TEST = 14
COL_METRIC = 18
COL_LIB = 10

header = (
    f"{BOLD}{'Benchmark':<{COL_TEST}} {'Metrika':<{COL_METRIC}}"
    + "".join(f"{(l + ('*' if l == ref_lib else '')):^{COL_LIB}}" for l in libs)
    + RESET
)
sep = "─" * (COL_TEST + COL_METRIC + 1 + COL_LIB * len(libs))

print(f"\n{BOLD}Verification against reference: {ref_lib} (*){RESET}")
print(sep)
print(header)
print(sep)

checks = 0
mismatches = 0
skipped = 0

for rf in ref_files:
    base = os.path.basename(rf)[:-5]
    test_name = re.sub(rf"^{re.escape(ref_lib)}_", "", base)
    test_name = re.sub(r"_(bcdd|bdd)$", "", test_name)

    metric, ref_val = extract_val(rf)
    if metric is None:
        skipped += 1
        row = f"{DIM}{test_name:<{COL_TEST}} {'(no satcount)':<{COL_METRIC}}"
        row += f"{'-':^{COL_LIB}}" * len(libs) + RESET
        print(row)
        continue

    cells = []
    for lib in libs:
        if lib == ref_lib:
            cells.append(f"{BOLD}{ref_val:^{COL_LIB}}{RESET}")
            continue

        lf = find_json(lib, test_name)
        if lf is None:
            cells.append(f"{DIM}{'N/A':^{COL_LIB}}{RESET}")
            continue

        _, val = extract_val(lf)
        checks += 1
        if val is None:
            mismatches += 1
            cells.append(f"{YELLOW}{'MISS':^{COL_LIB}}{RESET}")
        elif val != ref_val:
            mismatches += 1
            cells.append(f"{RED}{('!' + val):^{COL_LIB}}{RESET}")
        else:
            cells.append(f"{GREEN}{val:^{COL_LIB}}{RESET}")

    print(f"{test_name:<{COL_TEST}} {metric:<{COL_METRIC}}" + "".join(cells))

print(sep)
ok = checks - mismatches
summary_color = GREEN if mismatches == 0 else RED
print(
    f"Checked: {BOLD}{checks}{RESET} | "
    f"OK: {GREEN}{ok}{RESET} | "
    f"Mismatches: {summary_color}{mismatches}{RESET} | "
    f"Skipped: {DIM}{skipped}{RESET}\n"
)
sys.exit(1 if mismatches > 0 else 0)
EOF