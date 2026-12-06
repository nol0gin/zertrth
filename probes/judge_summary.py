#!/usr/bin/env python3
# Aggregator: probe evidence (jsonl) -> judge (./ztrth judge) -> loss matrix.
# A probe is a witness; the core is the judge. The aggregator only stitches.
import json, os, subprocess, sys, collections

CORE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "ztrth")

def judge(b_in, b_out):
    r = subprocess.run([CORE, "judge", b_in, b_out], capture_output=True, text=True)
    return r.stdout.strip().split(" : ")[-1] if r.returncode == 0 else "untested"

matrix = collections.defaultdict(dict)   # vector -> {probe: verdict}
klasses = {}
s1_quiet = collections.defaultdict(dict) # vector -> {probe: marker}
RICH_LITERAL = {"qnan42": "qNaN+payload", "snan1": "sNaN"}  # literal richer than canon

for path in sys.argv[1:]:
    probe = path
    for line in open(path, encoding="utf-8"):
        try: r = json.loads(line)
        except Exception: continue
        if r.get("case") == "S1-parse":
            klasses[r["vector"]] = r.get("class_out", "?")
            v = r["vector"]
            if v in RICH_LITERAL and r.get("class_out") == "qNaN":
                # an sNaN/payloaded literal quieted into a canonical qNaN at parse time
                s1_quiet[v][probe] = "S1: quieted"
        if r.get("case") == "S3-roundtrip":
            if r.get("status") == "ok":
                matrix[r["vector"]][probe] = judge(r["input"], r["output"])
            else:
                matrix[r["vector"]][probe] = "crashes"  # carrier refused honestly

print("| vector | class | " + " | ".join(sys.argv[1:]) + " |")
print("|---|---|" + "---|" * (len(sys.argv) - 1))
for v, cols in matrix.items():
    cells = []
    for p in sys.argv[1:]:
        verdict = cols.get(p, "-")
        if v in s1_quiet and p in s1_quiet[v]:
            verdict += " (" + s1_quiet[v][p] + ")"
        cells.append(verdict)
    print(f"| {v} | {klasses.get(v,'?')} | " + " | ".join(cells) + " |")
