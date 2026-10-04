"""Multiplicación de matrices en Python puro (listas, triple ciclo i-j-k).

Uso:   python3 matmul_pure.py [n] [reps] [etiqueta]
Salida (una línea CSV por repetición, sin encabezado):
    variante,n,rep,tiempo_s,gflops,cpu_over_wall,checksum
"""
import sys
import time


def matmul(n, A, B):
    C = [[0.0] * n for _ in range(n)]
    for i in range(n):
        Ai = A[i]
        Ci = C[i]
        for j in range(n):
            s = 0.0
            for k in range(n):
                s += Ai[k] * B[k][j]
            Ci[j] = s
    return C


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 128
    reps = int(sys.argv[2]) if len(sys.argv) > 2 else 5
    label = sys.argv[3] if len(sys.argv) > 3 else "py_puro"

    # Mismos valores que matmul.c para que el checksum coincida.
    A = [[((i + j) % 7) * 0.1 for j in range(n)] for i in range(n)]
    B = [[((i * 3 + j) % 5) * 0.2 for j in range(n)] for i in range(n)]

    matmul(n, A, B)  # calentamiento, descartado

    flops = 2.0 * n ** 3
    for r in range(1, reps + 1):
        c0, t0 = time.process_time(), time.perf_counter()
        C = matmul(n, A, B)
        t1, c1 = time.perf_counter(), time.process_time()
        t = t1 - t0
        chk = sum(sum(row) for row in C)
        print(f"{label},{n},{r},{t:.6f},{flops / t * 1e-9:.4f},{(c1 - c0) / t:.3f},{chk:.6e}")


if __name__ == "__main__":
    main()
