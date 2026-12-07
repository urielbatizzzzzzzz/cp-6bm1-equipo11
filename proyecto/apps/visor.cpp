// visor.cpp — Corre los experimentos del proyecto y exporta todo para el visor web.
//
// Uso (desde proyecto/):   ./build/visor            -> escribe visor/datos.js y visor/pesos.js
//                          ./build/visor otra/ruta  -> los escribe en otra/ruta/
// Luego se abre visor/index.html en cualquier navegador (no necesita servidor ni internet).
//
// Todo lo que exporta es MEDIDO en esta máquina, salvo la GPU T4, que es SIMULADA
// y así se marca en los datos y en el visor.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include <omp.h>

#include "red_neuronal.hpp"
#include "sistema.hpp"
#include "../tests/referencia_ingenua.hpp"

using namespace red;

// ------------------------------------------------------------------ JSON mínimo
class Json {
public:
    explicit Json(FILE* f) : f(f) {}
    void abrir_objeto(const char* clave = nullptr) { prefijo(clave); std::fputc('{', f); primero = true; }
    void cerrar_objeto() { std::fputc('}', f); primero = false; }
    void abrir_lista(const char* clave = nullptr) { prefijo(clave); std::fputc('[', f); primero = true; }
    void cerrar_lista() { std::fputc(']', f); primero = false; }
    void numero(const char* clave, double v, int decimales = 4) {
        prefijo(clave);
        if (std::isfinite(v)) std::fprintf(f, "%.*f", decimales, v); else std::fputs("null", f);
    }
    void entero(const char* clave, long v) { prefijo(clave); std::fprintf(f, "%ld", v); }
    void texto(const char* clave, const std::string& v) {
        prefijo(clave);
        std::fputc('"', f);
        for (char c : v) { if (c == '"' || c == '\\') std::fputc('\\', f); if (c != '\n') std::fputc(c, f); }
        std::fputc('"', f);
    }
    void booleano(const char* clave, bool v) { prefijo(clave); std::fputs(v ? "true" : "false", f); }

private:
    void prefijo(const char* clave) {
        if (!primero) std::fputc(',', f);
        primero = false;
        if (clave) std::fprintf(f, "\"%s\":", clave);
    }
    FILE* f;
    bool primero = true;
};

static std::unique_ptr<Matriz> aleatoria(int filas, int columnas, std::uint32_t semilla,
                                         ComputeTarget t = ComputeTarget::CPU) {
    auto m = MatrizFactory::crear(filas, columnas, t);
    MatrizUtils::inicializar_aleatorio(*m, semilla);
    return m;
}

// Exporta la red entrenada a pesos.js para "Dibuja un dígito": el navegador hace
// las mismas 3 multiplicaciones que la red para adivinar lo que dibujas.
// Los pesos van como enteros de 8 bits (uno por byte, con una escala por capa) y
// en base64: ~0.7 MB en vez de ~6 MB de texto; la exactitud casi no cambia.
static void exportar_pesos(const RedNeuronal& redn, const std::string& ruta, double exactitud, const char* fecha) {
    FILE* f = std::fopen(ruta.c_str(), "w");
    if (!f) { std::fprintf(stderr, "No se pudo escribir %s\n", ruta.c_str()); return; }
    std::fputs("// Generado por ./build/visor: la red entrenada (pesos cuantizados a 8 bits). No editar a mano.\nwindow.PESOS = ", f);
    Json j(f);
    j.abrir_objeto();
    j.texto("fecha", fecha);
    j.numero("exactitud_prueba", exactitud, 2);
    j.abrir_lista("capas");
    for (int c = 0; c < redn.num_capas(); ++c) {
        const Matriz& w = redn.pesos(c);
        const std::vector<float>& datos = w.get_datos();
        float maximo = 1e-12f;
        for (float v : datos) maximo = std::max(maximo, std::fabs(v));
        const float escala = maximo / 127.0f;
        std::vector<unsigned char> bytes(datos.size());
        for (std::size_t i = 0; i < datos.size(); ++i) {
            const long q = std::lround(std::clamp(datos[i] / escala, -127.0f, 127.0f));
            bytes[i] = static_cast<unsigned char>(static_cast<signed char>(q));
        }
        j.abrir_objeto();
        j.entero("entradas", w.get_filas());
        j.entero("salidas", w.get_columnas());
        j.booleano("relu", redn.usa_relu(c));
        j.numero("escala", escala, 10);
        j.texto("w", base64(bytes.data(), bytes.size()));  // fila por fila: entradas × salidas
        j.abrir_lista("b");
        for (float v : redn.bias(c).get_datos()) j.numero(nullptr, v, 6);
        j.cerrar_lista();
        j.cerrar_objeto();
    }
    j.cerrar_lista();
    j.cerrar_objeto();
    std::fputs(";\n", f);
    std::fclose(f);
}

static void progreso(const char* texto) { std::printf("  %s\n", texto); std::fflush(stdout); }

int main(int argc, char** argv) {
    const std::string carpeta = argc > 1 ? argv[1] : "visor";
    const std::string ruta = carpeta + "/datos.js";
    FILE* f = std::fopen(ruta.c_str(), "w");
    if (!f) {
        std::fprintf(stderr, "No se pudo escribir %s (¿existe la carpeta?)\n", ruta.c_str());
        return 1;
    }
    const int max_hilos = omp_get_max_threads();
    std::printf("Generando datos del visor con %d hilos (tarda ~1-2 min)...\n", max_hilos);

    std::fputs("// Generado por ./build/visor. No editar a mano.\nwindow.DATOS = ", f);
    Json j(f);
    j.abrir_objeto();

    char fecha[32];
    const std::time_t ahora = std::time(nullptr);
    std::strftime(fecha, sizeof(fecha), "%Y-%m-%d %H:%M", std::localtime(&ahora));

    // ---------------------------------------------------------------- máquina
    {
        j.abrir_objeto("maquina");
        j.texto("cpu", modelo_cpu());
        j.entero("hilos", max_hilos);
        j.texto("fecha", fecha);
        j.texto("backend", MatrizFactory::crear(1, 1)->nombre_backend());
        j.texto("corriente", corriente());
        j.cerrar_objeto();
    }

    // ---------------------------------------------------------------- 1. traza de hilos
    progreso("1/6 traza: qué hilo calcula cada bloque (n = 1024)");
    {
        const int n = 1024;
        auto a = aleatoria(n, n, 1), b = aleatoria(n, n, 2);
        j.abrir_objeto("traza");
        j.entero("n", n);
        j.entero("bloque", MatrizCPU::BLOCK_SIZE);
        j.entero("bloques_por_lado", (n + MatrizCPU::BLOCK_SIZE - 1) / MatrizCPU::BLOCK_SIZE);
        j.abrir_lista("corridas");
        std::vector<int> hilos = {1, 4, max_hilos};
        hilos.erase(std::unique(hilos.begin(), hilos.end()), hilos.end());
        for (int h : hilos) {
            omp_set_num_threads(h);
            std::vector<EventoBloque> traza;
            a->multiplicar_con_traza(*b, traza);  // calentamiento
            a->multiplicar_con_traza(*b, traza);
            double fin = 0.0;
            for (const auto& e : traza) fin = std::max(fin, e.fin_s);
            j.abrir_objeto();
            j.entero("hilos", h);
            j.numero("tiempo_ms", fin * 1e3, 3);
            j.abrir_lista("eventos");  // [fila_bloque, col_bloque, hilo, inicio_ms, fin_ms]
            for (const auto& e : traza) {
                j.abrir_lista();
                j.entero(nullptr, e.fila_bloque);
                j.entero(nullptr, e.columna_bloque);
                j.entero(nullptr, e.trabajador);
                j.numero(nullptr, e.inicio_s * 1e3, 3);
                j.numero(nullptr, e.fin_s * 1e3, 3);
                j.cerrar_lista();
            }
            j.cerrar_lista();
            j.cerrar_objeto();
        }
        j.cerrar_lista();
        j.cerrar_objeto();
        omp_set_num_threads(max_hilos);
    }

    // ---------------------------------------------------------------- 2. ingenuo vs optimizado
    progreso("2/6 método ingenuo contra MatrizCPU (256, 512, 1024)");
    j.abrir_lista("ingenuo_vs_cpu");
    for (int n : {256, 512, 1024}) {
        auto a = aleatoria(n, n, 10), b = aleatoria(n, n, 20);
        const int repeticiones = n <= 512 ? 3 : 1;
        double t_ingenuo = 0.0;
        for (int r = 0; r < repeticiones; ++r) {
            const auto inicio = Reloj::now();
            auto c = multiplicar_ingenuo(*a, *b);
            t_ingenuo += segundos_desde(inicio);
        }
        t_ingenuo /= repeticiones;
        const BenchmarkResult r = a->benchmark(*b, 5);
        j.abrir_objeto();
        j.entero("n", n);
        j.numero("ingenuo_s", t_ingenuo, 5);
        j.numero("cpu_s", r.tiempo_ms / 1e3, 6);
        j.numero("gflops_cpu", r.gflops, 2);
        j.numero("gflops_ingenuo", flops_multiplicacion(n, n, n) / 1e9 / t_ingenuo, 3);
        j.cerrar_objeto();
    }
    j.cerrar_lista();

    // ---------------------------------------------------------------- 3. escalamiento
    progreso("3/6 escalamiento: tamaños x hilos");
    {
        std::vector<int> hilos;
        for (int h = 1; h < max_hilos; h *= 2) hilos.push_back(h);
        hilos.push_back(max_hilos);
        j.abrir_lista("escalamiento");
        for (int n : {256, 512, 1024, 2048}) {
            auto a = aleatoria(n, n, 1), b = aleatoria(n, n, 2);
            double t1 = 0.0;
            for (int h : hilos) {
                omp_set_num_threads(h);
                const BenchmarkResult r = a->benchmark(*b, 3);
                if (h == 1) t1 = r.tiempo_ms;
                j.abrir_objeto();
                j.entero("n", n);
                j.entero("hilos", h);
                j.numero("tiempo_ms", r.tiempo_ms, 4);
                j.numero("gflops", r.gflops, 2);
                j.numero("speedup", t1 / r.tiempo_ms, 3);
                j.cerrar_objeto();
            }
        }
        j.cerrar_lista();
        omp_set_num_threads(max_hilos);
    }

    // ---------------------------------------------------------------- 4. GPU simulada
    progreso("4/6 CPU medida contra GPU T4 simulada");
    j.abrir_lista("gpu");
    for (int n : {256, 1024, 2048, 4096}) {
        auto a_cpu = aleatoria(n, n, 1), b = aleatoria(n, n, 2);
        auto a_gpu = aleatoria(n, n, 1, ComputeTarget::GPU);
        const BenchmarkResult cpu = a_cpu->benchmark(*b, n >= 4096 ? 2 : 3);
        const BenchmarkResult gpu = a_gpu->benchmark(*b, 1);
        j.abrir_objeto();
        j.entero("n", n);
        j.numero("cpu_ms", cpu.tiempo_ms, 3);
        j.numero("gpu_total_ms", gpu.tiempo_ms, 3);
        j.numero("gpu_kernel_ms", gpu.kernel_ms, 3);
        j.numero("gpu_pcie_ms", gpu.transferencia_ms, 3);
        j.booleano("simulado", gpu.simulado);
        j.cerrar_objeto();
    }
    j.cerrar_lista();

    // ---------------------------------------------------------------- 5. red neuronal
    progreso("5/6 red neuronal: entrenamiento con dígitos");
    {
        const std::vector<int> arquitectura = {kEntradas, 512, 256, kClases};
        const int lotes_entrenamiento = 40, lotes_prueba = 8, epocas = 10;
        const float tasa = 0.1f, ruido = 0.35f;
        const auto entrenamiento = generar_digitos(lotes_entrenamiento, 1, ruido);
        const auto prueba = generar_digitos(lotes_prueba, 2, ruido);
        auto optimizado = [](const Matriz& x, const Matriz& y) { return x * y; };

        RedNeuronal redn(arquitectura, optimizado, 7);
        const std::vector<float> w1_inicial = redn.pesos(0).get_datos();  // para ver qué aprendió
        j.abrir_objeto("red");
        j.texto("arquitectura", "784 -> 512 (ReLU) -> 256 (ReLU) -> 10 (softmax)");
        j.entero("parametros", redn.parametros());
        j.entero("ejemplos_entrenamiento", lotes_entrenamiento * kLote);
        j.entero("ejemplos_prueba", lotes_prueba * kLote);
        j.entero("lote", kLote);
        j.numero("tasa", tasa, 3);
        j.numero("exactitud_inicial", evaluar(redn, prueba), 2);

        std::vector<double> perdida_paso;
        j.abrir_lista("epocas");
        for (int epoca = 1; epoca <= epocas; ++epoca) {
            const double mult_antes = redn.tiempo_multiplicando_s;
            int aciertos = 0;
            double perdida = 0.0;
            const auto inicio = Reloj::now();
            for (const Lote& lote : entrenamiento) {
                const double p = paso(redn, lote, tasa, aciertos);
                perdida += p;
                perdida_paso.push_back(p);
            }
            const double t = segundos_desde(inicio);
            const double t_mult = redn.tiempo_multiplicando_s - mult_antes;
            j.abrir_objeto();
            j.entero("epoca", epoca);
            j.numero("perdida", perdida / lotes_entrenamiento, 5);
            j.numero("exactitud_entrenamiento", 100.0 * aciertos / (lotes_entrenamiento * kLote), 2);
            j.numero("exactitud_prueba", evaluar(redn, prueba), 2);
            j.numero("tiempo_s", t, 4);
            j.numero("fraccion_multiplicar", t_mult / t, 4);
            j.cerrar_objeto();
        }
        j.cerrar_lista();
        j.abrir_lista("perdida_paso");
        for (double p : perdida_paso) j.numero(nullptr, p, 4);
        j.cerrar_lista();

        // Matriz de confusión y ejemplos con su predicción.
        std::vector<std::vector<int>> confusion(kClases, std::vector<int>(kClases, 0));
        const double exactitud_final = evaluar(redn, prueba, &confusion);
        j.numero("exactitud_final", exactitud_final, 2);
        exportar_pesos(redn, carpeta + "/pesos.js", exactitud_final, fecha);
        j.abrir_lista("confusion");
        for (const auto& fila : confusion) {
            j.abrir_lista();
            for (int v : fila) j.entero(nullptr, v);
            j.cerrar_lista();
        }
        j.cerrar_lista();

        const Matriz& logits = redn.adelante(*prueba[0].x);
        j.abrir_lista("muestras");
        for (int i = 0; i < 40; ++i) {
            const auto prob = softmax_fila(logits, i);
            const int pred = static_cast<int>(std::max_element(prob.begin(), prob.end()) - prob.begin());
            j.abrir_objeto();
            j.entero("etiqueta", prueba[0].etiquetas[i]);
            j.entero("prediccion", pred);
            j.numero("confianza", prob[pred], 4);
            j.abrir_lista("pixeles");  // 0..255, de -1 a 2 (fondo 0 y trazo 1 más ruido)
            for (int p = 0; p < kEntradas; ++p) {
                const double v = (prueba[0].x->get(i, p) + 1.0) / 3.0;
                j.entero(nullptr, std::lround(std::clamp(v, 0.0, 1.0) * 255.0));
            }
            j.cerrar_lista();
            j.cerrar_objeto();
        }
        j.cerrar_lista();

        // Lo que APRENDIÓ cada neurona de la primera capa: cuánto cambió su columna de
        // pesos durante el entrenamiento (W1 final − W1 inicial), como imagen de 28×28.
        // Se eligen las 24 neuronas que más cambiaron.
        const Matriz& w1 = redn.pesos(0);
        const int ocultas = w1.get_columnas();
        auto cambio = [&](int p, int neurona) {
            return static_cast<double>(w1.get(p, neurona)) - w1_inicial[static_cast<std::size_t>(p) * ocultas + neurona];
        };
        std::vector<std::pair<double, int>> energia;
        for (int neurona = 0; neurona < ocultas; ++neurona) {
            double suma = 0.0;
            for (int p = 0; p < kEntradas; ++p) suma += cambio(p, neurona) * cambio(p, neurona);
            energia.emplace_back(-suma, neurona);
        }
        std::sort(energia.begin(), energia.end());
        j.abrir_lista("neuronas_capa1");
        for (int idx = 0; idx < 24; ++idx) {
            const int neurona = energia[idx].second;
            double maximo = 1e-12;
            for (int p = 0; p < kEntradas; ++p) maximo = std::max(maximo, std::fabs(cambio(p, neurona)));
            j.abrir_lista();
            for (int p = 0; p < kEntradas; ++p) j.entero(nullptr, std::lround(127.0 * cambio(p, neurona) / maximo));
            j.cerrar_lista();
        }
        j.cerrar_lista();

        // Desglose limpio: 3 épocas sin evaluar y se reporta la mediana (el tiempo
        // de una sola época varía bastante por el sistema operativo).
        RedNeuronal red_tiempo(arquitectura, optimizado, 7);
        int ignorar = 0;
        paso(red_tiempo, entrenamiento[0], tasa, ignorar);  // calentamiento
        std::vector<std::pair<double, double>> medidas;     // (época, multiplicar)
        for (int r = 0; r < 3; ++r) {
            const double mult_antes = red_tiempo.tiempo_multiplicando_s;
            const auto inicio = Reloj::now();
            for (const Lote& lote : entrenamiento) paso(red_tiempo, lote, tasa, ignorar);
            medidas.emplace_back(segundos_desde(inicio), red_tiempo.tiempo_multiplicando_s - mult_antes);
        }
        std::sort(medidas.begin(), medidas.end());
        const double t_epoca = medidas[1].first, t_mult_epoca = medidas[1].second;

        RedNeuronal red_ingenua(arquitectura, multiplicar_ingenuo, 7);
        const auto inicio_ingenuo = Reloj::now();
        for (int p = 0; p < 2; ++p) paso(red_ingenua, entrenamiento[p], tasa, ignorar);
        const double t_epoca_ingenua = segundos_desde(inicio_ingenuo) / 2 * lotes_entrenamiento;

        j.abrir_objeto("desglose");
        j.numero("epoca_s", t_epoca, 4);
        j.numero("multiplicar_s", t_mult_epoca, 4);
        j.numero("flops_multiplicar_paso", red_tiempo.flops_multiplicacion_por_paso(), 0);
        j.numero("flops_resto_paso", red_tiempo.flops_resto_por_paso(), 0);
        j.entero("multiplicaciones_por_paso", 8);
        j.numero("epoca_ingenua_estimada_s", t_epoca_ingenua, 3);
        j.cerrar_objeto();
        j.cerrar_objeto();
    }

    // ---------------------------------------------------------------- 6. gráficos 3D
    progreso("6/6 gráficos 3D: rotar los vértices de una dona (toro)");
    {
        // Vértices de un toro en coordenadas homogéneas (x, y, z, 1): una fila cada uno.
        const int vueltas_u = 40, vueltas_v = 16, vertices = vueltas_u * vueltas_v;
        const int cuadros = 90;  // una vuelta completa, 4° por cuadro
        const double pi = std::acos(-1.0);
        auto v = MatrizFactory::crear(vertices, 4);
        for (int iu = 0; iu < vueltas_u; ++iu) {
            for (int iv = 0; iv < vueltas_v; ++iv) {
                const double u = 2 * pi * iu / vueltas_u, w = 2 * pi * iv / vueltas_v;
                const int fila = iu * vueltas_v + iv;
                v->set(fila, 0, static_cast<float>((1.0 + 0.4 * std::cos(w)) * std::cos(u)));
                v->set(fila, 1, static_cast<float>(0.4 * std::sin(w)));
                v->set(fila, 2, static_cast<float>((1.0 + 0.4 * std::cos(w)) * std::sin(u)));
                v->set(fila, 3, 1.0f);
            }
        }
        // Una matriz de rotación por cuadro, todas pegadas lado a lado: (4 × 4·cuadros).
        // Así UNA sola multiplicación V·R calcula la posición de cada vértice en
        // cada cuadro de la animación (lo que hace la GPU de un videojuego).
        auto rotaciones = [&](int num_cuadros) {
            auto r = MatrizFactory::crear(4, 4 * num_cuadros);
            for (int c = 0; c < num_cuadros; ++c) {
                const double a = 2 * pi * c / num_cuadros, b = 0.6 + 0.5 * std::sin(a);
                // M = Rx(b) · Ry(a); como los vértices son filas, se usa Mᵀ.
                const double ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b);
                const double m[3][3] = {{ca, 0, sa}, {sb * sa, cb, -sb * ca}, {-cb * sa, sb, cb * ca}};
                for (int fila = 0; fila < 3; ++fila)
                    for (int col = 0; col < 3; ++col) r->set(col, 4 * c + fila, static_cast<float>(m[fila][col]));
                r->set(3, 4 * c + 3, 1.0f);
            }
            return r;
        };
        auto r = rotaciones(cuadros);
        const auto inicio = Reloj::now();
        auto resultado = *v * *r;
        const double t_ms = segundos_desde(inicio) * 1e3;

        j.abrir_objeto("tresd");
        j.entero("vueltas_u", vueltas_u);
        j.entero("vueltas_v", vueltas_v);
        j.entero("vertices", vertices);
        j.entero("cuadros", cuadros);
        j.numero("tiempo_ms", t_ms, 4);
        j.abrir_lista("posiciones");  // [cuadro][vértice] -> x, y, z
        for (int c = 0; c < cuadros; ++c) {
            j.abrir_lista();
            for (int fila = 0; fila < vertices; ++fila)
                for (int k = 0; k < 3; ++k) j.numero(nullptr, resultado->get(fila, 4 * c + k), 3);
            j.cerrar_lista();
        }
        j.cerrar_lista();

        // Escala de videojuego: 100 000 vértices × 30 cuadros en una multiplicación.
        const int vertices_grande = 100000, cuadros_grande = 30;
        auto v_grande = aleatoria(vertices_grande, 4, 5);
        auto r_grande = rotaciones(cuadros_grande);
        const BenchmarkResult rg = v_grande->benchmark(*r_grande, 3);
        j.abrir_objeto("grande");
        j.entero("vertices", vertices_grande);
        j.entero("cuadros", cuadros_grande);
        j.numero("tiempo_ms", rg.tiempo_ms, 3);
        j.numero("vertices_por_segundo", vertices_grande * static_cast<double>(cuadros_grande) / (rg.tiempo_ms / 1e3), 0);
        j.cerrar_objeto();
        j.cerrar_objeto();
    }

    j.cerrar_objeto();
    std::fputs(";\n", f);
    std::fclose(f);
    std::printf("Listo -> %s y %s/pesos.js. Abre visor/index.html en el navegador.\n", ruta.c_str(), carpeta.c_str());
    return 0;
}
