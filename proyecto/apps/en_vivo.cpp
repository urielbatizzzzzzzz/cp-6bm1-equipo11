// en_vivo.cpp — Modo EN VIVO del visor: un servidor web pequeño que corre la
// librería en el momento en que el navegador lo pide y le va mandando lo que pasa.
//
// Uso (desde proyecto/):   ./build/en_vivo          -> http://localhost:8077
//                          ./build/en_vivo 9000     -> otro puerto
//
// Sirve los archivos de visor/ y además:
//   GET /api/estado                         máquina e hilos disponibles (JSON)
//   GET /api/traza?n=1024&hilos=8           multiplica AHORA con 1 y con `hilos` hilos y
//                                           devuelve qué hilo calculó cada bloque (JSON)
//   GET /api/carga?n=2048&hilos=8&segundos=6  multiplica sin parar y transmite (SSE) los
//                                           GFLOPS de cada vuelta y el uso de cada núcleo
//   GET /api/entrenar?hilos=16&epocas=5     entrena la red y transmite (SSE) la pérdida de
//                                           cada paso, la exactitud de cada época y los núcleos
//
// SSE (Server-Sent Events) es HTTP normal que no se cierra: el servidor escribe
// "event: nombre\ndata: {json}\n\n" cada vez que tiene algo nuevo y el navegador lo
// recibe al instante. No hace falta ninguna librería externa: sólo sockets POSIX.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <omp.h>

#include "red_neuronal.hpp"
#include "sistema.hpp"

using namespace red;

namespace {

std::string carpeta_visor = "visor";
int max_hilos = 1;
std::string cpu_modelo, estado_corriente;

// Un cálculo a la vez: dos al mismo tiempo se quitarían núcleos y las medidas no dirían nada.
std::mutex mutex_calculo;

std::string num(double v, int decimales) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimales, v);
    return buf;
}

std::string texto_json(const std::string& s) {
    std::string r = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') r += '\\';
        if (c != '\n' && c != '\r') r += c;
    }
    return r + "\"";
}

// ------------------------------------------------------------------ HTTP mínimo
bool enviar_todo(int fd, const std::string& s) {
    std::size_t enviado = 0;
    while (enviado < s.size()) {
        const ssize_t r = send(fd, s.data() + enviado, s.size() - enviado, MSG_NOSIGNAL);
        if (r <= 0) return false;
        enviado += static_cast<std::size_t>(r);
    }
    return true;
}

// Se permite cualquier origen para que también funcione con visor/index.html
// abierto con doble clic (file://), que llama a http://localhost:8077.
const char* const kCabecerasComunes = "Cache-Control: no-store\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n";

void responder(int fd, int codigo, const std::string& tipo, const std::string& cuerpo) {
    const char* texto = codigo == 200 ? "OK" : codigo == 404 ? "Not Found" : codigo == 409 ? "Conflict" : "Bad Request";
    std::ostringstream h;
    h << "HTTP/1.1 " << codigo << ' ' << texto << "\r\nContent-Type: " << tipo
      << "\r\nContent-Length: " << cuerpo.size() << "\r\n" << kCabecerasComunes << "\r\n";
    enviar_todo(fd, h.str() + cuerpo);
}

void responder_json(int fd, int codigo, const std::string& json) {
    responder(fd, codigo, "application/json; charset=utf-8", json);
}

// Flujo de Server-Sent Events. Lo usan dos hilos (el cálculo y el monitor de núcleos).
class Flujo {
public:
    explicit Flujo(int fd) : fd(fd) {
        vivo = enviar_todo(fd, std::string("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\n") + kCabecerasComunes + "\r\n");
    }
    bool evento(const char* nombre, const std::string& json) {
        std::lock_guard<std::mutex> candado(mutex);
        if (!vivo) return false;
        vivo = enviar_todo(fd, std::string("event: ") + nombre + "\ndata: " + json + "\n\n");
        return vivo;
    }
    bool sigue() const { return vivo; }  // false cuando el navegador cerró la página

private:
    int fd;
    std::mutex mutex;
    std::atomic<bool> vivo{false};
};

std::map<std::string, std::string> parsear_query(const std::string& q) {
    std::map<std::string, std::string> r;
    std::istringstream is(q);
    std::string par;
    while (std::getline(is, par, '&')) {
        const auto igual = par.find('=');
        if (igual != std::string::npos) r[par.substr(0, igual)] = par.substr(igual + 1);
    }
    return r;
}

int entero(const std::map<std::string, std::string>& q, const char* clave, int defecto, int minimo, int maximo) {
    const auto it = q.find(clave);
    const int v = it == q.end() ? defecto : std::atoi(it->second.c_str());
    return std::clamp(v, minimo, maximo);
}

// ------------------------------------------------------------------ uso de cada núcleo
// /proc/stat da, por núcleo, cuánto tiempo ha estado ocupado y cuánto en total.
// La diferencia entre dos lecturas da el % de uso en ese intervalo.
struct TiemposCpu {
    unsigned long long ocupado = 0, total = 0;
};

std::vector<TiemposCpu> leer_cpus() {
    std::ifstream f("/proc/stat");
    std::string linea;
    std::vector<TiemposCpu> v;
    while (std::getline(f, linea)) {
        if (linea.rfind("cpu", 0) != 0) break;
        if (linea.size() > 3 && linea[3] == ' ') continue;  // la línea "cpu " es la suma de todos
        std::istringstream is(linea);
        std::string nombre;
        unsigned long long x[8] = {0};  // user nice system idle iowait irq softirq steal
        is >> nombre;
        for (auto& valor : x) is >> valor;
        unsigned long long total = 0;
        for (auto valor : x) total += valor;
        v.push_back({total - x[3] - x[4], total});
    }
    return v;
}

// Mientras existe, manda cada 250 ms el % de uso de cada núcleo.
class MonitorNucleos {
public:
    explicit MonitorNucleos(Flujo& flujo) : flujo(flujo), hilo([this] { bucle(); }) {}
    ~MonitorNucleos() {
        parar = true;
        hilo.join();
    }

private:
    void bucle() {
        auto antes = leer_cpus();
        while (!parar) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            const auto ahora = leer_cpus();
            std::string json = "[";
            for (std::size_t i = 0; i < ahora.size() && i < antes.size(); ++i) {
                const double dt = static_cast<double>(ahora[i].total - antes[i].total);
                const double uso = dt > 0 ? 100.0 * static_cast<double>(ahora[i].ocupado - antes[i].ocupado) / dt : 0.0;
                json += (i ? "," : "") + num(std::clamp(uso, 0.0, 100.0), 0);
            }
            flujo.evento("nucleos", json + "]");
            antes = ahora;
        }
    }
    Flujo& flujo;
    std::atomic<bool> parar{false};
    std::thread hilo;  // al final: se inicia cuando lo demás ya existe
};

// ------------------------------------------------------------------ API
std::unique_ptr<Matriz> aleatoria(int filas, int columnas, std::uint32_t semilla) {
    auto m = MatrizFactory::crear(filas, columnas);
    MatrizUtils::inicializar_aleatorio(*m, semilla);
    return m;
}

void api_estado(int fd) {
    responder_json(fd, 200, "{\"cpu\":" + texto_json(cpu_modelo) + ",\"hilos\":" + std::to_string(max_hilos) +
                                ",\"corriente\":" + texto_json(estado_corriente) + ",\"bloque\":" +
                                std::to_string(MatrizCPU::BLOCK_SIZE) + "}");
}

// Misma forma que DATOS.traza de datos.js, para que el visor la reproduzca igual.
void api_traza(int fd, const std::map<std::string, std::string>& q) {
    const int n = entero(q, "n", 1024, 128, 2048), hilos = entero(q, "hilos", max_hilos, 1, max_hilos);
    auto a = aleatoria(n, n, 1), b = aleatoria(n, n, 2);
    const int bloque = MatrizCPU::BLOCK_SIZE;
    std::string json = "{\"n\":" + std::to_string(n) + ",\"bloque\":" + std::to_string(bloque) +
                       ",\"bloques_por_lado\":" + std::to_string((n + bloque - 1) / bloque) + ",\"corridas\":[";
    std::vector<int> lista = {1};
    if (hilos > 1) lista.push_back(hilos);
    for (std::size_t i = 0; i < lista.size(); ++i) {
        omp_set_num_threads(lista[i]);
        std::vector<EventoBloque> traza;
        a->multiplicar_con_traza(*b, traza);  // calentamiento
        a->multiplicar_con_traza(*b, traza);
        double fin = 0.0;
        for (const auto& e : traza) fin = std::max(fin, e.fin_s);
        json += std::string(i ? "," : "") + "{\"hilos\":" + std::to_string(lista[i]) + ",\"tiempo_ms\":" + num(fin * 1e3, 3) + ",\"eventos\":[";
        for (std::size_t k = 0; k < traza.size(); ++k) {
            const auto& e = traza[k];
            json += std::string(k ? "," : "") + "[" + std::to_string(e.fila_bloque) + "," + std::to_string(e.columna_bloque) + "," +
                    std::to_string(e.trabajador) + "," + num(e.inicio_s * 1e3, 3) + "," + num(e.fin_s * 1e3, 3) + "]";
        }
        json += "]}";
    }
    responder_json(fd, 200, json + "]}");
}

void api_carga(int fd, const std::map<std::string, std::string>& q) {
    const int n = entero(q, "n", 2048, 256, 4096), hilos = entero(q, "hilos", max_hilos, 1, max_hilos);
    const int segundos = entero(q, "segundos", 6, 1, 20);
    auto a = aleatoria(n, n, 1), b = aleatoria(n, n, 2);
    omp_set_num_threads(hilos);
    Flujo flujo(fd);
    flujo.evento("inicio", "{\"n\":" + std::to_string(n) + ",\"hilos\":" + std::to_string(hilos) + ",\"segundos\":" + std::to_string(segundos) + "}");
    {
        MonitorNucleos monitor(flujo);
        const auto inicio = Reloj::now();
        int vuelta = 0;
        while (flujo.sigue() && segundos_desde(inicio) < segundos) {
            const auto t0 = Reloj::now();
            auto c = *a * *b;
            const double s = segundos_desde(t0);
            flujo.evento("vuelta", "{\"vuelta\":" + std::to_string(++vuelta) + ",\"t\":" + num(segundos_desde(inicio), 3) +
                                       ",\"ms\":" + num(s * 1e3, 2) + ",\"gflops\":" + num(flops_multiplicacion(n, n, n) / s / 1e9, 2) + "}");
        }
    }
    flujo.evento("fin", "{}");
}

void api_entrenar(int fd, const std::map<std::string, std::string>& q) {
    const int hilos = entero(q, "hilos", max_hilos, 1, max_hilos), epocas = entero(q, "epocas", 5, 1, 10);
    const float tasa = 0.1f, ruido = 0.35f;
    // Los mismos datos que visor.cpp (mismas semillas); se generan una sola vez.
    static const auto entrenamiento = generar_digitos(40, 1, ruido);
    static const auto prueba = generar_digitos(8, 2, ruido);
    omp_set_num_threads(hilos);
    auto optimizado = [](const Matriz& x, const Matriz& y) { return x * y; };
    RedNeuronal redn({kEntradas, 512, 256, kClases}, optimizado, 7);

    Flujo flujo(fd);
    flujo.evento("inicio", "{\"epocas\":" + std::to_string(epocas) + ",\"pasos_por_epoca\":" + std::to_string(entrenamiento.size()) +
                               ",\"hilos\":" + std::to_string(hilos) + ",\"exactitud_inicial\":" + num(evaluar(redn, prueba), 2) + "}");
    MonitorNucleos monitor(flujo);
    const auto inicio = Reloj::now();
    int numero_paso = 0;
    for (int epoca = 1; epoca <= epocas && flujo.sigue(); ++epoca) {
        int aciertos = 0;
        const auto inicio_epoca = Reloj::now();
        for (const Lote& lote : entrenamiento) {
            const double mult_antes = redn.tiempo_multiplicando_s;
            const auto t0 = Reloj::now();
            const double perdida = paso(redn, lote, tasa, aciertos);
            const double ms = segundos_desde(t0) * 1e3;
            const double ms_mult = (redn.tiempo_multiplicando_s - mult_antes) * 1e3;
            if (!flujo.evento("paso", "{\"paso\":" + std::to_string(++numero_paso) + ",\"perdida\":" + num(perdida, 4) +
                                          ",\"ms\":" + num(ms, 2) + ",\"ms_multiplicar\":" + num(ms_mult, 2) + "}")) break;
        }
        const double t_epoca = segundos_desde(inicio_epoca);
        flujo.evento("epoca", "{\"epoca\":" + std::to_string(epoca) + ",\"s\":" + num(t_epoca, 3) +
                                  ",\"entrenamiento\":" + num(100.0 * aciertos / (entrenamiento.size() * kLote), 2) +
                                  ",\"prueba\":" + num(evaluar(redn, prueba), 2) + "}");
    }
    flujo.evento("fin", "{\"s\":" + num(segundos_desde(inicio), 3) + "}");
}

// ------------------------------------------------------------------ archivos del visor
std::string tipo_de(const std::string& ruta) {
    auto termina = [&](const char* ext) {
        const std::size_t n = std::strlen(ext);
        return ruta.size() >= n && ruta.compare(ruta.size() - n, n, ext) == 0;
    };
    if (termina(".html")) return "text/html; charset=utf-8";
    if (termina(".js")) return "text/javascript; charset=utf-8";
    if (termina(".css")) return "text/css; charset=utf-8";
    if (termina(".json")) return "application/json; charset=utf-8";
    if (termina(".png")) return "image/png";
    if (termina(".svg")) return "image/svg+xml";
    return "application/octet-stream";
}

void servir_archivo(int fd, std::string ruta) {
    if (ruta == "/") ruta = "/index.html";
    // Sólo nombres sencillos dentro de visor/: nada de "..", ni rutas raras.
    const bool valida = ruta.find("..") == std::string::npos &&
                        std::all_of(ruta.begin(), ruta.end(), [](char c) {
                            return std::isalnum(static_cast<unsigned char>(c)) || c == '/' || c == '.' || c == '_' || c == '-';
                        });
    std::ifstream f(carpeta_visor + ruta, std::ios::binary);
    if (!valida || !f) {
        responder(fd, 404, "text/plain; charset=utf-8", "No existe: " + ruta);
        return;
    }
    std::ostringstream contenido;
    contenido << f.rdbuf();
    responder(fd, 200, tipo_de(ruta), contenido.str());
}

void atender(int fd) {
    timeval espera{5, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &espera, sizeof(espera));
    std::string pedido;
    char buf[4096];
    while (pedido.find("\r\n\r\n") == std::string::npos && pedido.size() < 16384) {
        const ssize_t r = recv(fd, buf, sizeof(buf), 0);
        if (r <= 0) break;
        pedido.append(buf, static_cast<std::size_t>(r));
    }
    std::istringstream linea(pedido.substr(0, pedido.find("\r\n")));
    std::string metodo, objetivo;
    linea >> metodo >> objetivo;
    if (metodo != "GET" || objetivo.empty()) {
        responder(fd, 400, "text/plain; charset=utf-8", "Sólo GET");
        close(fd);
        return;
    }
    const auto signo = objetivo.find('?');
    const std::string ruta = objetivo.substr(0, signo);
    const auto q = parsear_query(signo == std::string::npos ? "" : objetivo.substr(signo + 1));

    if (ruta == "/api/estado") {
        api_estado(fd);
    } else if (ruta == "/api/traza" || ruta == "/api/carga" || ruta == "/api/entrenar") {
        std::unique_lock<std::mutex> candado(mutex_calculo, std::try_to_lock);
        if (!candado.owns_lock()) {
            responder_json(fd, 409, "{\"error\":\"La laptop está ocupada con otro cálculo; intenta en unos segundos.\"}");
        } else {
            std::printf("  %s\n", objetivo.c_str());
            std::fflush(stdout);
            if (ruta == "/api/traza") api_traza(fd, q);
            else if (ruta == "/api/carga") api_carga(fd, q);
            else api_entrenar(fd, q);
        }
    } else {
        servir_archivo(fd, ruta);
    }
    close(fd);
}

}  // namespace

int main(int argc, char** argv) {
    const int puerto = argc > 1 ? std::atoi(argv[1]) : 8077;
    if (argc > 2) carpeta_visor = argv[2];
    std::signal(SIGPIPE, SIG_IGN);  // si el navegador cierra, send() falla en vez de matar el programa
    max_hilos = omp_get_max_threads();
    cpu_modelo = modelo_cpu();
    estado_corriente = corriente();

    if (!std::ifstream(carpeta_visor + "/index.html")) {
        std::fprintf(stderr, "No encuentro %s/index.html. Corre el programa desde la carpeta proyecto/.\n", carpeta_visor.c_str());
        return 1;
    }
    const int servidor = socket(AF_INET, SOCK_STREAM, 0);
    const int si = 1;
    setsockopt(servidor, SOL_SOCKET, SO_REUSEADDR, &si, sizeof(si));
    sockaddr_in direccion{};
    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = htonl(INADDR_ANY);
    direccion.sin_port = htons(static_cast<uint16_t>(puerto));
    if (bind(servidor, reinterpret_cast<sockaddr*>(&direccion), sizeof(direccion)) < 0 || listen(servidor, 16) < 0) {
        std::perror("No se pudo abrir el puerto");
        return 1;
    }
    std::printf("Modo en vivo — %s, %d hilos, laptop %s\n", cpu_modelo.c_str(), max_hilos, estado_corriente.c_str());
    std::printf("  En esta computadora abre:  http://localhost:%d\n", puerto);
    std::printf("  Desde un celular en la misma red: http://<IP de esta computadora>:%d (ver README)\n", puerto);
    std::printf("  Ctrl+C para terminar.\n\n");
    std::fflush(stdout);
    while (true) {
        const int cliente = accept(servidor, nullptr, nullptr);
        if (cliente < 0) continue;
        std::thread(atender, cliente).detach();
    }
}
