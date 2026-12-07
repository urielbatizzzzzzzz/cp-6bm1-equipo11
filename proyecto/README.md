# Multiplicación de matrices paralela (proyecto final)

**Equipo 11** — Castorela Cuevas Uriel, Espino Carvajal Marco Moisés, Salinas Gonzales Diego Nahúm  
ESCOM-IPN · Cómputo Paralelo

## Qué hace y por qué

Una red neuronal es, en el fondo, una cadena de multiplicaciones de matrices: cada capa
multiplica sus entradas por una tabla de pesos. Si esa operación se hace más rápida, casi
toda la IA se vuelve más rápida. Este proyecto es una pequeña librería en C++ que multiplica
matrices de `float` en la CPU mucho más rápido que el triple ciclo de libro.

Usa dos ideas:

- **Paralelismo entre núcleos (OpenMP).** La matriz resultado se parte en bloques y cada
  núcleo calcula los suyos al mismo tiempo que los demás. Cada bloque tiene un solo dueño,
  así que ningún hilo pisa el trabajo de otro.
- **Organización en bloques de caché (tiling).** En vez de recorrer filas y columnas enteras
  (que no caben en la memoria rápida), se trabaja con pedazos de 64×64 que sí caben, y se
  aprovechan muchas veces antes de ir por más datos a la RAM.

## Estructura

```
proyecto/
├── CMakeLists.txt
├── include/matriz/          # la librería (header-only)
│   ├── matriz.hpp           # interfaz abstracta Matriz, BenchmarkResult, ComputeTarget, fórmulas
│   ├── matriz_cpu.hpp       # MatrizCPU: OpenMP + bloques (el backend real)
│   ├── matriz_gpu.hpp       # MatrizGPU: GPU SIMULADA (NVIDIA T4)
│   ├── matriz_factory.hpp   # MatrizFactory::crear(filas, columnas, CPU | GPU | AUTO)
│   └── matriz_utils.hpp     # inicializar, validar, imprimir
├── apps/
│   ├── demo.cpp             # verificación, capa densa, ingenuo vs optimizado, GPU simulada
│   └── benchmark.cpp        # barrido tamaños × hilos -> resultados.csv
├── tests/
│   ├── test_matriz.cpp      # pruebas de corrección (ctest)
│   └── referencia_ingenua.hpp
└── scripts/graficar_resultados.py
```

El código cliente (demo, pruebas) sólo usa `MatrizFactory::crear(...)`, `->multiplicar(...)` y
`->benchmark(...)`; nunca ve `#pragma omp` ni el tamaño de bloque.

## Compilar

Requisitos: Linux o WSL2 con `g++` (trae OpenMP) y CMake ≥ 3.16. Si no tienen CMake y no
quieren usar `sudo`: `source ~/cp-env/bin/activate && pip install cmake`.

```bash
cd proyecto
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Si CMake dice que **no encuentra OpenMP**: en Ubuntu `sudo apt install build-essential`; en
macOS `brew install libomp` (o usar el `g++` de Homebrew con `brew install gcc`). La
configuración falla a propósito: sin OpenMP el programa correría en un solo hilo y todas las
mediciones de paralelismo serían falsas.

Compila sin ninguna advertencia de `-Wall -Wextra`. Si compilan dentro de `/mnt/c/...` en
WSL, `make` muestra avisos de *Clock skew detected*: no son del compilador, vienen de que el
reloj del disco de Windows y el de Linux no coinciden. Se evitan compilando en el disco de
Linux: `cmake -B ~/build-matriz && cmake --build ~/build-matriz`.

## Correr

```bash
ctest --test-dir build           # pruebas (65 verificaciones)
./build/demo                     # demostración completa (~30 s)
./build/benchmark                # barrido -> resultados.csv y resultados_gpu_simulada.csv (~1 min)
python3 scripts/graficar_resultados.py   # -> graficas.png (requiere ~/cp-env con pandas y matplotlib)
```

`./build/benchmark carpeta 10` guarda los CSV en `carpeta` y usa 10 repeticiones en vez de 5.

## Resultados reales

Medidos el 2026-12-07 en la laptop del integrante 1: AMD Ryzen AI 7 350 (8 núcleos / 16
hilos), Ubuntu 24.04 en WSL2, g++ 13.3, `-O3 -march=native`, datos `float`.
**Condiciones: en batería y plan Equilibrado** (la CPU estaba a ~2.0 GHz), así que hay que
repetirlos con la laptop conectada y en modo rendimiento antes de entregar.

### Método ingenuo contra MatrizCPU (16 hilos) — `./build/demo`

| n | Ingenuo, 1 hilo [s] | MatrizCPU [s] | Mejora | GFLOPS | ¿Resultados iguales? |
|---|---|---|---|---|---|
| 256 | 0.0347 | 0.0007 | 50× | 48.4 | sí |
| 512 | 0.3761 | 0.0037 | 101× | 71.8 | sí |
| 1024 | 8.9779 | 0.0219 | 411× | 98.3 | sí |
| 2048 | omitido (estimado ~72 s > 30 s) | | | | |

La mejora crece con n porque el ingenuo (orden i-j-k) recorre B por columnas: a partir de
n = 1024 casi cada acceso falla en caché y pasa de ~1 GFLOPS a ~0.24 GFLOPS. MatrizCPU
siempre lee filas contiguas y bloques que caben en caché.

### Escalamiento con hilos — `./build/benchmark` (promedio de 5 tras 1 calentamiento)

| n | 1 hilo [ms] | 2 | 4 | 8 | 16 hilos [ms] | Speedup 16 hilos | GFLOPS 16 hilos |
|---|---|---|---|---|---|---|---|
| 256 | 2.54 | 1.16 | 0.64 | 0.53 | 7.99 | 0.32× | 4.2 |
| 512 | 17.8 | 8.98 | 6.17 | 3.29 | 2.88 | 6.19× | 93.2 |
| 1024 | 160.1 | 98.4 | 51.0 | 32.3 | 21.3 | 7.53× | 101.0 |
| 2048 | 1262 | 792 | 452 | 256 | 172 | 7.33× | 99.7 |

- Con 8 hilos el speedup es ~5× (eficiencia ~62 %). De 8 a 16 hilos se gana menos porque los
  hilos 9–16 son el segundo hilo (SMT) de los mismos 8 núcleos: comparten las unidades de
  cálculo.
- **n = 256 con 16 hilos es más lento que con 1.** n = 256 tiene sólo 4×4 = 16 bloques de
  64×64: uno por hilo. Si Windows le quita la CPU a uno solo de los 16 hilos (VS Code, el
  propio WSL2), todos esperan a ese bloque. Con matrices chicas conviene usar menos hilos.
- Pico teórico en `float`: 8 núcleos × 2.0 GHz × 32 FLOP/ciclo = 512 GFLOPS; MatrizCPU llega
  a ~100 GFLOPS (~20 %). Lo que falta lo cubren librerías BLAS con microkernels escritos a
  mano, que quedan fuera del alcance (no usamos intrínsecos AVX).

### GPU simulada (NVIDIA T4) — tiempos ESTIMADOS, no medidos

| n | CPU medida, 16 hilos [ms] | T4 total [ms] | Kernel [ms] | PCIe [ms] | CPU / T4 |
|---|---|---|---|---|---|
| 256 | 0.64 | 0.11 | 0.04 | 0.07 | 5.8× |
| 1024 | 15.5 | 2.85 | 1.80 | 1.05 | 5.5× |
| 2048 | 161.0 | 18.4 | 14.2 | 4.19 | 8.8× |
| 4096 | 1416.7 | 129.4 | 112.7 | 16.8 | 10.9× |

## La GPU simulada

Nadie del equipo tiene una GPU NVIDIA, así que `ComputeTarget::GPU` crea una `MatrizGPU`
que hace dos cosas:

1. **Ejecuta en la CPU el mismo algoritmo que un kernel CUDA clásico**: un grid de bloques de
   16×16 hilos, cada bloque copia tiles de A y B a "memoria compartida" (arreglos locales) y
   acumula su parte de C. El resultado es real y las pruebas lo comparan con la CPU.
2. **Estima cuánto tardaría en una NVIDIA T4** (la que asignan Colab y Kaggle) con un modelo:

   - Pico FP32 = 2560 núcleos × 2 FLOP × 1.59 GHz = 8.1 TFLOPS. Memoria 320 GB/s. PCIe 3.0
     ~12 GB/s efectivos. 10 µs fijos por lanzar el kernel y sincronizar.
   - Ocupación = bloques del grid / (oleadas × lugares), con 40 SMs × 4 bloques de 256 hilos.
     Con matrices chicas hay pocos bloques y parte de la GPU no trabaja.
   - Tiempo de cómputo = 2·m·k·n / (pico × 15 % × ocupación). **El 15 % es un supuesto**: un
     kernel de tiles en memoria compartida sin más optimizaciones suele quedar en 10–20 % del pico.
   - Tiempo de memoria = bytes leídos por los tiles / 320 GB/s. Kernel = máx(cómputo, memoria) + 10 µs.
   - Transferencias = (A + B + C) en bytes / 12 GB/s.

Sirve para razonar cuándo vale la pena una GPU (las transferencias por PCIe pesan más en n
chico), no para presumir cifras: los números reales salen del notebook de la Práctica 1 en
Colab. Cuando haya una GPU, una `MatrizCUDA` reemplaza a `MatrizGPU` en `MatrizFactory` y el
código cliente no cambia.

## Fórmulas usadas

| Métrica | Fórmula | Nota |
|---|---|---|
| FLOP | 2·m·k·n | una multiplicación y una suma por término |
| GFLOPS | 2·m·k·n / 10⁹ / t | t = promedio en segundos |
| Ancho de banda | (m·k + k·n + m·n) · 4 B / 10⁹ / t | bytes mínimos (leer A y B, escribir C); vale para rectangulares |
| Speedup | T(1 hilo) / T(h hilos) | mismo tamaño, mismo programa |
| Eficiencia | speedup / h | 100 % = escalamiento perfecto (sólo en pantalla) |

## Cambios respecto a INSTRUCCIONES_CLAUDE_CODE.md

- El proyecto vive en `proyecto/` del repositorio del curso, no en una carpeta `matriz-paralela/` aparte.
- `ComputeTarget::GPU` devuelve una **GPU simulada** en vez de lanzar `std::runtime_error`
  (decisión del equipo). La prueba correspondiente verifica que la GPU marca sus tiempos como
  simulados.
- El ancho de banda usa `(m·k + k·n + m·n)·4` en vez de `3·filas·columnas·4`, que sólo era
  correcto para matrices cuadradas.
- `inicializar_aleatorio` siembra un generador por **fila** (semilla, fila) en vez de por
  hilo: así el resultado no depende de cuántos hilos haya.
- `BenchmarkResult` tiene campos extra para la GPU (`simulado`, `kernel_ms`,
  `transferencia_ms`) y `Matriz` tiene `nombre_backend()`.
- Dentro de cada bloque se acumula en un arreglo local de 64×64 y se recorre en orden k-i-j:
  con eso MatrizCPU pasó de ~60 a ~100 GFLOPS con 16 hilos, sin intrínsecos.
