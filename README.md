# cp-6bm1-equipo11 — Cómputo Paralelo, ESCOM-IPN

## Integrantes

- Castorela Cuevas Uriel
- Espino Carvajal Marco Moisés
- Salinas Gonzales Diego Nahúm

## Contenido

- [proyecto/](proyecto/README.md): proyecto final, **La multiplicación de matrices como núcleo del Deep Learning**: librería en C++ (OpenMP + bloques de caché, GPU T4 simulada) y una red neuronal entrenada con ella.
- **Visor en línea:** https://urielbatizzzzzzzz.github.io/cp-6bm1-equipo11/ (computadora o celular).
- [documentos/COMO_CORRERLO.md](documentos/COMO_CORRERLO.md): cómo compilarlo, abrir el visor interactivo (también en vivo y desde el celular), recorrerlo en la exposición, y las capturas con su contexto para el reporte.

## Fichas técnicas

### Integrante 1 – Castorela Cuevas Uriel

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

### Integrante 2 – Espino Carvajal Marco Moisés

_Pendiente._

### Integrante 3 – Salinas Gonzales Diego Nahúm

_Pendiente._
