#!/usr/bin/env bash
# Compila y ejecuta todas las variantes de la Práctica 1 y deja los CSV en results/.
#   bash scripts/run_all.sh          (desde practicas/practica1, con cp-env activado)
#   REPS=10 bash scripts/run_all.sh  (más repeticiones)
# Duración aproximada: ~5 min. Laptop conectada, modo rendimiento, apps cerradas.
set -euo pipefail

P1="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$P1/src"
RES="$P1/results"
REPS="${REPS:-5}"
PY="${PY:-python3}"
HDR="variante,n,rep,tiempo_s,gflops,cpu_over_wall,checksum"

mkdir -p "$RES"
make -C "$SRC" --no-print-directory

# Regla V1: la línea base se mide con un solo hilo.
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1

echo "== C (-O0, -O2, -O3 -march=native)"
echo "$HDR" > "$RES/c.csv"
for v in 00 02 03; do
    for n in 256 512 1024; do
        echo "   c_$v n=$n"
        "$SRC/matmul_$v" "$n" "$REPS" "c_$v" >> "$RES/c.csv"
    done
done

echo "== Python puro"
echo "$HDR" > "$RES/py_puro.csv"
for n in 64 128 256; do
    echo "   py_puro n=$n"
    "$PY" "$SRC/matmul_pure.py" "$n" "$REPS" py_puro >> "$RES/py_puro.csv"
done

echo "== NumPy (1 hilo y todos los hilos)"
echo "$HDR" > "$RES/numpy.csv"
for n in 256 512 1024 2048; do
    echo "   numpy_1hilo n=$n"
    "$PY" "$SRC/matmul_numpy.py" "$n" "$REPS" numpy_1hilo >> "$RES/numpy.csv"
    echo "   numpy n=$n"
    env -u OMP_NUM_THREADS -u OPENBLAS_NUM_THREADS -u MKL_NUM_THREADS \
        "$PY" "$SRC/matmul_numpy.py" "$n" "$REPS" numpy >> "$RES/numpy.csv"
done

echo "Listo: $RES/{c,py_puro,numpy}.csv  ->  siguiente paso: python3 scripts/plot.py"
