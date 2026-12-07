// red_neuronal.hpp — Red neuronal densa construida SOBRE la librería (código cliente).
//
// La usan apps/red_neuronal.cpp (salida en terminal) y apps/visor.cpp (exporta
// datos para el visor web). Sólo usa MatrizFactory / Matriz / MatrizUtils.
//
// Cada paso de entrenamiento hace 8 multiplicaciones de matrices:
//   hacia adelante (3):  Z = X·W  en cada capa
//   hacia atrás    (5):  dW = Xᵀ·dZ en cada capa (3) y dX = dZ·Wᵀ en las capas 2 y 3 (2)
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <vector>

#include "matriz/matriz_factory.hpp"
#include "matriz/matriz_utils.hpp"

namespace red {

using Reloj = std::chrono::steady_clock;
using Multiplicador = std::function<std::unique_ptr<Matriz>(const Matriz&, const Matriz&)>;

inline double segundos_desde(Reloj::time_point inicio) {
    return std::chrono::duration<double>(Reloj::now() - inicio).count();
}

constexpr int kLado = 28;               // imágenes de 28×28 píxeles, como MNIST
constexpr int kEntradas = kLado * kLado;  // 784
constexpr int kClases = 10;
constexpr int kLote = 256;

// ===================================================================== datos

// Dígitos SINTÉTICOS: cada dígito se dibuja con los 7 segmentos de un display
// (como un reloj digital), con posición, tamaño y grosor al azar, y ruido
// gaussiano encima. Así la tarea se parece a leer dígitos escritos, se puede ver
// en el visor, y no hay que descargar nada.
//
//     aaaa        segmentos: a arriba, b arriba-derecha, c abajo-derecha,
//    f    b       d abajo, e abajo-izquierda, f arriba-izquierda, g en medio
//     gggg
//    e    c
//     dddd
inline void dibujar_digito(int digito, std::mt19937& gen, float ruido, float* pixeles) {
    // Segmentos encendidos por dígito, en orden a b c d e f g.
    static const char* const kSegmentos[kClases] = {
        "1111110", "0110000", "1101101", "1111001", "0110011",
        "1011011", "1011111", "1110000", "1111111", "1111011"};

    std::uniform_int_distribution<int> ancho_d(8, 12), alto_d(14, 20), grosor_d(2, 3), mover(-2, 2);
    const int ancho = ancho_d(gen), alto = alto_d(gen), grosor = grosor_d(gen);
    const int x0 = (kLado - ancho) / 2 + mover(gen), y0 = (kLado - alto) / 2 + mover(gen);
    const int medio = y0 + alto / 2;

    std::fill(pixeles, pixeles + kEntradas, 0.0f);
    auto rectangulo = [&](int x_ini, int y_ini, int x_fin, int y_fin) {
        for (int y = std::max(0, y_ini); y <= std::min(kLado - 1, y_fin); ++y)
            for (int x = std::max(0, x_ini); x <= std::min(kLado - 1, x_fin); ++x) pixeles[y * kLado + x] = 1.0f;
    };
    const char* s = kSegmentos[digito];
    const int g = grosor - 1;
    if (s[0] == '1') rectangulo(x0, y0, x0 + ancho, y0 + g);                          // a
    if (s[1] == '1') rectangulo(x0 + ancho - g, y0, x0 + ancho, medio);               // b
    if (s[2] == '1') rectangulo(x0 + ancho - g, medio, x0 + ancho, y0 + alto);        // c
    if (s[3] == '1') rectangulo(x0, y0 + alto - g, x0 + ancho, y0 + alto);            // d
    if (s[4] == '1') rectangulo(x0, medio, x0 + g, y0 + alto);                        // e
    if (s[5] == '1') rectangulo(x0, y0, x0 + g, medio);                               // f
    if (s[6] == '1') rectangulo(x0, medio - g / 2, x0 + ancho, medio - g / 2 + g);    // g

    std::normal_distribution<float> gauss(0.0f, ruido);
    for (int p = 0; p < kEntradas; ++p) pixeles[p] += gauss(gen);
}

struct Lote {
    std::unique_ptr<Matriz> x;   // kLote × kEntradas (una imagen por fila)
    std::vector<int> etiquetas;  // kLote
};

inline std::vector<Lote> generar_digitos(int num_lotes, std::uint32_t semilla, float ruido) {
    std::mt19937 gen(semilla);
    std::uniform_int_distribution<int> clase_al_azar(0, kClases - 1);
    std::vector<float> imagen(kEntradas);
    std::vector<Lote> lotes(num_lotes);
    for (Lote& lote : lotes) {
        lote.x = MatrizFactory::crear(kLote, kEntradas);
        lote.etiquetas.resize(kLote);
        for (int i = 0; i < kLote; ++i) {
            const int clase = clase_al_azar(gen);
            lote.etiquetas[i] = clase;
            dibujar_digito(clase, gen, ruido, imagen.data());
            for (int p = 0; p < kEntradas; ++p) lote.x->set(i, p, imagen[p]);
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

    // Propagación hacia adelante; devuelve los logits (lote × kClases).
    const Matriz& adelante(const Matriz& x) {
        entrada = &x;
        const Matriz* actual = &x;
        for (std::size_t l = 0; l < capas.size(); ++l) {
            activaciones[l] = multiplicar(*actual, *capas[l].pesos);           // Z = X·W  (el núcleo)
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

    // Operaciones aritméticas fuera de las multiplicaciones, por paso (conteo
    // aproximado): bias + ReLU hacia adelante, máscara de ReLU hacia atrás,
    // softmax (~5 por logit) y actualización de pesos y bias (2 por parámetro).
    double flops_resto_por_paso() const {
        double neuronas = 0.0, neuronas_ocultas = 0.0;
        for (const Capa& c : capas) {
            neuronas += c.pesos->get_columnas();
            if (c.relu) neuronas_ocultas += c.pesos->get_columnas();
        }
        return 2.0 * kLote * neuronas + kLote * neuronas_ocultas + 5.0 * kLote * kClases + 2.0 * parametros();
    }

    long parametros() const {
        long total = 0;
        for (const Capa& c : capas) total += static_cast<long>(c.pesos->get_filas()) * c.pesos->get_columnas() + c.bias->get_columnas();
        return total;
    }

    const Matriz& pesos(int capa) const { return *capas[capa].pesos; }
    const Matriz& bias(int capa) const { return *capas[capa].bias; }
    bool usa_relu(int capa) const { return capas[capa].relu; }
    int num_capas() const { return static_cast<int>(capas.size()); }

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

// Softmax de una fila de logits (estable: se resta el máximo).
inline std::array<double, kClases> softmax_fila(const Matriz& logits, int fila) {
    std::array<double, kClases> prob{};
    double maximo = logits.get(fila, 0);
    for (int j = 1; j < kClases; ++j) maximo = std::max(maximo, static_cast<double>(logits.get(fila, j)));
    double suma = 0.0;
    for (int j = 0; j < kClases; ++j) suma += prob[j] = std::exp(logits.get(fila, j) - maximo);
    for (double& p : prob) p /= suma;
    return prob;
}

// Softmax + entropía cruzada. Devuelve la pérdida promedio, cuenta aciertos y,
// si se pide, deja en `gradiente` dL/dlogits = (probabilidades − one_hot) / lote.
inline double softmax_entropia(const Matriz& logits, const std::vector<int>& etiquetas, int& aciertos,
                               std::unique_ptr<Matriz>* gradiente) {
    const int filas = logits.get_filas();
    if (gradiente) *gradiente = MatrizFactory::crear(filas, kClases);
    double perdida = 0.0;
    for (int i = 0; i < filas; ++i) {
        const auto prob = softmax_fila(logits, i);
        const int prediccion = static_cast<int>(std::max_element(prob.begin(), prob.end()) - prob.begin());
        aciertos += prediccion == etiquetas[i];
        perdida -= std::log(std::max(prob[etiquetas[i]], 1e-12));
        if (gradiente) {
            for (int j = 0; j < kClases; ++j) {
                (*gradiente)->set(i, j, static_cast<float>((prob[j] - (j == etiquetas[i])) / filas));
            }
        }
    }
    return perdida / filas;
}

// Exactitud (%) sobre un conjunto; si se da `confusion` (kClases×kClases),
// acumula confusion[real][predicho].
inline double evaluar(RedNeuronal& red, const std::vector<Lote>& lotes,
                      std::vector<std::vector<int>>* confusion = nullptr) {
    int aciertos = 0, total = 0;
    for (const Lote& lote : lotes) {
        const Matriz& logits = red.adelante(*lote.x);
        for (int i = 0; i < logits.get_filas(); ++i) {
            const auto prob = softmax_fila(logits, i);
            const int prediccion = static_cast<int>(std::max_element(prob.begin(), prob.end()) - prob.begin());
            aciertos += prediccion == lote.etiquetas[i];
            if (confusion) ++(*confusion)[lote.etiquetas[i]][prediccion];
            ++total;
        }
    }
    return 100.0 * aciertos / total;
}

// Un paso completo de entrenamiento (adelante + atrás + actualización).
inline double paso(RedNeuronal& red, const Lote& lote, float tasa, int& aciertos) {
    std::unique_ptr<Matriz> gradiente;
    const double perdida = softmax_entropia(red.adelante(*lote.x), lote.etiquetas, aciertos, &gradiente);
    red.atras(std::move(gradiente), tasa);
    return perdida;
}

}  // namespace red
