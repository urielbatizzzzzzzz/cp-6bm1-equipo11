# La multiplicación de matrices como núcleo del Deep Learning (proyecto final)

**Equipo 11** — Castorela Cuevas Uriel, Espino Carvajal Marco Moisés, Salinas Gonzales Diego Nahúm  
ESCOM-IPN · Cómputo Paralelo

## Qué hace y por qué

Una red neuronal es, en el fondo, una cadena de multiplicaciones de matrices: cada capa
multiplica sus entradas por una tabla de pesos, y aprender (retropropagación) son más
multiplicaciones. Si esa operación se hace más rápida, casi toda la IA se vuelve más rápida.

Este proyecto es una pequeña librería en C++ que multiplica matrices de `float` en la CPU
mucho más rápido que el triple ciclo de libro, y lo demuestra **entrenando una red neuronal
de verdad** con ella (`./build/red_neuronal`): el 99.7 % de las operaciones del
entrenamiento resultan ser multiplicaciones de matrices.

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
│   └── matriz_utils.hpp     # inicializar, validar, imprimir, transponer, bias, ReLU, actualizar
├── apps/
│   ├── red_neuronal.hpp     # la red (capas, adelante/atrás) y los dígitos sintéticos
│   ├── red_neuronal.cpp     # entrena una red 784-512-256-10: la multiplicación como núcleo
│   ├── visor.cpp            # corre todo y escribe visor/datos.js y visor/pesos.js
│   ├── en_vivo.cpp          # servidor web mínimo: el visor en vivo (sockets POSIX + SSE)
│   ├── sistema.hpp          # CPU, corriente y base64 (lo comparten visor y en_vivo)
│   ├── demo.cpp             # verificación, capa densa, ingenuo vs optimizado, GPU simulada
│   └── benchmark.cpp        # barrido tamaños × hilos -> resultados.csv
├── visor/
│   ├── index.html, estilo.css, js/   # el visor: sin internet ni dependencias
│   ├── datos.js             # mediciones, generado por ./build/visor
│   └── pesos.js             # la red entrenada (8 bits), generado por ./build/visor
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
ctest --test-dir build           # pruebas (78 verificaciones)
./build/red_neuronal             # entrena la red neuronal y muestra dónde se va el tiempo (~10 s)
./build/visor                    # mide todo y escribe visor/datos.js y pesos.js (~1–2 min)
./build/en_vivo                  # visor en vivo en http://localhost:8077 (Ctrl+C para salir)
./build/demo                     # verificación, capa densa, ingenuo vs optimizado (~30 s)
./build/benchmark                # barrido -> resultados.csv y resultados_gpu_simulada.csv (~1 min)
python3 scripts/graficar_resultados.py   # -> graficas.png (requiere ~/cp-env con pandas y matplotlib)
```

`./build/benchmark carpeta 10` guarda los CSV en `carpeta` y usa 10 repeticiones en vez de 5.

## Verlo funcionar: el visor

Guía completa (red, celular, exposición y capturas para el reporte):
[documentos/COMO_CORRERLO.md](../documentos/COMO_CORRERLO.md).

```bash
./build/visor      # mide todo y escribe visor/datos.js y visor/pesos.js (~1-2 min)
./build/en_vivo    # sirve el visor en http://localhost:8077 y corre la librería en vivo
```

En línea (también en el celular): **https://urielbatizzzzzzzz.github.io/cp-6bm1-equipo11/**,
publicado desde `visor/` con GitHub Actions. `visor/index.html` también se abre con doble clic (sin servidor ni internet); ya trae datos
medidos. Diez pestañas, en lenguaje sencillo, para computadora y celular:

1. **¿Qué es multiplicar?** Una 4×4 que se toca casilla por casilla, y una simulación de caché
   («escritorio» contra «almacén»): mismas cuentas, 528 contra 64 viajes a la RAM.
2. **Hilos trabajando.** Traza real (`multiplicar_con_traza`): qué hilo calculó cada bloque y cuándo.
3. **Pruébalo tú.** El mismo algoritmo por bloques en Web Workers, en el dispositivo de quien mira,
   pintando cada bloque cuando termina; compara 1 contra N empleados y contra el método normal.
4. **¿Cuánto más rápido?** Ingenuo contra MatrizCPU y aceleración por hilos.
5. **La red aprende.** Pérdida, exactitud, confusión y lo que aprendió cada neurona.
6. **Dibuja un dígito.** La red entrenada en C++ (pesos exportados en 8 bits a `pesos.js`) lee lo
   que dibujas con 3 multiplicaciones de matrices, en tiempo real.
7. **Videojuegos 3D.** Una dona que se gira con el dedo: V(N×4)·R(4×4) en cada cuadro.
8. **Tarjeta gráfica** T4 simulada (estimaciones).
9. **En vivo** (requiere `./build/en_vivo`): uso de cada núcleo y GFLOPS por vuelta, entrenamiento de
   la red paso a paso y grabación de una traza nueva, transmitidos con Server-Sent Events.
10. **Dónde se usa.**

Tiene un **modo presentación** (letra grande, guion por pestaña, flechas ← →) y explicaciones
de los términos técnicos al tocarlos. Si se mide con la laptop en batería, el visor lo indica.

## La red neuronal: la multiplicación como núcleo

`./build/red_neuronal` entrena con descenso de gradiente un perceptrón multicapa

```
entrada 784 -> 512 (ReLU) -> 256 (ReLU) -> 10 (softmax)      535 818 parámetros
```

usando sólo `MatrizFactory`, `Matriz` y `MatrizUtils`. Cada paso de entrenamiento (un
lote de 256 ejemplos) hace **8 multiplicaciones de matrices**:

| Fase | Operación | Multiplicaciones |
|---|---|---|
| Hacia adelante | Z = X·W en cada capa | 3 |
| Hacia atrás | dW = Xᵀ·dZ en cada capa | 3 |
| Hacia atrás | dX = dZ·Wᵀ para pasar el error a la capa anterior | 2 |

Los datos son **dígitos 0–9 sintéticos de 28×28** con la forma de MNIST: el programa dibuja
cada dígito como en un display de 7 segmentos, con tamaño, grosor y posición al azar
(±2 píxeles) y ruido gaussiano (σ = 0.35). 10 240 imágenes de entrenamiento y 2 048 de
prueba. No se descarga nada y todo es reproducible con semillas fijas.

Resultados (`./build/visor`, 2026-12-07, en batería; los tiempos varían entre corridas):

| | Resultado |
|---|---|
| Exactitud en prueba | 9.3 % (azar) → **90.9 %** en 10 épocas (98.8 % en entrenamiento) |
| Operaciones que son multiplicaciones | **99.7 %** (616 MFLOP contra ~1.7 MFLOP por paso) |
| Tiempo que es multiplicar | ~70 % de la época (mediana de 3), a ~100 GFLOPS |
| Una época con MatrizCPU | 0.35 s |
| Una época con el método ingenuo | ~50 s (estimado con 2 pasos medidos): **~140× más lento** |

Lo que muestra:

- **La multiplicación es el núcleo**: casi todo el cálculo de entrenar una red es
  multiplicar matrices. Acelerarla es lo que convierte ~8 minutos (ingenuo) en menos de 4 segundos.
- **Ley de Amdahl**: aunque sólo el 0.3 % de las operaciones no son multiplicaciones, se
  llevan ~30 % del tiempo, porque son operaciones baratas que leen y escriben mucha
  memoria (bias, ReLU, transpuestas, actualizar 535 818 pesos). Una vez que la
  multiplicación es rápida, el resto se vuelve el cuello de botella; por eso las librerías
  reales "fusionan" esas operaciones con la multiplicación.
- **Las multiplicaciones delgadas rinden poco**: (256×256)·(256×10) sólo tiene 4 bloques de
  salida para 16 hilos. Además, entre llamadas los hilos de OpenMP se duermen y despertarlos
  en WSL2 cuesta: con `OMP_WAIT_POLICY=ACTIVE ./build/red_neuronal` (hilos esperando
  despiertos) esa multiplicación bajó de 1.3 ms a 0.13 ms.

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
  64×64: uno por hilo. Con 16 hilos WSL2 ocupa los 16 núcleos virtuales; si Windows le quita
  uno solo (VS Code, el propio sistema), todos esperan a ese bloque. Con 8 hilos sobran
  núcleos libres y no pasa. (Se descartó que fuera el costo de despertar hilos: con
  `OMP_WAIT_POLICY=ACTIVE` sigue igual.) Con matrices chicas conviene usar menos hilos.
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
chico), no para presumir cifras: los números reales hay que medirlos en una GPU real (por ejemplo en
Colab). Cuando haya una GPU, una `MatrizCUDA` reemplaza a `MatrizGPU` en `MatrizFactory` y el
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
- `benchmark()` usa `std::chrono::steady_clock` en vez de `high_resolution_clock`: en
  Linux/WSL2 éste es el reloj del sistema, que se ajusta con saltos, y llegó a dar un tiempo
  negativo en una medición.
- Dentro de cada bloque se acumula en un arreglo local de 64×64 y se recorre en orden k-i-j:
  con eso MatrizCPU pasó de ~60 a ~100 GFLOPS con 16 hilos, sin intrínsecos.
- Se agregó `apps/red_neuronal.cpp` (entrenamiento completo de una red) y, en
  `MatrizUtils`, las operaciones que la rodean: `transponer`, `sumar_vector_fila`,
  `sumar_columnas`, `escalar_y_sumar`, `aplicar` y `combinar`.
