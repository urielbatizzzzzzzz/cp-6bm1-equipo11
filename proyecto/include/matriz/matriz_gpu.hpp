// matriz_gpu.hpp — MatrizGPU: GPU SIMULADA (no hay CUDA en este proyecto).
//
// Ninguna computadora del equipo tiene una GPU NVIDIA, así que este backend:
//   1. EJECUTA en la CPU el mismo algoritmo que correría un kernel CUDA clásico
//      de multiplicación por tiles en memoria compartida (grid de bloques de
//      TILE×TILE hilos). El resultado numérico es real y se valida en las pruebas.
//   2. ESTIMA cuánto tardaría en una GPU real con un modelo de rendimiento
//      (roofline + ocupación + transferencias PCIe), con el perfil de la tarjeta
//      recomendada para el proyecto: NVIDIA T4, la que asignan Colab y Kaggle.
//
// Los tiempos que reporta benchmark() son ESTIMADOS (BenchmarkResult::simulado
// = true), nunca mediciones. Sirven para razonar cuándo convendría una GPU; para
// cifras reales hay que medir en una GPU real (por ejemplo, la T4 de Colab).
//
// Cuando exista una GPU, una clase MatrizCUDA reemplaza a ésta en MatrizFactory
// y el código cliente no cambia.
#pragma once

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <string>

#include "matriz.hpp"

// Parámetros de la tarjeta que se simula.
struct PerfilGPU {
    std::string nombre;
    int multiprocesadores;           // SMs
    int nucleos_cuda;                // núcleos FP32 en total
    double frecuencia_ghz;           // reloj boost
    double ancho_banda_memoria_gbs;  // memoria de la GPU (GDDR6)
    double ancho_banda_pcie_gbs;     // copia CPU <-> GPU, efectiva
    double latencia_lanzamiento_us;  // costo fijo de lanzar un kernel y sincronizar
    int hilos_max_por_sm;
    // Fracción del pico que alcanza un kernel de tiles en memoria compartida sin
    // más optimizaciones (sin registros por hilo, sin tensor cores). Es un SUPUESTO
    // del modelo, no un dato de la tarjeta: los kernels "de libro" de este tipo
    // suelen quedar alrededor del 10–20 % del pico; se usa 15 %.
    double eficiencia_kernel;

    // Pico FP32: cada núcleo hace 1 FMA (= 2 FLOP) por ciclo.
    double pico_gflops() const { return nucleos_cuda * 2.0 * frecuencia_ghz; }

    // NVIDIA Tesla T4 (Turing, 2018), hoja de datos de NVIDIA:
    // 40 SMs, 2560 núcleos CUDA, boost 1.59 GHz -> 8.1 TFLOPS FP32, 16 GB GDDR6 a
    // 320 GB/s, PCIe 3.0 x16 (15.75 GB/s teóricos; ~12 GB/s efectivos con memoria
    // fijada), 1024 hilos máximos por SM.
    static PerfilGPU tesla_t4() {
        return PerfilGPU{"NVIDIA Tesla T4 (simulada)", 40, 2560, 1.59, 320.0, 12.0, 10.0, 1024, 0.15};
    }
};

// Desglose de la estimación de tiempo de una multiplicación.
struct EstimacionGPU {
    double transferencia_s;  // A y B hacia la GPU + C de regreso
    double computo_s;        // limitado por la aritmética
    double memoria_s;        // limitado por leer/escribir la memoria de la GPU
    double lanzamiento_s;
    double ocupacion;        // fracción de la GPU realmente ocupada (0..1]
    double kernel_s() const { return std::max(computo_s, memoria_s) + lanzamiento_s; }
    double total_s() const { return kernel_s() + transferencia_s; }
};

class MatrizGPU : public Matriz {
public:
    // Lado del tile: bloques de 16×16 = 256 hilos, el tamaño típico en CUDA.
    static constexpr int TILE = 16;

    MatrizGPU(int filas, int columnas, PerfilGPU perfil = PerfilGPU::tesla_t4())
        : Matriz(filas, columnas), perfil(std::move(perfil)) {}

    std::string nombre_backend() const override { return perfil.nombre; }
    const PerfilGPU& get_perfil() const { return perfil; }

    // Emula el kernel: cada iteración de (bloque_i, bloque_j) es un "bloque de
    // hilos" de CUDA que calcula un tile de C. Los arreglos locales tile_a/tile_b
    // hacen el papel de la memoria compartida (__shared__) de la GPU.
    std::unique_ptr<Matriz> multiplicar(const Matriz& otra) override {
        validar_compatible(otra);
        const int m = filas, k_total = columnas, n = otra.get_columnas();
        auto resultado = std::make_unique<MatrizGPU>(m, n, perfil);

        const float* a = get_datos().data();
        const float* b = otra.get_datos().data();
        float* c = resultado->datos.data();

        const int bloques_y = (m + TILE - 1) / TILE;  // tamaño del grid
        const int bloques_x = (n + TILE - 1) / TILE;

        // En la GPU todos los bloques del grid corren a la vez en los SMs; aquí
        // los bloques se reparten entre los núcleos de la CPU. Igual que en CUDA,
        // cada bloque es dueño de su tile de C: no hay escrituras compartidas.
        #pragma omp parallel for collapse(2) schedule(static)
        for (int bloque_i = 0; bloque_i < bloques_y; ++bloque_i) {
            for (int bloque_j = 0; bloque_j < bloques_x; ++bloque_j) {
                float tile_a[TILE][TILE];
                float tile_b[TILE][TILE];
                float acumulador[TILE][TILE] = {};  // un registro por "hilo"

                for (int t = 0; t < k_total; t += TILE) {
                    // Fase 1: cada hilo (hy, hx) copia un elemento de A y uno de B
                    // a memoria compartida; fuera de rango se rellena con 0, como
                    // hace el kernel real en los bordes.
                    for (int hy = 0; hy < TILE; ++hy) {
                        for (int hx = 0; hx < TILE; ++hx) {
                            const int fila = bloque_i * TILE + hy;
                            const int col = bloque_j * TILE + hx;
                            tile_a[hy][hx] = (fila < m && t + hx < k_total)
                                ? a[static_cast<std::size_t>(fila) * k_total + t + hx] : 0.0f;
                            tile_b[hy][hx] = (t + hy < k_total && col < n)
                                ? b[static_cast<std::size_t>(t + hy) * n + col] : 0.0f;
                        }
                    }
                    // (__syncthreads() en CUDA: aquí la fase 1 ya terminó.)

                    // Fase 2: cada hilo acumula su producto punto parcial.
                    for (int hy = 0; hy < TILE; ++hy) {
                        for (int kt = 0; kt < TILE; ++kt) {
                            const float valor_a = tile_a[hy][kt];
                            for (int hx = 0; hx < TILE; ++hx) {
                                acumulador[hy][hx] += valor_a * tile_b[kt][hx];
                            }
                        }
                    }
                }

                // Cada hilo escribe su celda de C (si está dentro de la matriz).
                for (int hy = 0; hy < TILE; ++hy) {
                    for (int hx = 0; hx < TILE; ++hx) {
                        const int fila = bloque_i * TILE + hy;
                        const int col = bloque_j * TILE + hx;
                        if (fila < m && col < n) {
                            c[static_cast<std::size_t>(fila) * n + col] = acumulador[hy][hx];
                        }
                    }
                }
            }
        }
        return resultado;
    }

    // Modelo de rendimiento de C(m×n) = A(m×k)·B(k×n) en la GPU del perfil.
    EstimacionGPU estimar(int m, int k, int n) const {
        EstimacionGPU e{};

        // Ocupación: el grid tiene ceil(m/16)·ceil(n/16) bloques de 256 hilos; cada
        // SM aloja hilos_max_por_sm/256 bloques a la vez. Los bloques se ejecutan en
        // "oleadas"; si la última oleada va medio vacía, parte de la GPU no trabaja.
        // Con matrices chicas hay pocos bloques y la GPU queda casi ociosa.
        const double bloques = std::ceil(static_cast<double>(m) / TILE) *
                               std::ceil(static_cast<double>(n) / TILE);
        const double lugares = static_cast<double>(perfil.multiprocesadores) *
                               (perfil.hilos_max_por_sm / (TILE * TILE));
        const double oleadas = std::ceil(bloques / lugares);
        e.ocupacion = bloques / (oleadas * lugares);

        // Cómputo: FLOP / (pico · eficiencia del kernel · ocupación).
        e.computo_s = flops_multiplicacion(m, k, n) /
                      (perfil.pico_gflops() * 1e9 * perfil.eficiencia_kernel * e.ocupacion);

        // Memoria de la GPU: con tiles de 16, cada elemento de A se lee n/16 veces
        // y cada uno de B m/16 veces (una por bloque que lo necesita); C se escribe una vez.
        const double bytes_gpu = (static_cast<double>(m) * k * std::ceil(static_cast<double>(n) / TILE) +
                                  static_cast<double>(k) * n * std::ceil(static_cast<double>(m) / TILE) +
                                  static_cast<double>(m) * n) * sizeof(float);
        e.memoria_s = bytes_gpu / (perfil.ancho_banda_memoria_gbs * 1e9);

        e.lanzamiento_s = perfil.latencia_lanzamiento_us * 1e-6;

        // PCIe: copiar A y B a la GPU y C de regreso (los mismos bytes mínimos).
        e.transferencia_s = bytes_minimos_multiplicacion(m, k, n) / (perfil.ancho_banda_pcie_gbs * 1e9);
        return e;
    }

    // Ejecuta la emulación una vez (verifica dimensiones y produce el resultado
    // real) y reporta el tiempo ESTIMADO por el modelo. El modelo es determinista,
    // así que repetirlo no cambia el promedio; `iteraciones` se valida y reporta
    // igual que en la CPU para que ambos backends sean intercambiables.
    BenchmarkResult benchmark(const Matriz& otra, int iteraciones = 3) override {
        if (iteraciones < 1) {
            throw std::invalid_argument("benchmark: iteraciones debe ser >= 1 (se recibió " +
                                        std::to_string(iteraciones) + ")");
        }
        auto c = multiplicar(otra);
        if (c->get_datos().empty()) throw std::logic_error("resultado vacío");

        const int m = filas, k = columnas, n = otra.get_columnas();
        const EstimacionGPU e = estimar(m, k, n);
        const double t = e.total_s();

        BenchmarkResult r;
        r.tiempo_ms = t * 1e3;
        r.gflops = flops_multiplicacion(m, k, n) / 1e9 / t;
        r.ancho_banda_gbs = bytes_minimos_multiplicacion(m, k, n) / 1e9 / t;
        r.iteraciones = iteraciones;
        r.simulado = true;
        r.transferencia_ms = e.transferencia_s * 1e3;
        r.kernel_ms = e.kernel_s() * 1e3;
        return r;
    }

private:
    PerfilGPU perfil;
};
