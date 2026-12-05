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
        raise SystemExit(f"CSV nao gerado no caso {index}")
    with metrics_file.open(newline="") as stream:
        row = next(csv.DictReader(stream))
    with (output / "process_metrics.csv").open(newline="") as stream:
        process_rows = list(csv.DictReader(stream))
    with (output / "core_metrics.csv").open(newline="") as stream:
        core_rows = list(csv.DictReader(stream))

    assert int(row["jobs"]) == 4
    assert int(row["elapsed_time"]) > 0
    assert 0 < float(row["cpu_utilization_percent"]) <= 100
    assert sum(int(item["cpu_cycles"]) for item in process_rows) == int(row["total_busy_cycles"])
    assert sum(int(item["memory_references"]) for item in process_rows) == int(row["memory_references"])
    assert sum(int(item["page_faults"]) for item in process_rows) == int(row["page_faults"])
    assert sum(int(item["busy_cycles"]) for item in core_rows) == int(row["total_busy_cycles"])
    assert all(float(item["efficiency_percent"]) <= 100 for item in core_rows)

    by_name_case = {item["filename"]: item for item in process_rows}
    assert int(by_name_case["job3_loop.txt"]["R3"]) == 0
    if index == 3:
        assert sum(int(item["context_switches"]) for item in process_rows) > 0
    print(f"caso {index}: {' '.join(args)}")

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

# Confere que os contextos por processo sobrevivem a preempcao e que a
# substituicao de paginas preserva codigo/dados mesmo com apenas um quadro.
for replacement in ("fifo", "lru"):
    output = ROOT / "results" / f"memory_stress_{replacement}"
    command = [str(BIN), "--workload-dir", str(ROOT / "tests"), "--output-dir", str(output),
               "--cores", "4", "--mode", "preemptive", "--scheduler", "rr", "--quantum", "2",
               "--memory-words", "16", "--replacement", replacement]
    completed = subprocess.run(command, text=True, capture_output=True)
    if completed.returncode != 0:
        raise SystemExit(f"Falha no teste de memoria {replacement}:\n{completed.stdout}\n{completed.stderr}")
    with (output / "metrics.csv").open(newline="") as stream:
        stress_metrics = next(csv.DictReader(stream))
    with (output / "process_metrics.csv").open(newline="") as stream:
        stress_processes = {row["filename"]: row for row in csv.DictReader(stream)}
    assert int(stress_metrics["page_faults"]) > 0
    assert int(stress_processes["job1_soma.txt"]["R2"]) == 12
    assert int(stress_processes["job3_loop.txt"]["R3"]) == 0
    print(f"memoria {replacement}: {stress_metrics['page_faults']} faltas de pagina")

# Confere que o programa original de soma grava e mantém o resultado em R2.
with (ROOT / "results" / "smoke_1" / "process_metrics.csv").open(newline="") as stream:
    sum_row = next(row for row in csv.DictReader(stream) if row["filename"] == "job1_soma.txt")
assert int(sum_row["R2"]) == 12

print("Cabo testes, deu certo")
