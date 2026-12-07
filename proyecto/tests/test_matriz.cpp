// test_matriz.cpp — Pruebas de corrección (sin dependencias externas).
// Cada CHECK falla en voz alta y el programa termina con código != 0 si algo
// falló, así ctest lo marca como error.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "matriz/matriz_factory.hpp"
#include "matriz/matriz_utils.hpp"
#include "referencia_ingenua.hpp"

static int fallas = 0;
static int verificaciones = 0;

#define CHECK(condicion)                                                          \
    do {                                                                          \
        ++verificaciones;                                                         \
        if (!(condicion)) {                                                       \
            ++fallas;                                                             \
            std::printf("    FALLA %s:%d: %s\n", __FILE__, __LINE__, #condicion); \
        }                                                                         \
    } while (0)

// Verifica que `accion` lance exactamente una excepción del tipo E.
template <typename E>
static bool lanza(const std::function<void()>& accion) {
    try {
        accion();
    } catch (const E&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

static void prueba(const char* nombre, const std::function<void()>& cuerpo) {
    const int fallas_antes = fallas;
    try {
        cuerpo();
    } catch (const std::exception& ex) {
        ++fallas;
        std::printf("    EXCEPCIÓN inesperada: %s\n", ex.what());
    }
    std::printf("[%s] %s\n", fallas == fallas_antes ? " OK  " : "FALLA", nombre);
}

static const ComputeTarget kBackends[] = {ComputeTarget::CPU, ComputeTarget::GPU};
static const char* nombre(ComputeTarget t) { return t == ComputeTarget::CPU ? "CPU" : "GPU simulada"; }

// Compara el backend contra el triple ciclo para A(m×k)·B(k×n) aleatorias con semilla fija.
static void comparar_con_referencia(ComputeTarget target, int m, int k, int n) {
    auto a = MatrizFactory::crear(m, k, target);
    auto b = MatrizFactory::crear(k, n, target);
    MatrizUtils::inicializar_aleatorio(*a, 7);
    MatrizUtils::inicializar_aleatorio(*b, 11);
    auto esperado = multiplicar_ingenuo(*a, *b);
    auto obtenido = a->multiplicar(*b);
    const bool coincide = MatrizUtils::validar_resultado(*esperado, *obtenido, 1e-4f);
    if (!coincide) std::printf("    %s %dx%d * %dx%d no coincide\n", nombre(target), m, k, k, n);
    CHECK(coincide);
}

int main() {
    prueba("identidad x B = B (con tolerancia, nunca ==)", [] {
        for (ComputeTarget t : kBackends) {
            for (int n : {3, 64, 150}) {
                auto identidad = MatrizFactory::crear(n, n, t);
                auto b = MatrizFactory::crear(n, n, t);
                MatrizUtils::inicializar_identidad(*identidad);
                MatrizUtils::inicializar_aleatorio(*b);
                auto c = identidad->multiplicar(*b);
                CHECK(MatrizUtils::validar_resultado(*b, *c));
            }
        }
    });

    prueba("coincide con el triple ciclo en tamaños NO múltiplos de BLOCK_SIZE", [] {
        for (ComputeTarget t : kBackends) {
            comparar_con_referencia(t, 1, 1, 1);
            comparar_con_referencia(t, 3, 3, 3);
            comparar_con_referencia(t, 7, 7, 7);
            comparar_con_referencia(t, 65, 65, 65);       // un elemento más que un bloque
            comparar_con_referencia(t, 100, 130, 90);     // rectangulares
            comparar_con_referencia(t, 129, 17, 200);
            comparar_con_referencia(t, 64, 64, 64);       // múltiplo exacto
            comparar_con_referencia(t, 257, 300, 211);    // varios bloques + bordes
        }
    });

    prueba("coincide con valores secuenciales (1, 2, 3...) 7x7", [] {
        for (ComputeTarget t : kBackends) {
            auto a = MatrizFactory::crear(7, 7, t);
            auto b = MatrizFactory::crear(7, 7, t);
            MatrizUtils::inicializar_secuencial(*a);
            MatrizUtils::inicializar_secuencial(*b);
            CHECK(MatrizUtils::validar_resultado(*multiplicar_ingenuo(*a, *b), *a->multiplicar(*b)));
            // Comprobación a mano: fila 0 de A = 1..7, columna 0 de B = 1, 8, ..., 43.
            // Suma de (j+1)(7j+1) para j = 0..6 = 7·91 + 8·21 + 7 = 812.
            auto c = *a * *b;
            CHECK(c->get(0, 0) > 811.999f && c->get(0, 0) < 812.001f);
        }
    });

    prueba("sin condición de carrera: 5 corridas dan resultados idénticos bit a bit", [] {
        for (ComputeTarget t : kBackends) {
            auto a = MatrizFactory::crear(300, 257, t);
            auto b = MatrizFactory::crear(257, 310, t);
            MatrizUtils::inicializar_aleatorio(*a, 1);
            MatrizUtils::inicializar_aleatorio(*b, 2);
            const std::vector<float> primera = a->multiplicar(*b)->get_datos();
            for (int r = 0; r < 5; ++r) CHECK(a->multiplicar(*b)->get_datos() == primera);
        }
    });

    prueba("inicializar_aleatorio es reproducible con la misma semilla", [] {
        auto x = MatrizFactory::crear(200, 33);
        auto y = MatrizFactory::crear(200, 33);
        auto z = MatrizFactory::crear(200, 33);
        MatrizUtils::inicializar_aleatorio(*x, 5);
        MatrizUtils::inicializar_aleatorio(*y, 5);
        MatrizUtils::inicializar_aleatorio(*z, 6);
        CHECK(x->get_datos() == y->get_datos());
        CHECK(x->get_datos() != z->get_datos());
        bool en_rango = true;
        for (float v : x->get_datos()) en_rango = en_rango && v >= -1.0f && v < 1.0f;
        CHECK(en_rango);
    });

    prueba("dimensiones incompatibles lanzan std::invalid_argument", [] {
        for (ComputeTarget t : kBackends) {
            auto a = MatrizFactory::crear(3, 4, t);
            auto b = MatrizFactory::crear(5, 2, t);
            CHECK(lanza<std::invalid_argument>([&] { a->multiplicar(*b); }));
            CHECK(lanza<std::invalid_argument>([&] { a->benchmark(*b, 1); }));
        }
        CHECK(lanza<std::invalid_argument>([] { MatrizFactory::crear(0, 3); }));
        CHECK(lanza<std::invalid_argument>([] { MatrizFactory::crear(3, -1); }));
    });

    prueba("benchmark con 0 o negativas iteraciones lanza std::invalid_argument", [] {
        for (ComputeTarget t : kBackends) {
            auto a = MatrizFactory::crear(8, 8, t);
            auto b = MatrizFactory::crear(8, 8, t);
            CHECK(lanza<std::invalid_argument>([&] { a->benchmark(*b, 0); }));
            CHECK(lanza<std::invalid_argument>([&] { a->benchmark(*b, -3); }));
        }
    });

    prueba("MatrizFactory: CPU/AUTO dan la CPU y GPU da la GPU simulada", [] {
        auto cpu = MatrizFactory::crear(4, 4, ComputeTarget::CPU);
        auto automatico = MatrizFactory::crear(4, 4);
        auto gpu = MatrizFactory::crear(4, 4, ComputeTarget::GPU);
        CHECK(cpu->nombre_backend() == automatico->nombre_backend());
        CHECK(gpu->nombre_backend() != cpu->nombre_backend());
        auto b = MatrizFactory::crear(4, 4);
        CHECK(!cpu->benchmark(*b, 1).simulado);
        CHECK(gpu->benchmark(*b, 1).simulado);  // la GPU nunca presume de tiempo medido
    });

    prueba("modelo de GPU: tiempos positivos y crecen con n", [] {
        double anterior = 0.0;
        for (int n : {64, 256, 1024}) {
            auto a = MatrizFactory::crear(n, n, ComputeTarget::GPU);
            auto b = MatrizFactory::crear(n, n, ComputeTarget::GPU);
            const BenchmarkResult r = a->benchmark(*b, 1);
            CHECK(r.tiempo_ms > anterior);
            CHECK(r.tiempo_ms > r.kernel_ms && r.kernel_ms > 0.0 && r.transferencia_ms > 0.0);
            anterior = r.tiempo_ms;
        }
    });

    prueba("get/set validan el rango (std::out_of_range)", [] {
        auto a = MatrizFactory::crear(2, 3);
        a->set(1, 2, 4.5f);
        CHECK((*a)(1, 2) == 4.5f);  // valor asignado tal cual: aquí == es exacto
        CHECK(lanza<std::out_of_range>([&] { a->get(2, 0); }));
        CHECK(lanza<std::out_of_range>([&] { a->get(0, 3); }));
        CHECK(lanza<std::out_of_range>([&] { a->set(-1, 0, 1.0f); }));
    });

    prueba("sumar_elementos y norma_frobenius", [] {
        auto a = MatrizFactory::crear(2, 2);
        MatrizUtils::inicializar_secuencial(*a);  // 1 2 / 3 4
        CHECK(a->sumar_elementos() == 10.0);
        CHECK(a->norma_frobenius() > 5.4772 && a->norma_frobenius() < 5.4773);  // sqrt(30)
    });

    prueba("utilidades de red neuronal: transponer, bias, sumar columnas, actualizar", [] {
        auto a = MatrizFactory::crear(2, 3);
        MatrizUtils::inicializar_secuencial(*a);  // 1 2 3 / 4 5 6
        auto t = MatrizFactory::crear(3, 2);
        MatrizUtils::transponer(*a, *t);
        CHECK(t->get(0, 1) == 4.0f && t->get(2, 0) == 3.0f && t->get(2, 1) == 6.0f);
        auto mal = MatrizFactory::crear(2, 3);
        CHECK(lanza<std::invalid_argument>([&] { MatrizUtils::transponer(*a, *mal); }));

        auto bias = MatrizFactory::crear(1, 3);
        MatrizUtils::inicializar_secuencial(*bias);  // 1 2 3
        MatrizUtils::sumar_vector_fila(*a, *bias);   // 2 4 6 / 5 7 9
        CHECK(a->get(0, 0) == 2.0f && a->get(1, 2) == 9.0f);

        auto columnas = MatrizFactory::crear(1, 3);
        MatrizUtils::sumar_columnas(*a, *columnas);  // 7 11 15
        CHECK(columnas->get(0, 0) == 7.0f && columnas->get(0, 2) == 15.0f);

        MatrizUtils::escalar_y_sumar(*a, -0.5f, *a);  // a·0.5
        CHECK(a->get(1, 2) == 4.5f);
        MatrizUtils::aplicar(*a, [](float v) { return v > 2.0f ? v : 0.0f; });  // ReLU desplazada
        CHECK(a->get(0, 0) == 0.0f && a->get(0, 2) == 3.0f);
        MatrizUtils::combinar(*a, *a, [](float x, float y) { return x + y; });
        CHECK(a->get(0, 2) == 6.0f);
    });

    prueba("gradiente de una capa densa = diferencias finitas (la retropropagación es multiplicar)", [] {
        // L = suma((X·W)²)/2  ->  dL/dW = Xᵀ·(X·W). Se compara contra diferencias finitas.
        auto x = MatrizFactory::crear(5, 4);
        auto w = MatrizFactory::crear(4, 3);
        MatrizUtils::inicializar_aleatorio(*x, 3);
        MatrizUtils::inicializar_aleatorio(*w, 4);
        auto perdida = [&](const Matriz& pesos) {
            auto z = *x * pesos;
            double suma = 0.0;
            for (float v : z->get_datos()) suma += 0.5 * v * v;
            return suma;
        };
        auto xt = MatrizFactory::crear(4, 5);
        MatrizUtils::transponer(*x, *xt);
        auto gradiente = *xt * *(*x * *w);
        const float h = 1e-2f;
        bool coincide = true;
        for (int i = 0; i < 4; ++i) {
            for (int j = 0; j < 3; ++j) {
                const float original = w->get(i, j);
                w->set(i, j, original + h);
                const double mas = perdida(*w);
                w->set(i, j, original - h);
                const double menos = perdida(*w);
                w->set(i, j, original);
                const double numerico = (mas - menos) / (2.0 * h);
                coincide = coincide && std::fabs(numerico - gradiente->get(i, j)) < 1e-2 * std::max(1.0, std::fabs(numerico));
            }
        }
        CHECK(coincide);
    });

    prueba("traza: un evento por bloque y mismo resultado que multiplicar()", [] {
        auto a = MatrizFactory::crear(200, 150);
        auto b = MatrizFactory::crear(150, 130);
        MatrizUtils::inicializar_aleatorio(*a, 1);
        MatrizUtils::inicializar_aleatorio(*b, 2);
        std::vector<EventoBloque> traza;
        auto con_traza = a->multiplicar_con_traza(*b, traza);
        CHECK(con_traza->get_datos() == a->multiplicar(*b)->get_datos());
        CHECK(traza.size() == 4u * 3u);  // ceil(200/64) × ceil(130/64)
        bool coherente = true;
        std::vector<int> vistos(traza.size(), 0);
        for (const auto& e : traza) {
            coherente = coherente && e.trabajador >= 0 && e.inicio_s >= 0.0 && e.fin_s >= e.inicio_s &&
                        e.fila_bloque >= 0 && e.fila_bloque < 4 && e.columna_bloque >= 0 && e.columna_bloque < 3;
            if (coherente) ++vistos[e.fila_bloque * 3 + e.columna_bloque];
        }
        CHECK(coherente);
        CHECK(std::all_of(vistos.begin(), vistos.end(), [](int v) { return v == 1; }));
        // Un backend sin traza (la GPU simulada) multiplica igual y deja la traza vacía.
        auto a_gpu = MatrizFactory::crear(200, 150, ComputeTarget::GPU);
        MatrizUtils::inicializar_aleatorio(*a_gpu, 1);
        auto r_gpu = a_gpu->multiplicar_con_traza(*b, traza);
        CHECK(traza.empty() && MatrizUtils::validar_resultado(*con_traza, *r_gpu));
    });

    std::printf("\n%d verificaciones, %d fallas\n", verificaciones, fallas);
    return fallas == 0 ? 0 : 1;
}
