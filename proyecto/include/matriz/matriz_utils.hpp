// matriz_utils.hpp — Utilidades independientes del backend: inicializar,
// validar e imprimir matrices.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <stdexcept>
#include <string>

#include <omp.h>

#include "matriz.hpp"

class MatrizUtils {
public:
    // Llena con valores uniformes en [-1, 1), en paralelo.
    //
    // rand()/srand() NO sirven aquí: tienen estado global compartido y llamarlos
    // desde varios hilos es comportamiento indefinido. Cada fila usa su propio
    // generador <random>, sembrado con (semilla, fila). Así el resultado es
    // reproducible y además NO depende de cuántos hilos haya ni de cómo se
    // repartan las filas (sembrar por número de hilo sí dependería de eso).
    static void inicializar_aleatorio(Matriz& matriz, std::uint32_t semilla = 42) {
        const int filas = matriz.filas;
        const int columnas = matriz.columnas;
        float* datos = matriz.datos.data();

        #pragma omp parallel for schedule(static)
        for (int i = 0; i < filas; ++i) {
            std::seed_seq secuencia{semilla, static_cast<std::uint32_t>(i)};
            std::mt19937 generador(secuencia);
            std::uniform_real_distribution<float> distribucion(-1.0f, 1.0f);
            float* fila = datos + static_cast<std::size_t>(i) * columnas;
            for (int j = 0; j < columnas; ++j) fila[j] = distribucion(generador);
        }
    }

    // 1 en la diagonal, 0 fuera (también para rectangulares: diagonal principal).
    static void inicializar_identidad(Matriz& matriz) {
        std::fill(matriz.datos.begin(), matriz.datos.end(), 0.0f);
        const int diagonal = std::min(matriz.filas, matriz.columnas);
        for (int i = 0; i < diagonal; ++i) {
            matriz.datos[static_cast<std::size_t>(i) * matriz.columnas + i] = 1.0f;
        }
    }

    // 1, 2, 3, ... en orden row-major: fácil de seguir a mano al depurar.
    static void inicializar_secuencial(Matriz& matriz) {
        for (std::size_t idx = 0; idx < matriz.datos.size(); ++idx) {
            matriz.datos[idx] = static_cast<float>(idx + 1);
        }
    }

    // Compara elemento a elemento con tolerancia (nunca con == entre floats: el
    // orden de las sumas cambia entre implementaciones y el redondeo también).
    // Tolerancia mixta: absoluta para valores chicos, relativa para valores grandes.
    static bool validar_resultado(const Matriz& esperado, const Matriz& obtenido,
                                  float tolerancia = 1e-4f) {
        if (esperado.get_filas() != obtenido.get_filas() ||
            esperado.get_columnas() != obtenido.get_columnas()) {
            return false;
        }
        const auto& e = esperado.get_datos();
        const auto& o = obtenido.get_datos();
        for (std::size_t idx = 0; idx < e.size(); ++idx) {
            const float diferencia = std::fabs(e[idx] - o[idx]);
            const float escala = std::max(1.0f, std::fabs(e[idx]));
            if (!(diferencia <= tolerancia * escala)) return false;  // también atrapa NaN
        }
        return true;
    }

    // ---------------------------------------------------------------------
    // Operaciones elemento a elemento que necesita una red neuronal alrededor
    // de las multiplicaciones (bias, activaciones, gradientes, actualización).
    // Todas son O(filas·columnas), contra O(m·k·n) de multiplicar: por eso,
    // aunque se paralelizan, pesan poco en el tiempo total.
    // ---------------------------------------------------------------------

    // destino = origenᵀ. `destino` debe ser de columnas×filas del origen.
    static void transponer(const Matriz& origen, Matriz& destino) {
        const int filas = origen.filas, columnas = origen.columnas;
        if (destino.filas != columnas || destino.columnas != filas) {
            throw std::invalid_argument("transponer: el destino debe ser de " +
                                        std::to_string(columnas) + "x" + std::to_string(filas));
        }
        const float* o = origen.datos.data();
        float* d = destino.datos.data();
        #pragma omp parallel for schedule(static)
        for (int i = 0; i < filas; ++i) {
            for (int j = 0; j < columnas; ++j) {
                d[static_cast<std::size_t>(j) * filas + i] = o[static_cast<std::size_t>(i) * columnas + j];
            }
        }
    }

    // matriz[i][j] += fila[0][j] para cada fila i (el bias de una capa densa).
    static void sumar_vector_fila(Matriz& matriz, const Matriz& fila) {
        if (fila.filas != 1 || fila.columnas != matriz.columnas) {
            throw std::invalid_argument("sumar_vector_fila: se esperaba un vector de 1x" +
                                        std::to_string(matriz.columnas));
        }
        const int columnas = matriz.columnas;
        float* m = matriz.datos.data();
        const float* f = fila.datos.data();
        #pragma omp parallel for schedule(static)
        for (int i = 0; i < matriz.filas; ++i) {
            for (int j = 0; j < columnas; ++j) m[static_cast<std::size_t>(i) * columnas + j] += f[j];
        }
    }

    // destino[0][j] = suma de la columna j (gradiente del bias). destino: 1×columnas.
    static void sumar_columnas(const Matriz& matriz, Matriz& destino) {
        if (destino.filas != 1 || destino.columnas != matriz.columnas) {
            throw std::invalid_argument("sumar_columnas: el destino debe ser de 1x" +
                                        std::to_string(matriz.columnas));
        }
        std::fill(destino.datos.begin(), destino.datos.end(), 0.0f);
        const int columnas = matriz.columnas;
        for (int i = 0; i < matriz.filas; ++i) {
            for (int j = 0; j < columnas; ++j) {
                destino.datos[j] += matriz.datos[static_cast<std::size_t>(i) * columnas + j];
            }
        }
    }

    // destino += alfa · x  (con alfa = -tasa_aprendizaje es el paso de descenso de gradiente).
    static void escalar_y_sumar(Matriz& destino, float alfa, const Matriz& x) {
        validar_misma_forma(destino, x, "escalar_y_sumar");
        float* d = destino.datos.data();
        const float* v = x.datos.data();
        const std::size_t total = destino.datos.size();
        #pragma omp parallel for schedule(static)
        for (std::size_t idx = 0; idx < total; ++idx) d[idx] += alfa * v[idx];
    }

    // valor = funcion(valor) para cada elemento (p. ej. ReLU o escalar).
    template <typename Funcion>
    static void aplicar(Matriz& matriz, Funcion funcion) {
        float* d = matriz.datos.data();
        const std::size_t total = matriz.datos.size();
        #pragma omp parallel for schedule(static)
        for (std::size_t idx = 0; idx < total; ++idx) d[idx] = funcion(d[idx]);
    }

    // destino = funcion(destino, otra) elemento a elemento (p. ej. derivada de ReLU).
    template <typename Funcion>
    static void combinar(Matriz& destino, const Matriz& otra, Funcion funcion) {
        validar_misma_forma(destino, otra, "combinar");
        float* d = destino.datos.data();
        const float* o = otra.datos.data();
        const std::size_t total = destino.datos.size();
        #pragma omp parallel for schedule(static)
        for (std::size_t idx = 0; idx < total; ++idx) d[idx] = funcion(d[idx], o[idx]);
    }

    static void imprimir(const Matriz& matriz, int max_filas = 5, int max_columnas = 5) {
        const int filas = std::min(matriz.get_filas(), max_filas);
        const int columnas = std::min(matriz.get_columnas(), max_columnas);
        std::printf("  Matriz %dx%d%s\n", matriz.get_filas(), matriz.get_columnas(),
                    (filas < matriz.get_filas() || columnas < matriz.get_columnas())
                        ? " (recortada)" : "");
        for (int i = 0; i < filas; ++i) {
            std::printf("  [");
            for (int j = 0; j < columnas; ++j) std::printf(" %9.4f", matriz.get(i, j));
            std::printf(columnas < matriz.get_columnas() ? "  ... ]\n" : " ]\n");
        }
        if (filas < matriz.get_filas()) std::printf("  ...\n");
    }

private:
    static void validar_misma_forma(const Matriz& a, const Matriz& b, const char* operacion) {
        if (a.filas != b.filas || a.columnas != b.columnas) {
            throw std::invalid_argument(std::string(operacion) + ": las matrices deben tener la misma forma");
        }
    }
};
