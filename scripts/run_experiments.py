#!/usr/bin/env python3
"""Executa a matriz de experimentos e atualiza os gráficos do artigo."""
import csv
import subprocess
from pathlib import Path

import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "build" / "simulador"
WORKLOAD = ROOT / "tests"
OUT = ROOT / "experiments"
ARTICLE_FIGURES = ROOT / "article" / "figures"
OUT.mkdir(exist_ok=True)
ARTICLE_FIGURES.mkdir(parents=True, exist_ok=True)

POLICIES = ["fcfs", "sjn", "rr", "priority"]
MODES = ["nonpreemptive", "preemptive"]
CORE_COUNTS = [1, 2, 4]
QUANTUM = 3
ALL_ROWS = []

for mode in MODES:
    for policy in POLICIES:
        for cores in CORE_COUNTS:
            tag = f"{mode}_{policy}_{cores}cores"
            result_dir = OUT / tag
            command = [
                str(BIN), "--workload-dir", str(WORKLOAD),
                "--output-dir", str(result_dir), "--cores", str(cores),
                "--mode", mode, "--scheduler", policy,
                "--quantum", str(QUANTUM), "--memory-words", "64",
                "--page-words", "16", "--replacement", "lru",
            ]
            subprocess.run(command, check=True, capture_output=True, text=True)
            with (result_dir / "metrics.csv").open(newline="") as stream:
                row = next(csv.DictReader(stream))
            row["experiment"] = tag
            ALL_ROWS.append(row)
            print(f"[OK] {tag}: T={row['elapsed_time']} ciclos; util={row['cpu_utilization_percent']}%")

with (OUT / "summary.csv").open("w", newline="") as stream:
    columns = ["experiment"] + [key for key in ALL_ROWS[0] if key != "experiment"]
    writer = csv.DictWriter(stream, fieldnames=columns)
    writer.writeheader()
    writer.writerows(ALL_ROWS)

# Matriz específica para comparar substituição FIFO e LRU.
MEMORY_ROWS = []
for replacement in ["fifo", "lru"]:
    for cores in CORE_COUNTS:
        tag = f"memory_{replacement}_{cores}cores"
        result_dir = OUT / tag
        command = [
            str(BIN), "--workload-dir", str(WORKLOAD),
            "--output-dir", str(result_dir), "--cores", str(cores),
            "--mode", "preemptive", "--scheduler", "rr",
            "--quantum", str(QUANTUM), "--memory-words", "64",
            "--page-words", "16", "--replacement", replacement,
        ]
        subprocess.run(command, check=True, capture_output=True, text=True)
        with (result_dir / "metrics.csv").open(newline="") as stream:
            row = next(csv.DictReader(stream))
        row["experiment"] = tag
        MEMORY_ROWS.append(row)
        print(f"[OK] {tag}: faltas={row['page_faults']}")

with (OUT / "memory_summary.csv").open("w", newline="") as stream:
    columns = ["experiment"] + [key for key in MEMORY_ROWS[0] if key != "experiment"]
    writer = csv.DictWriter(stream, fieldnames=columns)
    writer.writeheader()
    writer.writerows(MEMORY_ROWS)

# Gráficos individuais por política para inspeção dos dados completos.
for mode in MODES:
    selected = [r for r in ALL_ROWS if r["mode"] == mode]
    for policy in POLICIES:
        subset = sorted([r for r in selected if r["scheduler"].lower() == policy], key=lambda r: int(r["cores"]))
        cores = [int(r["cores"]) for r in subset]
        for metric, ylabel, prefix in [
            ("elapsed_time", "Tempo global (ciclos)", "tempo"),
            ("throughput", "Throughput (processos/ciclo)", "throughput"),
            ("cpu_utilization_percent", "Utilização média da CPU (%)", "utilizacao"),
        ]:
            plt.figure(figsize=(5.6, 3.4))
            plt.plot(cores, [float(r[metric]) for r in subset], marker="o")
            plt.xlabel("Quantidade de núcleos")
            plt.ylabel(ylabel)
            plt.title(f"{ylabel} - {policy.upper()} ({mode})")
            plt.xticks(cores)
            plt.grid(True, alpha=0.3)
            plt.tight_layout()
            plt.savefig(OUT / f"{prefix}_{mode}_{policy}.png", dpi=180)
            plt.close()

# Figuras compactas referenciadas pelo artigo IEEE.
def save_article_plot(filename, title, ylabel, series, ylim=None):
    plt.figure(figsize=(5.8, 3.4))
    for label, xs, ys in series:
        plt.plot(xs, ys, marker="o", label=label)
    plt.title(title)
    plt.xlabel("Quantidade de núcleos")
    plt.ylabel(ylabel)
    plt.xticks(CORE_COUNTS)
    if ylim:
        plt.ylim(*ylim)
    plt.grid(True, alpha=0.3)
    if len(series) > 1:
        plt.legend()
    plt.tight_layout()
    plt.savefig(ARTICLE_FIGURES / filename, dpi=220)
    plt.close()

fcfs = sorted(
    [r for r in ALL_ROWS if r["mode"] == "nonpreemptive" and r["scheduler"] == "FCFS"],
    key=lambda r: int(r["cores"]),
)
xs = [int(r["cores"]) for r in fcfs]
save_article_plot("tempo_fcfs.png", "Tempo global - FCFS não preemptivo", "Tempo global (ciclos)",
                  [("FCFS", xs, [float(r["elapsed_time"]) for r in fcfs])])
save_article_plot("throughput_fcfs.png", "Throughput - FCFS não preemptivo", "Processos por ciclo",
                  [("FCFS", xs, [float(r["throughput"]) for r in fcfs])])
save_article_plot("utilizacao_fcfs.png", "Utilização média da CPU - FCFS não preemptivo", "Utilização (%)",
                  [("FCFS", xs, [float(r["cpu_utilization_percent"]) for r in fcfs])], (0, 105))

preemptive = [r for r in ALL_ROWS if r["mode"] == "preemptive"]
wait_series = []
for policy in ["FCFS", "SJN", "RR", "PRIORITY"]:
    subset = sorted([r for r in preemptive if r["scheduler"] == policy], key=lambda r: int(r["cores"]))
    wait_series.append((policy, [int(r["cores"]) for r in subset],
                        [float(r["average_waiting_time"]) for r in subset]))
save_article_plot("espera_preemptivo.png", "Espera média por escalonador - preemptivo", "Espera média (ciclos)", wait_series)

memory_series = []
for replacement in ["FIFO", "LRU"]:
    subset = sorted([r for r in MEMORY_ROWS if r["replacement"] == replacement], key=lambda r: int(r["cores"]))
    memory_series.append((replacement, [int(r["cores"]) for r in subset],
                          [float(r["page_faults"]) for r in subset]))
save_article_plot("faltas_pagina.png", "Faltas de página por política de substituição", "Faltas de página", memory_series)

print(f"Resumo e gráficos salvos em {OUT}; figuras do artigo em {ARTICLE_FIGURES}")
