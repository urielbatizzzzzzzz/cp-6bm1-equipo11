// matriz_utils.hpp — Utilidades independientes del backend: inicializar,
// validar e imprimir matrices.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>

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
};
