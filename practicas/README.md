# Prácticas

Requisitos: Linux o WSL2 (Ubuntu 24.04) con `gcc`, `make` y el entorno `~/cp-env`
(`numpy`, `matplotlib`, `pandas`) activado: `source ~/cp-env/bin/activate`.

## Práctica 1: compilar y ejecutar todo (dos comandos)

Desde `practicas/practica1/`:

```bash
bash scripts/run_all.sh     # compila (make) y mide C, Python puro y NumPy -> results/*.csv  (~5 min)
python3 scripts/plot.py     # genera results/resumen.csv y results/practica1.png
```

Notas:
- La línea base se mide con un solo hilo (`OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 MKL_NUM_THREADS=1`);
  `run_all.sh` ya lo hace. Sólo la variante `numpy` corre con todos los hilos.
- `REPS=10 bash scripts/run_all.sh` cambia el número de repeticiones (por defecto 5, más 1 de calentamiento descartada).
- Prueba rápida: `make -C src && ./src/matmul_03 512 5 c_03`.
- Ensamblador para buscar instrucciones vectoriales: `make -C src asm && grep -E 'vfmadd|vmulpd' src/matmul_03.s`.
- Parte E (GPU): abrir `notebooks/p1_gpu.ipynb` en Colab/Kaggle con GPU.
