"""Grafica los CSV que genera ./build/benchmark.

Uso (desde proyecto/, con el entorno de Python activado):
    python3 scripts/graficar_resultados.py [carpeta_con_los_csv]

Genera graficas.png con tres paneles:
  1. Speedup contra número de hilos (con la línea ideal speedup = hilos).
  2. GFLOPS contra número de hilos.
  3. CPU medida contra GPU T4 SIMULADA (escala logarítmica).
"""
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

carpeta = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(".")
datos = pd.read_csv(carpeta / "resultados.csv")
ruta_gpu = carpeta / "resultados_gpu_simulada.csv"
gpu = pd.read_csv(ruta_gpu) if ruta_gpu.exists() else None

paneles = 3 if gpu is not None else 2
fig, ejes = plt.subplots(1, paneles, figsize=(5.2 * paneles, 4.2))

hilos = sorted(datos["hilos"].unique())
for n, grupo in datos.groupby("tamano"):
    ejes[0].plot(grupo["hilos"], grupo["speedup_vs_1_hilo"], marker="o", label=f"n = {n}")
    ejes[1].plot(grupo["hilos"], grupo["gflops"], marker="o", label=f"n = {n}")
ejes[0].plot(hilos, hilos, "k--", linewidth=1, label="ideal")
ejes[0].set(title="Speedup contra 1 hilo", xlabel="hilos", ylabel="speedup (×)", xscale="log", yscale="log")
ejes[1].set(title="Rendimiento", xlabel="hilos", ylabel="GFLOPS", xscale="log")
for eje in ejes[:2]:
    eje.set_xticks(hilos, [str(h) for h in hilos])
    eje.grid(alpha=0.3)
    eje.legend(fontsize=8)

if gpu is not None:
    x = range(len(gpu))
    ancho = 0.38
    ejes[2].bar([i - ancho / 2 for i in x], gpu["cpu_ms"], ancho, label=f"CPU medida ({gpu['hilos_cpu'][0]} hilos)")
    ejes[2].bar([i + ancho / 2 for i in x], gpu["gpu_sim_total_ms"], ancho, label="T4 SIMULADA (kernel + PCIe)")
    ejes[2].set_xticks(list(x), [str(n) for n in gpu["tamano"]])
    ejes[2].set(title="CPU contra GPU simulada", xlabel="n", ylabel="tiempo [ms]", yscale="log")
    ejes[2].grid(alpha=0.3, axis="y")
    ejes[2].legend(fontsize=8)

fig.tight_layout()
salida = carpeta / "graficas.png"
fig.savefig(salida, dpi=130)
print(f"-> {salida}")
