**Portada chingona**

**Práctica 1 – Guía de captura**

Cómputo Paralelo · 6BM1 · ESCOM-IPN

Plataformas y herramientas para cómputo paralelo · Entrega: jueves 10-sep-2026, 10:30 · etiqueta practica1

| **Equipo (NN)** | **Repositorio** | **Docente en GitHub** |
| --- | --- | --- |
| 11 | urielbatizzzzzzzz/Computo-paralelo | RORRO-0 |

| **#** | **Nombre** | **Boleta** | **Usuario GitHub** | **SO / entorno usado** |
| --- | --- | --- | --- | --- |
| 1 | Castorela Cuevas Uriel | 2025630469 | urielbatizzzzzzzz | Windows/WSL2 |
| 2 | Espino Carvajal Marco Moises | 2025630077 | Marcovsky3 | Windows/WSL2 |
| 3 | Salinas Gonzales DIego Nahum | 202563 | salinasnahum-create | Windows/WSL2 |

# Parte A – Entorno

**Windows (PowerShell admin):** wsl --install -d Ubuntu-24.04 (reiniciar, abrir Ubuntu)

**macOS:** xcode-select --install y brew install gcc libomp hwloc hyperfine (compilar con gcc-14)

**Paquetes (Ubuntu / WSL2)**

sudo apt update

sudo apt install -y build-essential gcc g++ make git python3 python3-pip python3-venv hwloc time hyperfine linux-tools-common linux-tools-generic

python3 -m venv ~/cp-env && source ~/cp-env/bin/activate

pip install numpy matplotlib pandas

**Verificación → guardar salida completa en practicas/practica1/entorno.txt**

gcc --version | head -1

g++ --version | head -1

python3 --version && python3 -c "import numpy; print('numpy', numpy.\_\_version\_\_)"

git --version

echo | gcc -fopenmp -dM -E - | grep -i openmp

**Prueba OpenMP (crear hello\_omp.c; código en §3 de la práctica)**

gcc -fopenmp hello\_omp.c -o hello\_omp

OMP\_NUM\_THREADS=1 ./hello\_omp

OMP\_NUM\_THREADS=4 ./hello\_omp # deben salir 4 líneas

| **Verificación** | **Integrante 1** | **Integrante 2** | **Integrante 3** |
| --- | --- | --- | --- |
| **gcc --version** | gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0 |  |  |
| **g++ --version** | g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0 |  |  |
| **Python / NumPy** | Python 3.12.3  numpy 2.5.3 |  |  |
| **git --version** | git version 2.43.0 |  |  |
| **OpenMP (\_OPENMP definido)** | #define \_OPENMP 201511 |  |  |
| **hello\_omp 1 hilo (nº líneas)** | 1 |  |  |
| **hello\_omp 4 hilos (nº líneas)** | 4 |  |  |
| **entorno.txt guardado** | ☑ | ☐ | ☐ |

# Parte B – Ficha técnica del hardware

lscpu

nproc

lscpu | grep -o -w -E 'sse4\_2|avx|avx2|avx512f|fma|asimd|neon' | sort -u

free -h

lstopo-no-graphics --of console # en Ubuntu 24.04 "lstopo --no-graphics" intenta abrir una ventana y se cuelga

cat /sys/devices/system/cpu/cpu0/cpufreq/scaling\_governor 2>/dev/null

nvidia-smi # solo si hay GPU NVIDIA local

python3 -c "import numpy; numpy.show\_config()" | grep -i -A3 blas

**macOS:** sysctl -n machdep.cpu.brand\_string hw.physicalcpu hw.logicalcpu hw.memsize y sysctl -a | grep -i cache

### Ficha – Integrante 1: Uriel Castorela Cuevas

| **Campo** | **Valor** |
| --- | --- |
| **Modelo de CPU** | AMD Ryzen AI 7 350 w/ Radeon 860M (x86\_64, Zen 5) |
| **Núcleos físicos / hilos lógicos** | 8 / 16 (4 Zen 5 + 4 Zen 5c, 2 hilos por núcleo) |
| **Frecuencia base / turbo** | 2.0 GHz / hasta 5.0 GHz |
| **Caché L1d / L2 / L3** | 48 KiB por núcleo (384 KiB en total) / 1 MiB por núcleo (8 MiB en total) / 16 MiB compartida |
| **Memoria RAM** | 16 GB LPDDR5X-7500 Samsung (15.2 GB utilizables en Windows; WSL2 ve 5.8 GiB más 4 GiB de swap) |
| **Extensiones vectoriales** | sse4\_2, avx, avx2, fma, avx512f |
| **Sistema operativo y kernel** | Ubuntu 24.04.5 LTS en WSL2 · kernel 6.18.33.2-microsoft-standard-WSL2 · anfitrión Windows 11 Home 10.0.26200 |
| **Compilador** | gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0, OpenMP 201511 (4.5) |
| **Python / NumPy / BLAS** | Python 3.12.3 / NumPy 2.5.3 / OpenBLAS 0.3.34 (scipy-openblas, DYNAMIC\_ARCH, núcleo Haswell) |
| **GPU (si hay)** | AMD Radeon 860M integrada (512 MB dedicados). No hay GPU NVIDIA, así que nvidia-smi no aplica. |
| **Condiciones (corriente, modo rendimiento, apps cerradas)** | Medido el 2026-10-03, 23:07–23:11 (UTC−6), **en batería** (73 %, descargando), plan de energía **Equilibrado**, VS Code abierto. No cumple lo que pide la guía (laptop conectada, modo rendimiento): conviene repetir `run_all.sh` conectada. |

### Ficha – Integrante 2: \_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_

| **Campo** | **Valor** |
| --- | --- |
| **Modelo de CPU** |  |
| **Núcleos físicos / hilos lógicos** |  |
| **Frecuencia base / turbo** |  |
| **Caché L1d / L2 / L3** |  |
| **Memoria RAM** |  |
| **Extensiones vectoriales** |  |
| **Sistema operativo y kernel** |  |
| **Compilador** |  |
| **Python / NumPy / BLAS** |  |
| **GPU (si hay)** |  |
| **Condiciones (corriente, modo rendimiento, apps cerradas)** |  |

### Ficha – Integrante 3: \_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_\_

| **Campo** | **Valor** |
| --- | --- |
| **Modelo de CPU** |  |
| **Núcleos físicos / hilos lógicos** |  |
| **Frecuencia base / turbo** |  |
| **Caché L1d / L2 / L3** |  |
| **Memoria RAM** |  |
| **Extensiones vectoriales** |  |
| **Sistema operativo y kernel** |  |
| **Compilador** |  |
| **Python / NumPy / BLAS** |  |
| **GPU (si hay)** |  |
| **Condiciones (corriente, modo rendimiento, apps cerradas)** |  |

# Parte C – Medición de tiempos

**Protocolo (obligatorio):** 1 calentamiento descartado · ≥5 repeticiones · promedio ± desv. est. · declarar n, hardware, banderas, hilos y fecha · sin E/S en la región medida · usar el resultado (checksum) · si desv. > 10 % del promedio, investigar.

**Relojes:** C → clock\_gettime(CLOCK\_MONOTONIC) · Python → time.perf\_counter() (no time.time()).

hyperfine --warmup 1 --runs 5 ./matmul\_03 512

/usr/bin/time -v ./matmul\_03 512

| **Medición (matmul\_03 512)** | **Integrante 1** | **Integrante 2** | **Integrante 3** |
| --- | --- | --- | --- |
| **hyperfine: promedio ± desv.** | 3.180 s ± 0.053 s (programa completo: calentamiento + 5 matmul de 512, ≈ 0.53 s c/u) |  |  |
| **time -v: tiempo de pared** | 3.22 s |  |  |
| **time -v: tiempo usuario / sistema** | 3.19 s / 0.00 s |  |  |
| **time -v: Max. resident set size** | 7 840 KB (3 matrices 512² de double = 6 MiB + runtime) |  |  |

# Parte D – Línea base secuencial (matmul)

**Archivos en practicas/practica1/src/:** matmul.c, Makefile, matmul\_pure.py, matmul\_numpy.py, hello\_omp.c

**Archivos en practicas/practica1/scripts/:** run\_all.sh, plot.py (código completo en §6 de la práctica)

cd practicas/practica1/src

make

./matmul\_03 512 5 c\_03 # prueba rápida: debe dar líneas CSV

bash ../scripts/run\_all.sh # ~5 min, laptop conectada

cd .. && python3 scripts/plot.py # genera results/resumen.csv y practica1.png

gcc -O3 -march=native -S matmul.c # buscar vfmadd / vmulpd (x86) o fmla (ARM)

**Regla V1:** la línea base se mide con OMP\_NUM\_THREADS=1 OPENBLAS\_NUM\_THREADS=1 MKL\_NUM\_THREADS=1.

**Máquina en la que se midió esta tabla:** Integrante ☑ 1 ☐ 2 ☐ 3 · Fecha: 2026-10-03 · Banderas: gcc 13.3 `-O0` / `-O2` / `-O3 -march=native`, 1 hilo (regla V1); `numpy` con todos los hilos (16)

### Tabla resumen (promedio ± desv. est., GFLOPS)

| **Variante** | **n** | **Promedio [s]** | **Desv. est. [s]** | **Desv. rel. (%)** | **GFLOPS** |
| --- | --- | --- | --- | --- | --- |
| c\_00 | 256 | 0.111145 | 0.006828 | 6.1 | 0.303 |
| c\_00 | 512 | 0.872471 | 0.055779 | 6.4 | 0.309 |
| c\_00 | 1024 | 7.935070 | 0.134129 | 1.7 | 0.271 |
| c\_02 | 256 | 0.044026 | 0.002757 | 6.3 | 0.764 |
| c\_02 | 512 | 0.520957 | 0.021429 | 4.1 | 0.516 |
| c\_02 | 1024 | 8.042280 | 0.314408 | 3.9 | 0.267 |
| c\_03 | 256 | 0.043505 | 0.002428 | 5.6 | 0.773 |
| c\_03 | 512 | 0.530425 | 0.019012 | 3.6 | 0.507 |
| c\_03 | 1024 | 8.240440 | 0.534345 | 6.5 | 0.261 |
| py\_puro | 64 | 0.014500 | 0.002170 | 15.0 | 0.037 |
| py\_puro | 128 | 0.119710 | 0.009274 | 7.7 | 0.035 |
| py\_puro | 256 | 1.087510 | 0.202048 | 18.6 | 0.032 |
| numpy | 256 | 0.001262 | 0.000485 | 38.4 | 29.790 |
| numpy\_1hilo | 256 | 0.001516 | 0.000262 | 17.3 | 22.578 |
| numpy | 512 | 0.005523 | 0.002789 | 50.5 | 60.972 |
| numpy\_1hilo | 512 | 0.012805 | 0.002656 | 20.7 | 21.552 |
| numpy | 1024 | 0.021449 | 0.003812 | 17.8 | 102.766 |
| numpy\_1hilo | 1024 | 0.091372 | 0.006238 | 6.8 | 23.584 |
| numpy | 2048 | 0.121989 | 0.012244 | 10.0 | 141.959 |
| numpy\_1hilo | 2048 | 0.752359 | 0.036948 | 4.9 | 22.878 |

☑ results/c.csv ☑ py\_puro.csv ☑ numpy.csv ☑ resumen.csv ☑ practica1.png

### Pico teórico (uno por procesador)

Pico = núcleos × GHz × FLOP/ciclo/núcleo

| **Unidad vectorial (doble precisión)** | **FLOP/ciclo/núcleo** |
| --- | --- |
| **Referencia** | Escalar 2 · SSE2 4 · AVX 8 · AVX2+FMA 16 · AVX-512+FMA 32 · Apple M (NEON, 4 unidades) 16 |

| **Campo** | **Integrante 1** | **Integrante 2** | **Integrante 3** |
| --- | --- | --- | --- |
| **Núcleos** | 8 físicos (16 hilos) |  |  |
| **Frecuencia usada [GHz]** | 2.0 (base; turbo hasta 5.0) |  |  |
| **FLOP/ciclo/núcleo (y por qué)** | 16: tiene avx512f, pero en Zen 5 móvil la ruta AVX-512 es de 256 bits; 2 FMA × 4 doubles × 2 FLOP, igual que AVX2+FMA |  |  |
| **Pico teórico [GFLOPS]** | 8 × 2.0 × 16 = 256 |  |  |
| **Mejor GFLOPS en C** | 0.773 (c\_03, n=256) |  |  |
| **% del pico (C)** | 0.30 % (≈ 2.4 % del pico de 1 núcleo, 32 GFLOPS) |  |  |
| **GFLOPS NumPy todos los hilos** | 142.0 (n=2048) |  |  |
| **% del pico (NumPy)** | 55.5 % |  |  |

### Preguntas guía (responder con números de los CSV)

**1. Nivel de optimización (n=1024)**

| **t -O0 [s]** | **t -O3 -march=native [s]** | **Razón (×)** | **Instrucciones vectoriales encontradas** |
| --- | --- | --- | --- |
| 7.935 | 8.240 | 0.96 | `vfmadd231sd`, `vfmadd132sd`, `vmulsd`, `vaddsd` (escalares, sufijo `sd`); `vmulpd` sólo en la inicialización |

Explicación (¿qué hace el compilador sin hilos?):

| Con `-O3` el compilador deja `s` y los índices en registros (en `-O0` cada operación lee y escribe memoria) y fusiona `s += a*b` en una FMA. Por eso en n=256, donde todo cabe en caché, gana 2.6×. Pero **no vectoriza** el ciclo interno: es una suma en orden fijo y reordenarla cambia el redondeo, lo que sólo permite `-ffast-math`; además `B[k][j]` se recorre por columna (saltos de n·8 bytes). En n=1024, B ocupa 8 MiB y casi cada acceso a B falla en caché/TLB: el tiempo lo domina la memoria y las tres banderas dan prácticamente lo mismo (0.96×). |
| --- |

**2. Python puro vs NumPy (n=256)**

| **t Python puro [s]** | **t NumPy [s]** | **Razón (×)** |
| --- | --- | --- |
| 1.0875 | 0.001262 | 862 |

Causa (a) intérprete vs compilado / (b) BLAS (caché, vectorización, hilos):

| (a) Intérprete: el mismo algoritmo ingenuo en C `-O3` tarda 0.0435 s, así que Python puro es 25× más lento sólo por interpretar (cada `+` y `*` crea objetos `float` y despacha dinámicamente). (b) BLAS: NumPy con 1 hilo tarda 0.001516 s, 29× menos que el C ingenuo, gracias a bloques que caben en caché, un microkernel vectorial con FMA y el empaquetado de B. Los hilos casi no aportan en n=256 (1.2×): hay muy poco trabajo que repartir. |
| --- |

**3. Paralelismo oculto (n=2048)**

| **t numpy [s]** | **t numpy\_1hilo [s]** | **cpu\_over\_wall (numpy)** | **Hilos usados** |
| --- | --- | --- | --- |
| 0.1220 | 0.7524 | 15.9 | 16, todos los hilos lógicos (speedup 6.2×) |

Implicación para medir una versión "secuencial":

| `A @ B` parece una sola operación secuencial, pero OpenBLAS lanza 16 hilos por su cuenta: el proceso consume 15.9 s de CPU por cada segundo real. Si no se fija `OPENBLAS_NUM_THREADS=1` (y `OMP_`/`MKL_`), la "línea base secuencial" es en realidad paralela y cualquier speedup posterior se subestima unas 6 veces. Por eso existe la regla V1 y hay que reportar cuántos hilos se usaron. |
| --- |

**4. Pico teórico → tabla de arriba**

¿Por qué la versión ingenua está lejos del pico aun con -O3?

| Llega a 0.77 GFLOPS, 0.30 % del pico. (1) Usa 1 de 8 núcleos. (2) Es escalar: procesa un double por instrucción cuando el núcleo puede hacer 16 FLOP por ciclo. (3) Cada FMA depende de la anterior (`s`), así que espera su latencia (~4 ciclos) en vez de lanzarse cada ciclo. (4) Lo peor: `B[k][j]` se lee por columna; cada carga trae una línea de caché de 64 B de la que sólo se usan 8 B, y para n≥512 casi cada acceso falla en caché/TLB. Por eso los GFLOPS de c\_03 *bajan* al crecer n (0.77 → 0.51 → 0.26). BLAS resuelve (2)–(4) con bloques que caben en L1/L2 y microkernels vectoriales. |
| --- |

**5. Variabilidad**

| **Mayor desv. relativa (%)** | **Configuración (variante, n)** | **Causa atribuida** |
| --- | --- | --- |
| 50.5 % | numpy, n=512 | Cada corrida dura ~6 ms con 16 hilos: despertar y sincronizar los hilos de OpenBLAS, y el planificador de Windows más la VM de WSL2, pesan tanto como el cálculo. Además se midió en batería con plan Equilibrado (la frecuencia varía). Las variantes de C, que duran más y usan 1 hilo, quedan entre 1.7 % y 6.5 %. Para reducirla: medir conectado, más repeticiones, o repetir la operación varias veces dentro de la región medida. |

**6. CPU vs GPU → tablas de la Parte E**

| **Razón CPU/GPU n=256** | **Razón CPU/GPU n=4096** |
| --- | --- |
|  |  |

¿Por qué en n pequeño la GPU no gana? ¿Por qué el valor sin synchronize() es falso?

| *(Borrador conceptual; completar con los números del notebook.)* En n=256 hay sólo 2·256³ ≈ 34 MFLOP: la CPU lo hace en ~1.3 ms (tabla de la Parte D) y en la GPU el costo fijo de lanzar el kernel y sincronizar (decenas de µs), más la ocupación incompleta de sus miles de núcleos, pesa tanto como el cálculo. En n=4096 hay ~137 GFLOP y ahí sí domina el cómputo masivamente paralelo de la GPU. Sin `synchronize()` el valor es falso porque las llamadas de CuPy son asíncronas: `dA @ dB` sólo encola el kernel y regresa de inmediato, así que el reloj mide el lanzamiento (µs) y no la multiplicación. |
| --- |

# Parte E – GPU (Colab / Kaggle)

**Colab:** Entorno de ejecución → Cambiar tipo de entorno → T4 GPU

**Kaggle:** Settings → Phone verification; en el notebook Settings → Accelerator → GPU

**Al terminar:** desconectar / Stop session. Descargar .ipynb con salidas → notebooks/p1\_gpu.ipynb

# Celda 1

!nvidia-smi

!nvcc --version | tail -1

import time

import numpy as np

import cupy as cp

print(cp.cuda.runtime.getDeviceProperties(0)["name"].decode(), "| CuPy", cp.\_\_version\_\_)

# Celda 2 – medir() y ciclo n = 256, 1024, 4096: código completo en §7 de la práctica

sync = cp.cuda.Device().synchronize

| **Cuenta** | **Integrante 1** | **Integrante 2** | **Integrante 3** |
| --- | --- | --- | --- |
| **Cuenta Colab creada** | ☐ | ☐ | ☐ |
| **GPU asignada en Colab (modelo)** |  |  |  |
| **Cuenta Kaggle creada** | ☐ | ☐ | ☐ |
| **Verificación telefónica Kaggle** | ☐ | ☐ | ☐ |
| **Fecha/hora de captura nvidia-smi** |  |  |  |
| **Captura nvidia-smi guardada** | ☐ | ☐ | ☐ |
| **Versión CUDA / CuPy** |  |  |  |

### CPU vs GPU – Integrante 1 (☐ Colab ☐ Kaggle · GPU: \_\_\_\_\_\_\_\_)

| **n** | **CPU NumPy [s] ±** | **GPU CuPy [s] ±** | **Speedup (×)** | **Sin sync [s] (incorrecto)** |
| --- | --- | --- | --- | --- |
| 256 |  |  |  |  |
| 1024 |  |  |  |  |
| 4096 |  |  |  |  |

### CPU vs GPU – Integrante 2 (☐ Colab ☐ Kaggle · GPU: \_\_\_\_\_\_\_\_)

| **n** | **CPU NumPy [s] ±** | **GPU CuPy [s] ±** | **Speedup (×)** | **Sin sync [s] (incorrecto)** |
| --- | --- | --- | --- | --- |
| 256 |  |  |  |  |
| 1024 |  |  |  |  |
| 4096 |  |  |  |  |

### CPU vs GPU – Integrante 3 (☐ Colab ☐ Kaggle · GPU: \_\_\_\_\_\_\_\_)

| **n** | **CPU NumPy [s] ±** | **GPU CuPy [s] ±** | **Speedup (×)** | **Sin sync [s] (incorrecto)** |
| --- | --- | --- | --- | --- |
| 256 |  |  |  |  |
| 1024 |  |  |  |  |
| 4096 |  |  |  |  |

# Parte F – Repositorio

# Crear repo privado cp-6bm1-equipoNN en GitHub; agregar a los 3 integrantes y a RORRO-0

git clone git@github.com:<usuario>/cp-6bm1-equipoNN.git && cd cp-6bm1-equipoNN

mkdir -p practicas/practica1/{src,scripts,results,notebooks} proyecto

touch README.md .gitignore practicas/README.md

git add . && git commit -m "Estructura inicial" && git push

```
cp-6bm1-equipoNN/
├── README.md         # integrantes, fichas técnicas
├── .gitignore        # binarios, cp-env/, __pycache__/, .ipynb_checkpoints/
├── practicas/
│   ├── README.md     # compilar y ejecutar TODO con dos comandos
│   └── practica1/
│       ├── entorno.txt
│       ├── src/        # matmul.c, matmul_pure.py, matmul_numpy.py,
│       │               # hello_omp.c, Makefile
│       ├── scripts/    # run_all.sh, plot.py
│       ├── results/    # c.csv, py_puro.csv, numpy.csv, resumen.csv,
│       │               # practica1.png
│       ├── notebooks/  # p1_gpu.ipynb (con salidas)
│       └── reporte.pdf
└── proyecto/
```

| **Repositorio** | **Integrante 1** | **Integrante 2** | **Integrante 3** |
| --- | --- | --- | --- |
| **Colaborador agregado** | ☐ | ☐ | ☐ |
| **Primer commit propio (hash)** |  |  |  |
| **Nº de commits** |  |  |  |

☐ Docente RORRO-0 agregado ☑ CSV y PNG versionados ☑ Binarios en .gitignore

**Entrega**

git tag -a practica1 -m "Entrega Práctica 1" && git push --tags

# Reporte (máx. 6 cuartillas + anexos)

☐ 1. Portada ☐ 2. Entorno y ficha técnica (una por integrante) ☐ 3. Metodología ☐ 4. Resultados (tabla + 2 gráficas) ☐ 5. Análisis (6 preguntas) ☐ 6. GPU ☐ 7. Problemas ☐ 8. Conclusiones (5-8 líneas) ☐ 9. Uso de IA ☐ 10. Contribución

### Problemas encontrados y cómo se resolvieron

| **#** | **Integrante** | **Problema** | **Solución** |
| --- | --- | --- | --- |
| 1 | Uriel Castorela | `lstopo --no-graphics` se quedaba colgado en WSL2 (Ubuntu 24.04 no reconoce la opción e intenta abrir una ventana). | Usar `lstopo-no-graphics --of console`. |
| 2 | Uriel Castorela | Con `-std=c11`, `gcc -O3 -march=native` no generaba `vfmadd` (en modo ISO C se desactiva la fusión multiplicación-suma, `-ffp-contract=off`). | Compilar sin `-std=c11`, como en la guía (modo GNU por defecto); ya aparecen `vfmadd231sd`/`vfmadd132sd`. |
| 3 |  |  |  |

### Uso de IA

| **Integrante** | **Herramienta** | **Para qué se usó** | **Qué se verificó a mano** |
| --- | --- | --- | --- |
| 1 | Claude Code (Claude Opus 5.5) | Escribir matmul.c, Makefile, matmul\_pure.py, matmul\_numpy.py, hello\_omp.c, run\_all.sh, plot.py y p1\_gpu.ipynb; correr las mediciones en WSL2 y redactar borradores de las respuestas. |  |
| 2 |  |  |  |
| 3 |  |  |  |

### Contribución individual

| **Integrante** | **Qué hizo** | **%** |
| --- | --- | --- |
| 1 |  |  |
| 2 |  |  |
| 3 |  |  |
| Total |  | 100 % |

### Conclusiones (5-8 líneas)

|  |
| --- |

# Lista de verificación final

| **Ítem** | **Integrante 1** | **Integrante 2** | **Integrante 3** |
| --- | --- | --- | --- |
| **Linux/WSL2 con gcc -fopenmp verificado** | ☑ | ☐ | ☐ |
| **Ficha técnica completa** | ☑ | ☐ | ☐ |
| **matmul\_03 512 produce CSV** | ☑ | ☐ | ☐ |
| **Colab con GPU (captura nvidia-smi)** | ☐ | ☐ | ☐ |
| **Kaggle creada + verificación telefónica** | ☐ | ☐ | ☐ |
| **Notebook p1\_gpu.ipynb con salidas** | ☐ | ☐ | ☐ |
| **Commits propios en el repo** | ☐ | ☐ | ☐ |
| **Puede explicar/modificar cualquier archivo (revisión oral)** | ☐ | ☐ | ☐ |

**Equipo:** ☐ etiqueta practica1 subida ☐ reporte.pdf en el repo ☐ sección "Uso de IA" incluida (−5 pts si falta)
