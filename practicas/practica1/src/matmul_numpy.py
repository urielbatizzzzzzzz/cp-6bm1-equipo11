"""Multiplicación de matrices con NumPy (A @ B, delegado a BLAS).

Uso:   python3 matmul_numpy.py [n] [reps] [etiqueta]
Para la versión de 1 hilo, fijar OPENBLAS_NUM_THREADS=1 (y OMP/MKL) ANTES
de lanzar Python: BLAS lee esas variables al importar numpy.

Salida (una línea CSV por repetición, sin encabezado):
    variante,n,rep,tiempo_s,gflops,cpu_over_wall,checksum
cpu_over_wall = tiempo de CPU del proceso / tiempo de pared; aproxima
cuántos núcleos estuvieron ocupados durante la multiplicación.
"""
import sys
import time

import numpy as np


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 512
    reps = int(sys.argv[2]) if len(sys.argv) > 2 else 5
    label = sys.argv[3] if len(sys.argv) > 3 else "numpy"

    # Mismos valores que matmul.c para que el checksum coincida.
    i = np.arange(n).reshape(-1, 1)
    j = np.arange(n).reshape(1, -1)
    A = ((i + j) % 7) * 0.1
    B = ((i * 3 + j) % 5) * 0.2

    A @ B  # calentamiento, descartado

    flops = 2.0 * n ** 3
    for r in range(1, reps + 1):
        c0, t0 = time.process_time(), time.perf_counter()
        C = A @ B
        t1, c1 = time.perf_counter(), time.process_time()
        t = t1 - t0
        print(f"{label},{n},{r},{t:.6f},{flops / t * 1e-9:.4f},{(c1 - c0) / t:.3f},{C.sum():.6e}")


if __name__ == "__main__":
    main()
