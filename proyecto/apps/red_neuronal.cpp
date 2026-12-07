// red_neuronal.cpp — La multiplicación de matrices como núcleo del Deep Learning.
//
// Entrena de verdad una red neuronal densa (perceptrón multicapa)
//
//     entrada 784 -> 512 (ReLU) -> 256 (ReLU) -> 10 (softmax)
//
// con descenso de gradiente por mini-lotes, usando SÓLO la librería
// (MatrizFactory / Matriz / MatrizUtils). Cada paso de entrenamiento hace
// 8 multiplicaciones de matrices:
//
//   hacia adelante (3):  Z = X·W  en cada capa
//   hacia atrás    (5):  dW = Xᵀ·dZ en cada capa (3) y dX = dZ·Wᵀ en las capas 2 y 3 (2)
//
// El programa cronometra cuánto tiempo se va en esas multiplicaciones y
// cuánto en todo lo demás (bias, ReLU, softmax, transpuestas, actualización),
// y compara el entrenamiento con MatrizCPU contra el método ingenuo y contra la
// GPU T4 simulada.
//
// Datos: SINTÉTICOS con la forma de MNIST (imágenes de 28×28 = 784 valores,
// 10 clases). Cada clase tiene un "prototipo" aleatorio y cada ejemplo es su
// prototipo más ruido gaussiano. No se descarga nada: todo es reproducible.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "matriz/matriz_factory.hpp"
#include "matriz/matriz_utils.hpp"
// Triple ciclo de referencia (el mismo de las pruebas). Sólo se usa para comparar.
#include "../tests/referencia_ingenua.hpp"

using Reloj = std::chrono::steady_clock;
using Multiplicador = std::function<std::unique_ptr<Matriz>(const Matriz&, const Matriz&)>;

static double segundos_desde(Reloj::time_point inicio) {
    return std::chrono::duration<double>(Reloj::now() - inicio).count();
}

// ===================================================================== datos

constexpr int kEntradas = 784;  // 28 × 28
constexpr int kClases = 10;
constexpr int kLote = 256;

struct Lote {
    std::unique_ptr<Matriz> x;   // kLote × kEntradas
    std::vector<int> etiquetas;  // kLote
};

// Genera `num_lotes` lotes. Todos los conjuntos comparten los prototipos
// (semilla_prototipos) pero usan ruido distinto (semilla_ruido).
static std::vector<Lote> generar_datos(int num_lotes, std::uint32_t semilla_prototipos,
                                       std::uint32_t semilla_ruido, float ruido) {
    auto prototipos = MatrizFactory::crear(kClases, kEntradas);
    MatrizUtils::inicializar_aleatorio(*prototipos, semilla_prototipos);

    std::mt19937 generador(semilla_ruido);
    std::normal_distribution<float> gauss(0.0f, ruido);
    std::uniform_int_distribution<int> clase_al_azar(0, kClases - 1);

    std::vector<Lote> lotes(num_lotes);
    for (Lote& lote : lotes) {
        lote.x = MatrizFactory::crear(kLote, kEntradas);
        lote.etiquetas.resize(kLote);
        for (int i = 0; i < kLote; ++i) {
            const int clase = clase_al_azar(generador);
            lote.etiquetas[i] = clase;
            for (int j = 0; j < kEntradas; ++j) {
                lote.x->set(i, j, prototipos->get(clase, j) + gauss(generador));
            }
        }
    }
    return lotes;
}

// ===================================================================== red

struct Capa {
    std::unique_ptr<Matriz> pesos;  // entradas × salidas
    std::unique_ptr<Matriz> bias;   // 1 × salidas
    bool relu;
};

class RedNeuronal {
public:
    RedNeuronal(const std::vector<int>& tamanos, Multiplicador multiplicador, std::uint32_t semilla)
        : multiplicador(std::move(multiplicador)) {
        for (std::size_t l = 0; l + 1 < tamanos.size(); ++l) {
            Capa capa;
            capa.pesos = MatrizFactory::crear(tamanos[l], tamanos[l + 1]);
            capa.bias = MatrizFactory::crear(1, tamanos[l + 1]);  // bias en 0
            // Inicialización de He: uniforme en ±sqrt(6 / entradas). Mantiene la
            // escala de las activaciones estable a través de capas con ReLU.
            MatrizUtils::inicializar_aleatorio(*capa.pesos, semilla + static_cast<std::uint32_t>(l));
            const float escala = std::sqrt(6.0f / tamanos[l]);
            MatrizUtils::aplicar(*capa.pesos, [escala](float v) { return v * escala; });
            capa.relu = l + 2 < tamanos.size();  // la última capa no lleva ReLU
            capas.push_back(std::move(capa));
        }
        activaciones.resize(capas.size());
    }

    // Propagación hacia adelante; devuelve los logits (kLote × kClases).
    const Matriz& adelante(const Matriz& x) {
        entrada = &x;
        const Matriz* actual = &x;
        for (std::size_t l = 0; l < capas.size(); ++l) {
            activaciones[l] = multiplicar(*actual, *capas[l].pesos);   // Z = X·W  (el núcleo)
            MatrizUtils::sumar_vector_fila(*activaciones[l], *capas[l].bias);  // + b
            if (capas[l].relu) {
                MatrizUtils::aplicar(*activaciones[l], [](float v) { return v > 0.0f ? v : 0.0f; });
            }
            actual = activaciones[l].get();
        }
        return *activaciones.back();
    }

    // Retropropagación a partir de dL/dlogits y paso de descenso de gradiente.
    void atras(std::unique_ptr<Matriz> gradiente, float tasa) {
        for (int l = static_cast<int>(capas.size()) - 1; l >= 0; --l) {
            Capa& capa = capas[l];
            // Derivada de ReLU: el gradiente sólo pasa donde la neurona estaba activa.
            if (capa.relu) {
                MatrizUtils::combinar(*gradiente, *activaciones[l],
                                      [](float g, float a) { return a > 0.0f ? g : 0.0f; });
            }
            const Matriz& entrada_capa = l == 0 ? *entrada : *activaciones[l - 1];

            // dW = entradaᵀ · dZ      (núcleo)
            auto entrada_t = MatrizFactory::crear(entrada_capa.get_columnas(), entrada_capa.get_filas());
            MatrizUtils::transponer(entrada_capa, *entrada_t);
            auto grad_pesos = multiplicar(*entrada_t, *gradiente);

            // db = suma por columnas de dZ
            auto grad_bias = MatrizFactory::crear(1, capa.bias->get_columnas());
            MatrizUtils::sumar_columnas(*gradiente, *grad_bias);

            // dX = dZ · Wᵀ (con los pesos ANTES de actualizarlos)   (núcleo)
            std::unique_ptr<Matriz> grad_entrada;
            if (l > 0) {
                auto pesos_t = MatrizFactory::crear(capa.pesos->get_columnas(), capa.pesos->get_filas());
                MatrizUtils::transponer(*capa.pesos, *pesos_t);
                grad_entrada = multiplicar(*gradiente, *pesos_t);
            }

            // Descenso de gradiente: W -= tasa·dW,  b -= tasa·db
            MatrizUtils::escalar_y_sumar(*capa.pesos, -tasa, *grad_pesos);
            MatrizUtils::escalar_y_sumar(*capa.bias, -tasa, *grad_bias);
            gradiente = std::move(grad_entrada);
        }
    }

    // Formas (m, k, n) de las 8 multiplicaciones de un paso, en orden.
    std::vector<std::array<int, 3>> formas_de_un_paso() const {
        std::vector<std::array<int, 3>> formas;
        for (const Capa& c : capas) formas.push_back({kLote, c.pesos->get_filas(), c.pesos->get_columnas()});
        for (int l = static_cast<int>(capas.size()) - 1; l >= 0; --l) {
            formas.push_back({capas[l].pesos->get_filas(), kLote, capas[l].pesos->get_columnas()});
            if (l > 0) formas.push_back({kLote, capas[l].pesos->get_columnas(), capas[l].pesos->get_filas()});
        }
        return formas;
    }

    double flops_multiplicacion_por_paso() const {
        double total = 0.0;
        for (const auto& f : formas_de_un_paso()) total += flops_multiplicacion(f[0], f[1], f[2]);
        return total;
    }

    double tiempo_multiplicando_s = 0.0;
    int multiplicaciones = 0;

private:
    std::unique_ptr<Matriz> multiplicar(const Matriz& a, const Matriz& b) {
        const auto inicio = Reloj::now();
        auto c = multiplicador(a, b);
        tiempo_multiplicando_s += segundos_desde(inicio);
        ++multiplicaciones;
        return c;
    }

    Multiplicador multiplicador;
    std::vector<Capa> capas;
    std::vector<std::unique_ptr<Matriz>> activaciones;  // salida de cada capa (para retropropagar)
    const Matriz* entrada = nullptr;
};

// Softmax + entropía cruzada. Devuelve la pérdida promedio, cuenta aciertos y,
// si se pide, deja en `gradiente` dL/dlogits = (probabilidades − one_hot) / lote.
static double softmax_entropia(const Matriz& logits, const std::vector<int>& etiquetas, int& aciertos,
                               std::unique_ptr<Matriz>* gradiente) {
    const int filas = logits.get_filas(), clases = logits.get_columnas();
    if (gradiente) *gradiente = MatrizFactory::crear(filas, clases);
    double perdida = 0.0;
    std::vector<double> prob(clases);
    for (int i = 0; i < filas; ++i) {
        double maximo = logits.get(i, 0);
        int mejor = 0;
        for (int j = 1; j < clases; ++j) {
            if (logits.get(i, j) > maximo) { maximo = logits.get(i, j); mejor = j; }
        }
        aciertos += mejor == etiquetas[i];
        double suma = 0.0;
        for (int j = 0; j < clases; ++j) suma += prob[j] = std::exp(logits.get(i, j) - maximo);  // estable
        for (int j = 0; j < clases; ++j) prob[j] /= suma;
        perdida -= std::log(std::max(prob[etiquetas[i]], 1e-12));
        if (gradiente) {
            for (int j = 0; j < clases; ++j) {
                (*gradiente)->set(i, j, static_cast<float>((prob[j] - (j == etiquetas[i])) / filas));
            }
        }
    }
    return perdida / filas;
}

static double evaluar(RedNeuronal& red, const std::vector<Lote>& lotes) {
    int aciertos = 0;
    for (const Lote& lote : lotes) softmax_entropia(red.adelante(*lote.x), lote.etiquetas, aciertos, nullptr);
    return 100.0 * aciertos / (static_cast<double>(lotes.size()) * kLote);
}

// Un paso completo de entrenamiento (adelante + atrás + actualización).
static double paso(RedNeuronal& red, const Lote& lote, float tasa, int& aciertos) {
    std::unique_ptr<Matriz> gradiente;
    const double perdida = softmax_entropia(red.adelante(*lote.x), lote.etiquetas, aciertos, &gradiente);
    red.atras(std::move(gradiente), tasa);
    return perdida;
}

// ===================================================================== main

int main() {
    const std::vector<int> arquitectura = {kEntradas, 512, 256, kClases};
    const int lotes_entrenamiento = 40;  // 10 240 ejemplos
    const int lotes_prueba = 8;          //  2 048 ejemplos
    const int epocas = 8;
    const float tasa = 0.05f;
    const float ruido = 4.0f;

    std::printf("La multiplicación de matrices como núcleo del Deep Learning — Equipo 11, ESCOM-IPN\n\n");
    std::printf("Red: 784 -> 512 (ReLU) -> 256 (ReLU) -> 10 (softmax) · %d parámetros\n",
                784 * 512 + 512 + 512 * 256 + 256 + 256 * 10 + 10);
    std::printf("Datos sintéticos tipo MNIST: %d de entrenamiento, %d de prueba, lotes de %d\n",
                lotes_entrenamiento * kLote, lotes_prueba * kLote, kLote);
    std::printf("Descenso de gradiente: tasa %.2f, %d épocas · backend: %s\n\n", tasa, epocas,
                MatrizFactory::crear(1, 1)->nombre_backend().c_str());

    const auto entrenamiento = generar_datos(lotes_entrenamiento, 2026, 1, ruido);
    const auto prueba = generar_datos(lotes_prueba, 2026, 2, ruido);

    // -------------------------------------------------- 1. entrenamiento real
    RedNeuronal red(arquitectura, [](const Matriz& a, const Matriz& b) { return a * b; }, 7);
    std::printf("1. ENTRENAMIENTO con MatrizCPU (OpenMP + bloques)\n");
    std::printf("  época | pérdida | exactitud entren. | exactitud prueba | tiempo [s] | %% en multiplicar\n");
    std::printf("  %5s | %7s | %17s | %15.1f%% | %10s | %s\n", "0", "-", "-", evaluar(red, prueba), "-", "-");

    double tiempo_total = 0.0;
    red.tiempo_multiplicando_s = 0.0;
    red.multiplicaciones = 0;
    for (int epoca = 1; epoca <= epocas; ++epoca) {
        const double mult_antes = red.tiempo_multiplicando_s;
        int aciertos = 0;
        double perdida = 0.0;
        const auto inicio = Reloj::now();
        for (const Lote& lote : entrenamiento) perdida += paso(red, lote, tasa, aciertos);
        const double t_epoca = segundos_desde(inicio);
        tiempo_total += t_epoca;
        const double t_mult = red.tiempo_multiplicando_s - mult_antes;
        std::printf("  %5d | %7.4f | %16.1f%% | %15.1f%% | %10.3f | %5.1f %%\n", epoca,
                    perdida / lotes_entrenamiento,
                    100.0 * aciertos / (static_cast<double>(lotes_entrenamiento) * kLote),
                    evaluar(red, prueba), t_epoca, 100.0 * t_mult / t_epoca);
    }
    const int pasos = epocas * lotes_entrenamiento;
    const double flops_paso = red.flops_multiplicacion_por_paso();

    // Desglose limpio: una red nueva, un paso de calentamiento y una época
    // completa sin evaluaciones intermedias.
    RedNeuronal red_tiempo(arquitectura, [](const Matriz& a, const Matriz& b) { return a * b; }, 7);
    int ignorar = 0;
    paso(red_tiempo, entrenamiento[0], tasa, ignorar);  // calentamiento
    red_tiempo.tiempo_multiplicando_s = 0.0;
    red_tiempo.multiplicaciones = 0;
    const auto inicio_epoca = Reloj::now();
    for (const Lote& lote : entrenamiento) paso(red_tiempo, lote, tasa, ignorar);
    const double t_epoca = segundos_desde(inicio_epoca);
    const double t_mult = red_tiempo.tiempo_multiplicando_s;
    const double fraccion = t_mult / t_epoca;

    std::printf("\n2. ¿DÓNDE SE VA EL TIEMPO? (una época de entrenamiento, sin evaluar)\n");
    std::printf("  Multiplicaciones por paso: %d (3 hacia adelante + 5 hacia atrás) · %.0f MFLOP por paso\n",
                red_tiempo.multiplicaciones / lotes_entrenamiento, flops_paso / 1e6);
    // Operaciones aritméticas fuera de las multiplicaciones, por paso (conteo aproximado):
    // bias + ReLU hacia adelante, máscara de ReLU, softmax (~5 por logit) y la
    // actualización de pesos y bias (2 por parámetro).
    const double neuronas = 512 + 256 + kClases;
    const double parametros = 784.0 * 512 + 512 + 512.0 * 256 + 256 + 256.0 * kClases + kClases;
    const double flops_resto = 2.0 * kLote * neuronas + kLote * (512 + 256) + 5.0 * kLote * kClases + 2.0 * parametros;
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
    std::printf("  (Entrenamiento de la sección 1: %d pasos, %.2f s en total con evaluación.)\n", pasos, tiempo_total);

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
