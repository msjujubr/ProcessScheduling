#!/usr/bin/env python3
import csv
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build" / "simulador"

CASES = [
    ["--cores", "1", "--mode", "nonpreemptive", "--scheduler", "fcfs"],
    ["--cores", "4", "--mode", "nonpreemptive", "--scheduler", "sjn"],
    ["--cores", "4", "--mode", "preemptive", "--scheduler", "rr", "--quantum", "2"],
    ["--cores", "4", "--mode", "preemptive", "--scheduler", "priority", "--quantum", "3", "--replacement", "fifo"],
]

for index, args in enumerate(CASES, start=1):
    output = ROOT / "results" / f"smoke_{index}"
    command = [str(BIN), "--workload-dir", str(ROOT / "tests"), "--output-dir", str(output), *args]
    completed = subprocess.run(command, text=True, capture_output=True)
    if completed.returncode != 0:
        raise SystemExit(f"Falha no caso {index}:\n{completed.stdout}\n{completed.stderr}")
    metrics_file = output / "metrics.csv"
    if not metrics_file.exists():
        raise SystemExit(f"CSV não gerado no caso {index}")
    with metrics_file.open(newline="") as stream:
        row = next(csv.DictReader(stream))
        assert int(row["jobs"]) == 4
        assert int(row["elapsed_time"]) > 0
        assert float(row["cpu_utilization_percent"]) > 0
    print(f"[OK] caso {index}: {' '.join(args)}")

# Testes dirigidos para BEQ/JUMP e resultado conhecido de ADD.
isa_output = ROOT / "results" / "smoke_isa"
command = [str(BIN), "--workload-dir", str(ROOT / "tests_isa"),
           "--output-dir", str(isa_output), "--cores", "1",
           "--mode", "nonpreemptive", "--scheduler", "fcfs"]
completed = subprocess.run(command, text=True, capture_output=True)
if completed.returncode != 0:
    raise SystemExit(f"Falha no teste de BEQ/JUMP:\n{completed.stdout}\n{completed.stderr}")
with (isa_output / "process_metrics.csv").open(newline="") as stream:
    by_name = {row["filename"]: row for row in csv.DictReader(stream)}
assert int(by_name["branch_taken.txt"]["R0"]) == 1
assert int(by_name["branch_not_taken.txt"]["R0"]) == 4

# Confere que o programa original de soma grava e mantém o resultado em R2.
with (ROOT / "results" / "smoke_1" / "process_metrics.csv").open(newline="") as stream:
    sum_row = next(row for row in csv.DictReader(stream) if row["filename"] == "job1_soma.txt")
assert int(sum_row["R2"]) == 12

print("Todos os testes de fumaça e de instruções passaram.")
