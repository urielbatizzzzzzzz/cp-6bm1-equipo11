// matriz.hpp — Interfaz abstracta Matriz, BenchmarkResult y ComputeTarget.
//
// Esta es la capa que ve el código cliente. No sabe nada de OpenMP, del
// tamaño de bloque ni de si los cálculos corren en CPU o en una GPU (simulada):
// eso lo decide MatrizFactory y lo resuelve cada implementación concreta.
#pragma once

#include <cmath>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

// Dónde queremos que se haga el cálculo.
//  - CPU : MatrizCPU (OpenMP + bloques de caché).
//  - GPU : MatrizGPU, una GPU SIMULADA (ver matriz_gpu.hpp).
//  - AUTO: hoy elige CPU, que es el único backend medido de verdad.
enum class ComputeTarget { CPU, GPU, AUTO };

// Resultado de un benchmark. Tiempos y métricas en double (ahí sí importa la
// precisión); los datos de la matriz son float.
struct BenchmarkResult {
    double tiempo_ms = 0.0;        // tiempo promedio de una multiplicación
    double gflops = 0.0;           // 2·m·k·n / tiempo
    double ancho_banda_gbs = 0.0;  // bytes mínimos movidos (A + B + C) / tiempo
    int iteraciones = 0;

    // Sólo para la GPU simulada: el tiempo no se midió, se estimó con un modelo.
    bool simulado = false;
    double transferencia_ms = 0.0;  // copiar A y B a la GPU y C de regreso
    double kernel_ms = 0.0;         // cálculo dentro de la GPU (incluye lanzamiento)

    void imprimir() const {
        std::printf("  tiempo: %10.3f ms | %8.2f GFLOPS | %7.2f GB/s | %d iteraciones",
                    tiempo_ms, gflops, ancho_banda_gbs, iteraciones);
        if (simulado) {
            std::printf(" | SIMULADO (kernel %.3f ms + transferencias %.3f ms)",
                        kernel_ms, transferencia_ms);
        }
        std::printf("\n");
    }
};

// Observabilidad: qué "trabajador" calculó cada bloque de la matriz resultado y
// cuándo. Permite VER el paralelismo (el visor anima estos eventos). Los tiempos
// son segundos desde que empezó la multiplicación.
struct EventoBloque {
    int fila_bloque;     // índice del bloque (no del elemento)
    int columna_bloque;
    int trabajador;      // hilo de la CPU (o bloque de hilos de la GPU simulada)
    double inicio_s;
    double fin_s;
};

class MatrizUtils;  // necesita escribir en `datos` directamente (inicializaciones)

class Matriz {
public:
    Matriz(int filas, int columnas) : filas(filas), columnas(columnas) {
        if (filas <= 0 || columnas <= 0) {
            throw std::invalid_argument("Matriz: las dimensiones deben ser positivas (" +
                                        std::to_string(filas) + "x" +
                                        std::to_string(columnas) + ")");
        }
        datos.assign(static_cast<std::size_t>(filas) * static_cast<std::size_t>(columnas), 0.0f);
    }
    virtual ~Matriz() = default;

    // ---- Contrato que cada backend debe cumplir ----
    virtual std::unique_ptr<Matriz> multiplicar(const Matriz& otra) = 0;
    virtual BenchmarkResult benchmark(const Matriz& otra, int iteraciones = 3) = 0;
    virtual std::string nombre_backend() const = 0;

    // Igual que multiplicar(), pero además llena `traza` con un evento por bloque
    // de salida. Un backend sin traza sólo multiplica y deja `traza` vacía.
    virtual std::unique_ptr<Matriz> multiplicar_con_traza(const Matriz& otra,
                                                          std::vector<EventoBloque>& traza) {
        traza.clear();
        return multiplicar(otra);
    }

    // ---- Acceso a elementos (con validación de rango) ----
    float get(int i, int j) const {
        validar_indices(i, j);
        return datos[indice(i, j)];
    }
    void set(int i, int j, float valor) {
        validar_indices(i, j);
        datos[indice(i, j)] = valor;
    }
    float operator()(int i, int j) const { return get(i, j); }

    int get_filas() const { return filas; }
    int get_columnas() const { return columnas; }
    const std::vector<float>& get_datos() const { return datos; }

    // Se acumula en double para que la suma de millones de float no pierda precisión.
    double sumar_elementos() const {
        double suma = 0.0;
        for (float valor : datos) suma += valor;
        return suma;
    }
    double norma_frobenius() const {
        double suma_cuadrados = 0.0;
        for (float valor : datos) suma_cuadrados += static_cast<double>(valor) * valor;
        return std::sqrt(suma_cuadrados);
    }

protected:
    std::vector<float> datos;  // almacenamiento lineal row-major: (i,j) -> i*columnas + j
    int filas;
    int columnas;

    // Comprobación común a todos los backends antes de multiplicar.
    void validar_compatible(const Matriz& otra) const {
        if (columnas != otra.get_filas()) {
            throw std::invalid_argument(
                "Dimensiones incompatibles: (" + std::to_string(filas) + "x" +
                std::to_string(columnas) + ") * (" + std::to_string(otra.get_filas()) + "x" +
                std::to_string(otra.get_columnas()) + "); las columnas de A deben ser igual a las filas de B");
        }
    }

private:
    std::size_t indice(int i, int j) const {
        return static_cast<std::size_t>(i) * static_cast<std::size_t>(columnas) +
               static_cast<std::size_t>(j);
    }
    void validar_indices(int i, int j) const {
        if (i < 0 || i >= filas || j < 0 || j >= columnas) {
            throw std::out_of_range("Índice (" + std::to_string(i) + "," + std::to_string(j) +
                                    ") fuera de una matriz de " + std::to_string(filas) + "x" +
                                    std::to_string(columnas));
        }
    }

    friend class MatrizUtils;
};

// ---- Fórmulas de métricas (compartidas por todos los backends) ----
// Están en un header incluido por varios .cpp: por eso son `inline` (regla ODR).

// Operaciones de punto flotante de C = A(m×k) · B(k×n): una multiplicación y una
// suma por cada término -> 2·m·k·n.
inline double flops_multiplicacion(int m, int k, int n) {
    return 2.0 * static_cast<double>(m) * static_cast<double>(k) * static_cast<double>(n);
}

// Bytes mínimos que hay que mover: leer A (m·k) y B (k·n) y escribir C (m·n).
// Vale también para matrices rectangulares (3·n² sólo sirve si son cuadradas).
inline double bytes_minimos_multiplicacion(int m, int k, int n) {
    const double elementos = static_cast<double>(m) * k + static_cast<double>(k) * n +
                             static_cast<double>(m) * n;
    return elementos * sizeof(float);
}

// Azúcar sintáctico: auto c = *a * *b;
inline std::unique_ptr<Matriz> operator*(const Matriz& a, const Matriz& b) {
    // multiplicar() no es const porque un backend podría guardar estado (p. ej. caché
    // de datos en GPU); A no se modifica, así que el const_cast es seguro.
    return const_cast<Matriz&>(a).multiplicar(b);
}
