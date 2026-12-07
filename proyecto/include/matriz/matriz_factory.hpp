// matriz_factory.hpp — Único punto de creación de matrices.
//
// El código cliente pide "una matriz de m×n para CPU/GPU/AUTO" y recibe un
// std::unique_ptr<Matriz>; nunca nombra la clase concreta. Cambiar o agregar un
// backend (p. ej. una MatrizCUDA real) sólo toca este archivo.
#pragma once

#include <memory>
#include <stdexcept>

#include "matriz.hpp"
#include "matriz_cpu.hpp"
#include "matriz_gpu.hpp"

class MatrizFactory {
public:
    static std::unique_ptr<Matriz> crear(int filas, int columnas,
                                         ComputeTarget target = ComputeTarget::AUTO) {
        switch (target) {
            case ComputeTarget::CPU:
            case ComputeTarget::AUTO:  // CPU es el único backend con tiempos medidos
                return std::make_unique<MatrizCPU>(filas, columnas);
            case ComputeTarget::GPU:   // GPU simulada (T4); ver matriz_gpu.hpp
                return std::make_unique<MatrizGPU>(filas, columnas);
        }
        throw std::runtime_error("MatrizFactory: ComputeTarget desconocido");
    }
};
