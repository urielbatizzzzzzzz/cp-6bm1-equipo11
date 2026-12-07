// demo.cpp — Demostración del proyecto con datos medidos en esta máquina.
//
//  1. Verificación: identidad × B = B.
//  2. Capa densa de una red neuronal: Y = ReLU(X·W + bias).
//  3. Tabla: método ingenuo (1 hilo, sin bloques) contra MatrizCPU.
//  4. GPU simulada (T4): estimación de tiempos contra la CPU medida.
//
// Como todo código cliente, sólo usa MatrizFactory / Matriz / MatrizUtils:
// aquí no hay #pragma omp ni tamaño de bloque.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

#include "matriz/matriz_factory.hpp"
#include "matriz/matriz_utils.hpp"

// Método "normal" de referencia: triple ciclo i-j-k, un hilo, sin bloques.
// Vive aquí (no en include/) porque no es parte de la librería: es la vara de medir.
static std::unique_ptr<Matriz> multiplicar_ingenuo(const Matriz& a, const Matriz& b) {
    const int m = a.get_filas(), k_total = a.get_columnas(), n = b.get_columnas();
    const std::vector<float>& da = a.get_datos();
    const std::vector<float>& db = b.get_datos();
    std::vector<float> c(static_cast<std::size_t>(m) * n);
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < n; ++j) {
            float suma = 0.0f;
            for (int k = 0; k < k_total; ++k) {
                suma += da[static_cast<std::size_t>(i) * k_total + k] *
                        db[static_cast<std::size_t>(k) * n + j];
            }
            c[static_cast<std::size_t>(i) * n + j] = suma;
        }
    }
    auto resultado = MatrizFactory::crear(m, n, ComputeTarget::CPU);
    for (int i = 0; i < m; ++i)
        for (int j = 0; j < n; ++j) resultado->set(i, j, c[static_cast<std::size_t>(i) * n + j]);
    return resultado;
}

static double segundos_desde(std::chrono::steady_clock::time_point inicio) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - inicio).count();
}

static void titulo(const char* texto) { std::printf("\n=== %s ===\n", texto); }

int main() {
    std::printf("Multiplicación de matrices paralela — Equipo 11, Cómputo Paralelo (ESCOM-IPN)\n");
    std::printf("Hilos lógicos disponibles: %u · datos en float (32 bits)\n",
                std::thread::hardware_concurrency());

    // ---------------------------------------------------------------- 1
    titulo("1. Verificación: identidad x B = B");
    {
        const int n = 300;  // a propósito no es múltiplo de 64
        auto identidad = MatrizFactory::crear(n, n);
        auto b = MatrizFactory::crear(n, n);
        MatrizUtils::inicializar_identidad(*identidad);
        MatrizUtils::inicializar_aleatorio(*b);
        auto c = *identidad * *b;
        std::printf("  n = %d, backend: %s\n", n, identidad->nombre_backend().c_str());
        std::printf("  ¿I·B coincide con B (tolerancia 1e-4)? %s\n",
                    MatrizUtils::validar_resultado(*b, *c) ? "SÍ" : "NO");
        MatrizUtils::imprimir(*c, 3, 4);
    }

    // ---------------------------------------------------------------- 2
    titulo("2. Capa densa de una red neuronal: Y = ReLU(X·W + bias)");
    {
        // Un lote de 256 imágenes de 28x28 (784 valores) entra a una capa de 512
        // neuronas: exactamente la operación que repite una red miles de veces.
        const int lote = 256, entradas = 784, salidas = 512;
        auto x = MatrizFactory::crear(lote, entradas);
        auto w = MatrizFactory::crear(entradas, salidas);
        auto bias = MatrizFactory::crear(1, salidas);
        MatrizUtils::inicializar_aleatorio(*x, 1);
        MatrizUtils::inicializar_aleatorio(*w, 2);
        MatrizUtils::inicializar_aleatorio(*bias, 3);

        const auto inicio = std::chrono::steady_clock::now();
        auto y = x->multiplicar(*w);
        const double t_mult = segundos_desde(inicio);

        // Bias + ReLU: O(lote·salidas), despreciable frente a la multiplicación O(lote·entradas·salidas).
        int activas = 0;
        for (int i = 0; i < lote; ++i) {
            for (int j = 0; j < salidas; ++j) {
                const float valor = std::max(0.0f, y->get(i, j) + bias->get(0, j));
                y->set(i, j, valor);
                activas += valor > 0.0f;
            }
        }
        const BenchmarkResult r = x->benchmark(*w, 5);
        std::printf("  X[%d x %d] · W[%d x %d] + bias[%d] -> Y[%d x %d]\n", lote, entradas,
                    entradas, salidas, salidas, lote, salidas);
        std::printf("  Primera pasada: %.3f ms · neuronas activas tras ReLU: %.1f %%\n",
                    t_mult * 1e3, 100.0 * activas / (lote * salidas));
        std::printf("  Benchmark de la capa (promedio de 5, sin calentamiento):\n");
        r.imprimir();
        MatrizUtils::imprimir(*y, 3, 5);
    }

    // ---------------------------------------------------------------- 3
    titulo("3. Método ingenuo (1 hilo, sin bloques) contra MatrizCPU (OpenMP + bloques)");
    std::printf("  Ingenuo: 1 corrida (3 si n <= 512). MatrizCPU: benchmark() = 1 calentamiento + 3 medidas.\n");
    std::printf("  %6s | %12s | %12s | %9s | %10s | %s\n", "n", "ingenuo [s]", "MatrizCPU [s]",
                "mejora", "GFLOPS", "¿coinciden?");
    double t_ingenuo_anterior = 0.0;
    int n_anterior = 0;
    for (int n : {256, 512, 1024, 2048}) {
        // El ingenuo crece como n³: se estima su tiempo a partir del tamaño anterior
        // y, si pasaría de ~30 s, se omite en vez de dejar la demo corriendo.
        if (n_anterior > 0) {
            const double factor = static_cast<double>(n) / n_anterior;
            const double estimado = t_ingenuo_anterior * factor * factor * factor;
            if (estimado > 30.0) {
                std::printf("  %6d | omitido: el ingenuo tardaría ~%.0f s (> 30 s, estimado como %.2f s x %.0f)\n",
                            n, estimado, t_ingenuo_anterior, factor * factor * factor);
                continue;
            }
        }
        auto a = MatrizFactory::crear(n, n);
        auto b = MatrizFactory::crear(n, n);
        MatrizUtils::inicializar_aleatorio(*a, 10);
        MatrizUtils::inicializar_aleatorio(*b, 20);

        const int repeticiones = n <= 512 ? 3 : 1;
        std::unique_ptr<Matriz> c_ingenuo;
        double t_ingenuo = 0.0;
        for (int r = 0; r < repeticiones; ++r) {
            const auto inicio = std::chrono::steady_clock::now();
            c_ingenuo = multiplicar_ingenuo(*a, *b);
            t_ingenuo += segundos_desde(inicio);
        }
        t_ingenuo /= repeticiones;

        const BenchmarkResult r = a->benchmark(*b, 3);
        const bool coinciden = MatrizUtils::validar_resultado(*c_ingenuo, *a->multiplicar(*b));
        std::printf("  %6d | %12.4f | %12.4f | %8.1fx | %10.2f | %s\n", n, t_ingenuo,
                    r.tiempo_ms / 1e3, t_ingenuo / (r.tiempo_ms / 1e3), r.gflops,
                    coinciden ? "sí" : "NO");
        t_ingenuo_anterior = t_ingenuo;
        n_anterior = n;
    }

    // ---------------------------------------------------------------- 4
    titulo("4. GPU SIMULADA (NVIDIA T4) contra CPU medida");
    std::printf("  Los tiempos de GPU son ESTIMADOS con un modelo (ver matriz_gpu.hpp), no medidos.\n");
    std::printf("  %6s | %13s | %13s | %13s | %13s | %s\n", "n", "CPU medida[ms]",
                "GPU total[ms]", "kernel [ms]", "PCIe [ms]", "CPU/GPU total");
    for (int n : {256, 1024}) {
        auto a_cpu = MatrizFactory::crear(n, n, ComputeTarget::CPU);
        auto b_cpu = MatrizFactory::crear(n, n, ComputeTarget::CPU);
        auto a_gpu = MatrizFactory::crear(n, n, ComputeTarget::GPU);
        MatrizUtils::inicializar_aleatorio(*a_cpu, 10);
        MatrizUtils::inicializar_aleatorio(*b_cpu, 20);
        MatrizUtils::inicializar_aleatorio(*a_gpu, 10);

        const BenchmarkResult cpu = a_cpu->benchmark(*b_cpu, 3);
        const BenchmarkResult gpu = a_gpu->benchmark(*b_cpu, 1);
        const bool coinciden = MatrizUtils::validar_resultado(*a_cpu->multiplicar(*b_cpu),
                                                              *a_gpu->multiplicar(*b_cpu));
        std::printf("  %6d | %13.3f | %13.3f | %13.3f | %13.3f | %.1fx %s\n", n, cpu.tiempo_ms,
                    gpu.tiempo_ms, gpu.kernel_ms, gpu.transferencia_ms, cpu.tiempo_ms / gpu.tiempo_ms,
                    coinciden ? "" : "(¡resultados distintos!)");
    }
    std::printf("  (El resultado numérico de la GPU simulada sí se calcula y se compara con la CPU.)\n");
    return 0;
}
