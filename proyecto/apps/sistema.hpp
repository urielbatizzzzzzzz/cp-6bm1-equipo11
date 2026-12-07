// sistema.hpp — Datos de la máquina que comparten visor.cpp y en_vivo.cpp.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

// Modelo del procesador, leído de /proc/cpuinfo.
inline std::string modelo_cpu() {
    std::ifstream cpuinfo("/proc/cpuinfo");
    std::string linea;
    while (std::getline(cpuinfo, linea)) {
        if (linea.rfind("model name", 0) == 0) {
            const auto pos = linea.find(':');
            if (pos != std::string::npos) return linea.substr(pos + 2);
        }
    }
    return "desconocido";
}

// ¿Conectada a la corriente? En WSL2 se pregunta a Windows; fuera de WSL queda "desconocida".
// Importa porque en batería la CPU baja su frecuencia y todo sale más lento.
inline std::string corriente() {
    FILE* p = popen("powershell.exe -NoProfile -Command \"(Get-CimInstance Win32_Battery).BatteryStatus\" 2>/dev/null", "r");
    if (!p) return "desconocida";
    char buf[32] = {0};
    const bool leido = std::fgets(buf, sizeof(buf), p) != nullptr;
    pclose(p);
    if (!leido) return "desconocida";
    const int estado = std::atoi(buf);
    if (estado == 2) return "conectada";
    if (estado == 1) return "en batería";
    return "desconocida";
}

// Codifica bytes en base64 (para mandar los pesos de la red al navegador sin inflarlos).
inline std::string base64(const unsigned char* datos, std::size_t n) {
    static const char* const kTabla = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string salida;
    salida.reserve((n + 2) / 3 * 4);
    for (std::size_t i = 0; i < n; i += 3) {
        const unsigned v = (datos[i] << 16) | ((i + 1 < n ? datos[i + 1] : 0) << 8) | (i + 2 < n ? datos[i + 2] : 0);
        salida += kTabla[(v >> 18) & 63];
        salida += kTabla[(v >> 12) & 63];
        salida += i + 1 < n ? kTabla[(v >> 6) & 63] : '=';
        salida += i + 2 < n ? kTabla[v & 63] : '=';
    }
    return salida;
}
