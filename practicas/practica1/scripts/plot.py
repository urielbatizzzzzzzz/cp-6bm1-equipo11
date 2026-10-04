"""Resume los CSV de results/ y genera la gráfica de la Práctica 1.

    python3 scripts/plot.py      (desde practicas/practica1)

Entradas:  results/c.csv, results/py_puro.csv, results/numpy.csv
Salidas:   results/resumen.csv  (promedio ± desv. est. por variante y n)
           results/practica1.png (tiempo vs n y GFLOPS por variante)
"""
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import pandas as pd

RES = Path(__file__).resolve().parent.parent / "results"
ORDER = ["c_00", "c_02", "c_03", "py_puro", "numpy_1hilo", "numpy"]
COLORS = {
    "c_00": "#9aa5b1",
    "c_02": "#5b7fa6",
    "c_03": "#1f4e79",
    "py_puro": "#c0504d",
    "numpy_1hilo": "#e6a03c",
    "numpy": "#2e8b57",
}
# c_02 y c_03 suelen quedar casi encimadas: estilo distinto para poder verlas.
STYLES = {"c_02": dict(linestyle="--", marker="s"), "c_03": dict(linestyle=":", marker="^")}


def main():
    raw = pd.concat(
        [pd.read_csv(RES / f) for f in ("c.csv", "py_puro.csv", "numpy.csv")],
        ignore_index=True,
    )

    g = raw.groupby(["variante", "n"])
    res = g.agg(
        reps=("tiempo_s", "size"),
        promedio_s=("tiempo_s", "mean"),
        desv_s=("tiempo_s", "std"),
        gflops=("gflops", "mean"),
        cpu_over_wall=("cpu_over_wall", "mean"),
        checksum=("checksum", "first"),
    ).reset_index()
    res["desv_rel_pct"] = 100 * res["desv_s"] / res["promedio_s"]
    res["variante"] = pd.Categorical(res["variante"], ORDER, ordered=True)
    res = res.sort_values(["variante", "n"])
    cols = ["variante", "n", "reps", "promedio_s", "desv_s", "desv_rel_pct",
            "gflops", "cpu_over_wall", "checksum"]
    res[cols].to_csv(RES / "resumen.csv", index=False, float_format="%.6g")

    alta = res[res["desv_rel_pct"] > 10]
    if not alta.empty:
        print("AVISO: desv. relativa > 10 % (investigar):")
        print(alta[["variante", "n", "desv_rel_pct"]].to_string(index=False))

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12, 4.8))

    for v in ORDER:
        d = res[res["variante"] == v]
        if d.empty:
            continue
        ax1.errorbar(d["n"], d["promedio_s"], yerr=d["desv_s"], capsize=3,
                     label=v, color=COLORS[v], **STYLES.get(v, dict(marker="o")))
    ax1.set_xscale("log", base=2)
    ax1.set_yscale("log")
    ax1.set_xlabel("n (matriz n×n)")
    ax1.set_ylabel("tiempo [s] (promedio ± desv. est.)")
    ax1.set_title("Tiempo de matmul vs tamaño")
    ax1.grid(True, which="both", alpha=0.3)
    ax1.legend(fontsize=8)

    for v in ORDER:
        d = res[res["variante"] == v]
        if d.empty:
            continue
        ax2.plot(d["n"], d["gflops"], label=v, color=COLORS[v],
                 **STYLES.get(v, dict(marker="o")))
    ax2.set_xscale("log", base=2)
    ax2.set_yscale("log")
    ax2.set_xlabel("n (matriz n×n)")
    ax2.set_ylabel("GFLOPS (2n³ / t)")
    ax2.set_title("Rendimiento por variante")
    ax2.grid(True, which="both", alpha=0.3)
    ax2.legend(fontsize=8)

    fig.tight_layout()
    fig.savefig(RES / "practica1.png", dpi=150)
    print(f"Escrito {RES / 'resumen.csv'} y {RES / 'practica1.png'}")
    print(res[cols].to_string(index=False))


if __name__ == "__main__":
    main()
