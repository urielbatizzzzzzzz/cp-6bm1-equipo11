// benchmark.cpp — Barrido de tamaños de matriz × número de hilos.
//
// Genera (en la carpeta donde se ejecuta, o en la que se pase como argumento):
//   resultados.csv               tamano,hilos,tiempo_ms,gflops,speedup_vs_1_hilo
//   resultados_gpu_simulada.csv  CPU medida (todos los hilos) contra la T4 simulada
//
// Uso: ./benchmark [carpeta_salida] [repeticiones]
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include <omp.h>

#include "matriz/matriz_factory.hpp"
#include "matriz/matriz_utils.hpp"

int main(int argc, char** argv) {
    const std::string carpeta = argc > 1 ? std::string(argv[1]) + "/" : "";
    const int repeticiones = argc > 2 ? std::atoi(argv[2]) : 5;
    if (repeticiones < 1) {
        std::fprintf(stderr, "repeticiones debe ser >= 1\n");
        return 1;
    }

    // Hilos: 1, potencias de 2 y el máximo detectado (aunque no sea potencia de 2).
    // Se leen ANTES de cambiar nada: omp_get_max_threads() refleja la máquina
    // (o OMP_NUM_THREADS si el usuario lo fijó).
    const int max_hilos = omp_get_max_threads();
    std::vector<int> hilos;
    for (int h = 1; h < max_hilos; h *= 2) hilos.push_back(h);
    hilos.push_back(max_hilos);

    const std::vector<int> tamanos = {256, 512, 1024, 2048};

    std::printf("Barrido: tamaños {256, 512, 1024, 2048} x hilos {");
    for (std::size_t i = 0; i < hilos.size(); ++i) std::printf("%s%d", i ? ", " : "", hilos[i]);
    std::printf("} · %d repeticiones + 1 calentamiento por combinación\n\n", repeticiones);

    const std::string ruta_csv = carpeta + "resultados.csv";
    FILE* csv = std::fopen(ruta_csv.c_str(), "w");
    if (!csv) {
        std::fprintf(stderr, "No se pudo escribir %s\n", ruta_csv.c_str());
        return 1;
    }
    std::fprintf(csv, "tamano,hilos,tiempo_ms,gflops,speedup_vs_1_hilo\n");

    std::printf("%6s | %5s | %12s | %9s | %8s | %10s\n", "n", "hilos", "tiempo [ms]", "GFLOPS",
                "speedup", "eficiencia");
    for (int n : tamanos) {
        auto a = MatrizFactory::crear(n, n, ComputeTarget::CPU);
        auto b = MatrizFactory::crear(n, n, ComputeTarget::CPU);
        MatrizUtils::inicializar_aleatorio(*a, 1);
        MatrizUtils::inicializar_aleatorio(*b, 2);

        double t_un_hilo = 0.0;
        for (int h : hilos) {
            // Se cambia el número de hilos dentro del mismo proceso.
            omp_set_num_threads(h);
            const BenchmarkResult r = a->benchmark(*b, repeticiones);
            if (h == 1) t_un_hilo = r.tiempo_ms;
            // speedup = T(1 hilo) / T(h hilos), mismo tamaño.
            // eficiencia = speedup / h (1.0 = escalamiento perfecto); sólo en pantalla.
            const double speedup = t_un_hilo / r.tiempo_ms;
            std::fprintf(csv, "%d,%d,%.4f,%.4f,%.4f\n", n, h, r.tiempo_ms, r.gflops, speedup);
            std::printf("%6d | %5d | %12.3f | %9.2f | %7.2fx | %9.1f%%\n", n, h, r.tiempo_ms,
                        r.gflops, speedup, 100.0 * speedup / h);
            std::fflush(stdout);
        }
    }
    std::fclose(csv);
    omp_set_num_threads(max_hilos);
    std::printf("\n-> %s\n", ruta_csv.c_str());

    // ---- CPU medida contra GPU simulada (T4) ----
    const std::string ruta_gpu = carpeta + "resultados_gpu_simulada.csv";
    FILE* csv_gpu = std::fopen(ruta_gpu.c_str(), "w");
    if (!csv_gpu) {
        std::fprintf(stderr, "No se pudo escribir %s\n", ruta_gpu.c_str());
        return 1;
    }
    std::fprintf(csv_gpu,
                 "tamano,hilos_cpu,cpu_ms,gpu_sim_total_ms,gpu_sim_kernel_ms,gpu_sim_pcie_ms,"
                 "cpu_sobre_gpu_total,cpu_sobre_gpu_kernel\n");
    std::printf("\nGPU SIMULADA (NVIDIA T4, tiempos ESTIMADOS) contra CPU medida con %d hilos\n", max_hilos);
    std::printf("%6s | %10s | %14s | %12s | %10s | %s\n", "n", "CPU [ms]", "GPU total [ms]",
                "kernel [ms]", "PCIe [ms]", "CPU/GPU (total, kernel)");
    for (int n : {256, 1024, 2048, 4096}) {
        auto a_cpu = MatrizFactory::crear(n, n, ComputeTarget::CPU);
        auto b = MatrizFactory::crear(n, n, ComputeTarget::CPU);
        auto a_gpu = MatrizFactory::crear(n, n, ComputeTarget::GPU);
        MatrizUtils::inicializar_aleatorio(*a_cpu, 1);
        MatrizUtils::inicializar_aleatorio(*a_gpu, 1);
        MatrizUtils::inicializar_aleatorio(*b, 2);

        const BenchmarkResult cpu = a_cpu->benchmark(*b, n >= 4096 ? 3 : repeticiones);
        const BenchmarkResult gpu = a_gpu->benchmark(*b, 1);
        std::fprintf(csv_gpu, "%d,%d,%.4f,%.4f,%.4f,%.4f,%.3f,%.3f\n", n, max_hilos, cpu.tiempo_ms,
                     gpu.tiempo_ms, gpu.kernel_ms, gpu.transferencia_ms,
                     cpu.tiempo_ms / gpu.tiempo_ms, cpu.tiempo_ms / gpu.kernel_ms);
        std::printf("%6d | %10.3f | %14.3f | %12.3f | %10.3f | %6.1fx, %6.1fx\n", n, cpu.tiempo_ms,
                    gpu.tiempo_ms, gpu.kernel_ms, gpu.transferencia_ms, cpu.tiempo_ms / gpu.tiempo_ms,
                    cpu.tiempo_ms / gpu.kernel_ms);
        std::fflush(stdout);
    }
    std::fclose(csv_gpu);
    std::printf("\n-> %s\n", ruta_gpu.c_str());
    return 0;
}
