// referencia_ingenua.hpp — Triple ciclo de libro (i-j-k, un hilo, sin bloques).
// Sólo es la vara de medir de las pruebas; NO forma parte de la librería.
#pragma once

#include <memory>
#include <vector>

#include "matriz/matriz_factory.hpp"

inline std::unique_ptr<Matriz> multiplicar_ingenuo(const Matriz& a, const Matriz& b) {
    const int m = a.get_filas(), k_total = a.get_columnas(), n = b.get_columnas();
    const std::vector<float>& da = a.get_datos();
    const std::vector<float>& db = b.get_datos();
    auto c = MatrizFactory::crear(m, n, ComputeTarget::CPU);
    for (int i = 0; i < m; ++i) {
        for (int j = 0; j < n; ++j) {
            float suma = 0.0f;
            for (int k = 0; k < k_total; ++k) {
                suma += da[static_cast<std::size_t>(i) * k_total + k] *
                        db[static_cast<std::size_t>(k) * n + j];
            }
            c->set(i, j, suma);
        }
    }
    return c;
}
