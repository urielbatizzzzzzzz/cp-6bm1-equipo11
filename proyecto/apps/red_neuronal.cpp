// red_neuronal.cpp — La multiplicación de matrices como núcleo del Deep Learning.
//
// Entrena de verdad una red neuronal densa (perceptrón multicapa)
//
//     entrada 784 -> 512 (ReLU) -> 256 (ReLU) -> 10 (softmax)
//
// para reconocer dígitos 0–9 de 28×28 píxeles, con descenso de gradiente por
// mini-lotes y usando SÓLO la librería (ver red_neuronal.hpp). Cronometra cuánto
// tiempo se va en las 8 multiplicaciones de cada paso y cuánto en todo lo demás,
// y compara contra el método ingenuo y contra la GPU T4 simulada.
#include <cstdio>
#include <memory>
#include <vector>

#include "red_neuronal.hpp"
// Triple ciclo de referencia (el mismo de las pruebas). Sólo se usa para comparar.
#include "../tests/referencia_ingenua.hpp"

using namespace red;

int main() {
    const std::vector<int> arquitectura = {kEntradas, 512, 256, kClases};
    const int lotes_entrenamiento = 40;  // 10 240 imágenes
    const int lotes_prueba = 8;          //  2 048 imágenes
    const int epocas = 10;
    const float tasa = 0.1f;
    const float ruido = 0.35f;

    auto optimizado = [](const Matriz& a, const Matriz& b) { return a * b; };
    RedNeuronal red(arquitectura, optimizado, 7);

    std::printf("La multiplicación de matrices como núcleo del Deep Learning — Equipo 11, ESCOM-IPN\n\n");
    std::printf("Red: 784 -> 512 (ReLU) -> 256 (ReLU) -> 10 (softmax) · %ld parámetros\n", red.parametros());
    std::printf("Datos: dígitos 0-9 sintéticos de 28x28 (7 segmentos + ruido): %d de entrenamiento, %d de prueba\n",
                lotes_entrenamiento * kLote, lotes_prueba * kLote);
    std::printf("Descenso de gradiente: lotes de %d, tasa %.2f, %d épocas · backend: %s\n\n", kLote, tasa, epocas,
                MatrizFactory::crear(1, 1)->nombre_backend().c_str());

    const auto entrenamiento = generar_digitos(lotes_entrenamiento, 1, ruido);
    const auto prueba = generar_digitos(lotes_prueba, 2, ruido);

    // -------------------------------------------------- 1. entrenamiento real
    std::printf("1. ENTRENAMIENTO con MatrizCPU (OpenMP + bloques)\n");
    std::printf("  época | pérdida | exactitud entren. | exactitud prueba | tiempo [s] | %% en multiplicar\n");
    std::printf("  %5s | %7s | %17s | %15.1f%% | %10s | %s\n", "0", "-", "-", evaluar(red, prueba), "-", "-");
    for (int epoca = 1; epoca <= epocas; ++epoca) {
        const double mult_antes = red.tiempo_multiplicando_s;
        int aciertos = 0;
        double perdida = 0.0;
        const auto inicio = Reloj::now();
        for (const Lote& lote : entrenamiento) perdida += paso(red, lote, tasa, aciertos);
        const double t_epoca = segundos_desde(inicio);
        const double t_mult = red.tiempo_multiplicando_s - mult_antes;
        std::printf("  %5d | %7.4f | %16.1f%% | %15.1f%% | %10.3f | %5.1f %%\n", epoca,
                    perdida / lotes_entrenamiento,
                    100.0 * aciertos / (static_cast<double>(lotes_entrenamiento) * kLote),
                    evaluar(red, prueba), t_epoca, 100.0 * t_mult / t_epoca);
    }

    // -------------------------------------------------- 2. desglose
    // Red nueva, un paso de calentamiento y una época sin evaluaciones intermedias.
    RedNeuronal red_tiempo(arquitectura, optimizado, 7);
    int ignorar = 0;
    paso(red_tiempo, entrenamiento[0], tasa, ignorar);
    red_tiempo.tiempo_multiplicando_s = 0.0;
    red_tiempo.multiplicaciones = 0;
    const auto inicio_epoca = Reloj::now();
    for (const Lote& lote : entrenamiento) paso(red_tiempo, lote, tasa, ignorar);
    const double t_epoca = segundos_desde(inicio_epoca);
    const double t_mult = red_tiempo.tiempo_multiplicando_s;
    const double fraccion = t_mult / t_epoca;
    const double flops_paso = red_tiempo.flops_multiplicacion_por_paso();
    const double flops_resto = red_tiempo.flops_resto_por_paso();

    std::printf("\n2. ¿DÓNDE SE VA EL TIEMPO? (una época de entrenamiento, sin evaluar)\n");
    std::printf("  Multiplicaciones por paso: %d (3 hacia adelante + 5 hacia atrás)\n",
                red_tiempo.multiplicaciones / lotes_entrenamiento);
    std::printf("  De las operaciones aritméticas de un paso, %.2f %% son de multiplicar matrices\n"
                "  (%.0f MFLOP contra ~%.1f MFLOP de todo lo demás).\n",
                100.0 * flops_paso / (flops_paso + flops_resto), flops_paso / 1e6, flops_resto / 1e6);
    std::printf("  Tiempo de la época:               %8.3f s\n", t_epoca);
    std::printf("  ... multiplicando matrices:       %8.3f s  (%.1f %%) a %.1f GFLOPS\n", t_mult,
                100.0 * fraccion, flops_paso * lotes_entrenamiento / t_mult / 1e9);
    std::printf("  ... todo lo demás:                %8.3f s  (%.1f %%) bias, ReLU, softmax, transpuestas, actualización\n",
                t_epoca - t_mult, 100.0 * (1.0 - fraccion));
    std::printf("  Ley de Amdahl: aunque multiplicar fuera infinitamente rápido, la época sólo\n"
                "  podría acelerarse %.1fx más; lo demás se vuelve el cuello de botella.\n",
                1.0 / (1.0 - fraccion));

    // -------------------------------------------------- 3. con el método ingenuo
    std::printf("\n3. EL MISMO ENTRENAMIENTO CON EL MÉTODO INGENUO (1 hilo, sin bloques)\n");
    RedNeuronal red_ingenua(arquitectura, multiplicar_ingenuo, 7);
    const int pasos_ingenuos = 2;
    const auto inicio_ingenuo = Reloj::now();
    for (int p = 0; p < pasos_ingenuos; ++p) paso(red_ingenua, entrenamiento[p], tasa, ignorar);
    const double t_paso_ingenuo = segundos_desde(inicio_ingenuo) / pasos_ingenuos;
    const double t_epoca_ingenua = t_paso_ingenuo * lotes_entrenamiento;
    std::printf("  Se midieron %d pasos: %.3f s por paso -> una época tardaría ~%.1f s (estimado)\n",
                pasos_ingenuos, t_paso_ingenuo, t_epoca_ingenua);
    std::printf("  Con MatrizCPU la época tarda %.3f s: %.0fx más rápido.\n", t_epoca, t_epoca_ingenua / t_epoca);
    std::printf("  Las %d épocas: ~%.0f s con el ingenuo contra %.1f s con MatrizCPU.\n", epocas,
                t_epoca_ingenua * epocas, t_epoca * epocas);

    // -------------------------------------------------- 4. GPU simulada
    std::printf("\n4. LAS MISMAS 8 MULTIPLICACIONES EN UNA GPU T4 SIMULADA (tiempos ESTIMADOS)\n");
    std::printf("  %-26s | %12s | %15s | %13s\n", "forma (m x k)·(k x n)", "CPU [ms]", "T4 kernel [ms]", "T4 + PCIe [ms]");
    double total_cpu = 0.0, total_kernel = 0.0, total_pcie = 0.0;
    for (const auto& f : red_tiempo.formas_de_un_paso()) {
        auto a_cpu = MatrizFactory::crear(f[0], f[1], ComputeTarget::CPU);
        auto a_gpu = MatrizFactory::crear(f[0], f[1], ComputeTarget::GPU);
        auto b = MatrizFactory::crear(f[1], f[2], ComputeTarget::CPU);
        MatrizUtils::inicializar_aleatorio(*a_cpu, 1);
        MatrizUtils::inicializar_aleatorio(*a_gpu, 1);
        MatrizUtils::inicializar_aleatorio(*b, 2);
        const BenchmarkResult cpu = a_cpu->benchmark(*b, 5);
        const BenchmarkResult gpu = a_gpu->benchmark(*b, 1);
        char forma[64];
        std::snprintf(forma, sizeof(forma), "(%d x %d)·(%d x %d)", f[0], f[1], f[1], f[2]);
        std::printf("  %-26s | %12.3f | %15.3f | %13.3f\n", forma, cpu.tiempo_ms, gpu.kernel_ms, gpu.tiempo_ms);
        total_cpu += cpu.tiempo_ms;
        total_kernel += gpu.kernel_ms;
        total_pcie += gpu.tiempo_ms;
    }
    std::printf("  %-26s | %12.3f | %15.3f | %13.3f\n", "TOTAL por paso", total_cpu, total_kernel, total_pcie);
    std::printf("  En entrenamiento real los pesos y activaciones VIVEN en la GPU: no se pagan las\n"
                "  copias PCIe en cada multiplicación, así que la columna relevante es 'kernel'.\n"
                "  Multiplicaciones de una época: CPU %.0f ms contra T4 ~%.0f ms (%.1fx, estimado).\n",
                total_cpu * lotes_entrenamiento, total_kernel * lotes_entrenamiento, total_cpu / total_kernel);
    return 0;
}
