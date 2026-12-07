// matriz_cpu.hpp — MatrizCPU: multiplicación en CPU con OpenMP + bloques de caché.
//
// Es el backend real del proyecto. Su ruta por defecto ya es la optimizada:
// no existe un "modo lento" aparte (la versión ingenua vive fuera de la
// librería, en apps/ y tests/, sólo como vara de medir).
#pragma once

#include <algorithm>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <omp.h>

#include "matriz.hpp"

class MatrizCPU : public Matriz {
public:
    // Lado del bloque cuadrado. 64 floats = 256 B por fila de bloque; un bloque de
    // A, uno de B y uno de C ocupan 3 · 64·64 · 4 B = 48 KiB, del orden de la L1/L2
    // de un núcleo moderno, así que se quedan "en el escritorio" mientras se usan.
    static constexpr int BLOCK_SIZE = 64;

    MatrizCPU(int filas, int columnas) : Matriz(filas, columnas) {}

    std::string nombre_backend() const override { return "CPU (OpenMP + bloques)"; }

    std::unique_ptr<Matriz> multiplicar(const Matriz& otra) override {
        return multiplicar_interno(otra, nullptr);
    }

    // Misma multiplicación, registrando qué hilo calculó cada bloque y cuándo.
    std::unique_ptr<Matriz> multiplicar_con_traza(const Matriz& otra,
                                                  std::vector<EventoBloque>& traza) override {
        validar_compatible(otra);
        const int bloques_filas = (filas + BLOCK_SIZE - 1) / BLOCK_SIZE;
        const int bloques_columnas = (otra.get_columnas() + BLOCK_SIZE - 1) / BLOCK_SIZE;
        traza.assign(static_cast<std::size_t>(bloques_filas) * bloques_columnas, EventoBloque{});
        return multiplicar_interno(otra, traza.data());
    }

private:
    // La multiplicación optimizada. `eventos` es nullptr salvo cuando se pide traza.
    std::unique_ptr<Matriz> multiplicar_interno(const Matriz& otra, EventoBloque* eventos) {
        validar_compatible(otra);

        const int m = filas;                 // filas de A y de C
        const int k_total = columnas;        // dimensión que se suma
        const int n = otra.get_columnas();   // columnas de B y de C

        auto resultado = std::make_unique<MatrizCPU>(m, n);

        // Traza (opcional): cada bloque escribe en SU casilla del arreglo, así que
        // registrar no introduce condiciones de carrera.
        const int bloques_columnas = (n + BLOCK_SIZE - 1) / BLOCK_SIZE;
        const double t0 = omp_get_wtime();

        // Se toman los vectores crudos UNA sola vez, fuera de los ciclos. Dentro del
        // ciclo caliente se indexa directo: llamar get()/set() por elemento pasaría
        // por validaciones en cada iteración e impediría que el compilador vectorice.
        const float* a = this->get_datos().data();
        const float* b = otra.get_datos().data();
        float* c = resultado->datos.data();

        // PARALELISMO (OpenMP): se reparten los BLOQUES DE SALIDA (ii, jj) entre
        // los núcleos. Cada hilo es dueño exclusivo de su bloque de C: ningún otro
        // hilo escribe ahí, así que no hay condición de carrera y el resultado es
        // idéntico en cada corrida. Por eso kk (la dimensión de la suma) NO se
        // paraleliza: si dos hilos sumaran a la misma celda a la vez, se perderían
        // sumas de forma no determinista.
        // collapse(2) junta los dos ciclos en uno solo para tener más bloques que
        // repartir (con n = 256 sólo hay 4 filas de bloques, pero 16 bloques).
        // schedule(dynamic): los bloques del borde son más chicos; con reparto
        // dinámico un hilo que termina antes toma el siguiente bloque libre.
        #pragma omp parallel for collapse(2) schedule(dynamic)
        for (int ii = 0; ii < m; ii += BLOCK_SIZE) {
            for (int jj = 0; jj < n; jj += BLOCK_SIZE) {
                // Recorte en los bordes: si m o n no son múltiplos de BLOCK_SIZE,
                // el último bloque es más chico y no se sale del vector.
                const int i_fin = std::min(ii + BLOCK_SIZE, m);
                const int j_fin = std::min(jj + BLOCK_SIZE, n);
                const int ancho = j_fin - jj;
                const double inicio_bloque = eventos ? omp_get_wtime() - t0 : 0.0;

                // Acumulador local del bloque de C (64×64 floats = 16 KiB, cabe en
                // L1). Es privado del hilo y el compilador sabe que no se traslapa
                // con A ni con B, así que vectoriza el ciclo interno sin
                // comprobaciones extra; C en memoria se escribe una sola vez al final.
                float bloque_c[BLOCK_SIZE][BLOCK_SIZE] = {};

                // BLOQUES (tiling): en vez de recorrer toda la fila de A y toda la
                // columna de B de una vez (que no caben en caché para n grande), se
                // avanza por la dimensión de la suma en trozos de BLOCK_SIZE. Así
                // el bloque de B que se acaba de cargar se reutiliza para todas las
                // filas del bloque de A antes de ser expulsado de la caché.
                for (int kk = 0; kk < k_total; kk += BLOCK_SIZE) {
                    const int k_fin = std::min(kk + BLOCK_SIZE, k_total);

                    // Orden k-i-j dentro del bloque: una fila de B (k) se aplica a
                    // todas las filas del acumulador antes de pasar a la siguiente.
                    // Así dos vueltas seguidas escriben filas DISTINTAS de bloque_c y
                    // el procesador puede traslaparlas, en vez de esperar a que se
                    // termine de escribir la misma fila (lo que pasa con i-k-j).
                    for (int k = kk; k < k_fin; ++k) {
                        const float* fila_b = b + static_cast<std::size_t>(k) * n + jj;

                        for (int i = ii; i < i_fin; ++i) {
                            float* fila_c = bloque_c[i - ii];
                            const float a_ik = a[static_cast<std::size_t>(i) * k_total + k];

                            // Ciclo más interno sobre j: B y C se recorren por FILAS
                            // (memoria contigua), no por columnas como en el método
                            // ingenuo i-j-k. Cada iteración es independiente, así que
                            // con -O3 -march=native el compilador lo convierte en
                            // instrucciones vectoriales (varios floats a la vez).
                            // Aquí se ACUMULA la suma parcial del bloque kk.
                            for (int j = 0; j < ancho; ++j) {
                                fila_c[j] += a_ik * fila_b[j];
                            }
                        }
                    }
                }

                // Se copia el bloque terminado a su lugar en C (sólo este hilo lo toca).
                for (int i = ii; i < i_fin; ++i) {
                    std::copy(bloque_c[i - ii], bloque_c[i - ii] + ancho,
                              c + static_cast<std::size_t>(i) * n + jj);
                }

                if (eventos) {
                    const int fb = ii / BLOCK_SIZE, cb = jj / BLOCK_SIZE;
                    eventos[static_cast<std::size_t>(fb) * bloques_columnas + cb] =
                        EventoBloque{fb, cb, omp_get_thread_num(), inicio_bloque, omp_get_wtime() - t0};
                }
            }
        }
        return resultado;
    }

public:
    BenchmarkResult benchmark(const Matriz& otra, int iteraciones = 3) override {
        if (iteraciones < 1) {
            throw std::invalid_argument("benchmark: iteraciones debe ser >= 1 (se recibió " +
                                        std::to_string(iteraciones) + ")");
        }
        validar_compatible(otra);

        // Calentamiento NO medido: la primera vez la memoria está "fría" (páginas
        // sin tocar, caché vacía, hilos de OpenMP sin crear) y distorsionaría el promedio.
        multiplicar(otra);

        // steady_clock y NO high_resolution_clock: en Linux (y en WSL2) éste último es el
        // reloj del sistema, que se ajusta con saltos y puede ir hacia atrás; se llegaron
        // a medir tiempos negativos. steady_clock es monótono: sólo avanza.
        using reloj = std::chrono::steady_clock;
        double total_s = 0.0;
        for (int r = 0; r < iteraciones; ++r) {
            const auto inicio = reloj::now();
            auto c = multiplicar(otra);
            const auto fin = reloj::now();
            total_s += std::chrono::duration<double>(fin - inicio).count();
            // Se usa el resultado para que el compilador no pueda eliminar el cálculo.
            if (c->get_datos().empty()) throw std::logic_error("resultado vacío");
        }

        const double promedio_s = total_s / iteraciones;
        const int m = filas, k = columnas, n = otra.get_columnas();

        BenchmarkResult r;
        r.tiempo_ms = promedio_s * 1e3;
        r.gflops = flops_multiplicacion(m, k, n) / 1e9 / promedio_s;
        r.ancho_banda_gbs = bytes_minimos_multiplicacion(m, k, n) / 1e9 / promedio_s;
        r.iteraciones = iteraciones;
        return r;
    }
};
