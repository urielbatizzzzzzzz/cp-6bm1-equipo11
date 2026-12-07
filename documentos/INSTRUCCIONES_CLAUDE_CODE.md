# Instrucciones para Claude Code: construir el proyecto de Cómputo Paralelo

## Contexto

Somos el **Equipo 11** (Castorela Cuevas Uriel, Espino Carvajal Marco Moisés, Salinas Gonzales Diego Nahúm), de Ingeniería en Inteligencia Artificial en ESCOM-IPN. Ya diseñamos y defendimos en papel (documento de propuesta) la arquitectura de nuestro proyecto final de la materia **Cómputo Paralelo**: un programa en C++ que multiplica matrices mucho más rápido que el método ingenuo, usando paralelismo con OpenMP y optimización de memoria caché (bloques/tiling).

Lo que necesitamos ahora es que **construyas el proyecto completo y funcional**, respetando exactamente la arquitectura que ya definimos (no la rediseñes ni la simplifiques). El resultado debe ser un repositorio que compile, corra, se pueda probar y reproduzca benchmarks reales (medidos en la máquina donde compiles, no inventados).

Este documento ya pasó por una revisión para cerrar huecos técnicos. Los puntos marcados con ⚠️ son errores sutiles que identificamos a propósito: son fáciles de cometer sin darse cuenta, el programa "parece" funcionar, y solo se notan cuando alguien mide con cuidado o corre el programa varias veces y los resultados no coinciden. Trátalos como requisitos, no como sugerencias.

## Objetivo del programa

Dadas dos matrices, calcular su producto de la forma más rápida posible en CPU, comparando siempre contra una versión de referencia (secuencial, sin optimizar) para poder demostrar la mejora obtenida. El programa debe poder usarse como una pequeña "librería" (headers/clases) y también traer ejecutables de demostración.

## Arquitectura obligatoria (ya decidida, no cambiar la forma, solo implementarla bien)

El diseño es en capas, para separar "cómo se usa" de "cómo está optimizado por dentro":

```
Código cliente (demo, pruebas, ejemplos de red neuronal)
        │
        ▼
Interfaz abstracta  Matriz          (contrato: multiplicar, benchmark, get/set)
        │
        ▼
MatrizFactory                       (crea la implementación concreta correcta)
        │
        ▼
MatrizCPU : public Matriz           (OpenMP + bloques de caché, hoy el único backend real)
        │
        ▼
MatrizUtils                          (inicialización, validación, impresión — utilidades transversales)
```

### Clase `Matriz` (interfaz abstracta)

- Atributos protegidos: `std::vector<float> datos` (almacenamiento lineal, *row-major*), `int filas`, `int columnas`. Usa `float` (32 bits) en todo el proyecto para los datos de la matriz; usa `double` solo para tiempos y métricas (GFLOPS, ancho de banda), donde sí importa la precisión.
- Métodos virtuales puros:
  - `virtual std::unique_ptr<Matriz> multiplicar(const Matriz& otra) = 0;`
  - `virtual BenchmarkResult benchmark(const Matriz& otra, int iteraciones = 3) = 0;`
- Métodos concretos: `get(i,j)`, `set(i,j,valor)` (con validación de rango, lanzan `std::out_of_range`), `get_filas()`, `get_columnas()`, `get_datos()` (devuelve `const std::vector<float>&`), `sumar_elementos()`, `norma_frobenius()`, y `operator()(i,j)` como azúcar sintáctico de `get`.
- Debe existir `operator*` libre: `std::unique_ptr<Matriz> operator*(const Matriz&, const Matriz&)` que delegue en `multiplicar`. **⚠️ Si defines esta función en un header (no en un `.cpp`), márcala `inline`.** Como `include/matriz/*.hpp` lo va a incluir más de un archivo `.cpp` (demo, benchmark, tests), una función libre no-inline definida en un header viola la regla de una sola definición (ODR) y el enlazador falla con "symbol duplicado". Lo mismo aplica a cualquier otra función libre (no método de clase) que definas dentro de un header.

### Clase `MatrizCPU : public Matriz`

Es la única implementación real por ahora. Debe combinar **las dos optimizaciones siguientes en una sola ruta de cómputo** (el comportamiento por defecto de `MatrizCPU` ya debe ser el optimizado, no un "modo lento" aparte):

1. **Paralelización con OpenMP**: repartir el espacio de iteración de la matriz **resultado** entre los núcleos disponibles con `#pragma omp parallel for collapse(2) schedule(dynamic)`.
2. **Particionamiento en bloques (tiling)**: dividir en bloques cuadrados de tamaño `BLOCK_SIZE` (constante, valor por defecto `64`) y acumular el producto bloque a bloque, para maximizar la reutilización de datos en caché.

**⚠️ Tres errores sutiles que debes evitar explícitamente aquí, porque son fáciles de cometer sin que se note de inmediato:**

- **No paralelices sobre la dimensión de la suma.** El `#pragma omp parallel for collapse(2)` debe repartir los **bloques de salida** (los pares `(ii, jj)` que recorren filas/columnas de la matriz resultado), nunca el bloque `kk` (la dimensión que se acumula/suma). Si varios hilos escriben a la vez en la misma celda `resultado(i,j)` mientras acumulan sobre `k`, tienes una condición de carrera: el programa compilará, correrá, y a veces dará resultados correctos y a veces no, de forma no determinista. Cada hilo debe ser dueño exclusivo de una región de la matriz resultado que ningún otro hilo toca.
- **No llames a `get()`/`set()` elemento por elemento dentro del ciclo más interno.** Esas llamadas pasan por la tabla virtual de C++ en cada iteración, lo cual impide que el compilador optimice justo el ciclo más caliente del programa (y puede acabar con buena parte del *speedup* que se supone que estamos demostrando). En su lugar, al entrar a `multiplicar()`, obtén las referencias a los vectores crudos **una sola vez**: `const std::vector<float>& a = this->get_datos();` y `const std::vector<float>& b = otra.get_datos();`, y dentro de los ciclos indexa esos vectores directamente (`a[i*columnas+k]`, `b[k*otra.get_columnas()+j]`). `get_datos()` sí se llama una vez por fuera del ciclo, eso no tiene costo relevante.
- **Recorta los bloques en los bordes.** El tamaño de la matriz no siempre será múltiplo de `BLOCK_SIZE` (las pruebas, por ejemplo, usan matrices chiquitas de 3×3 o 7×7 para verificar corrección). Cada bloque debe limitarse con `std::min(inicio_bloque + BLOCK_SIZE, dimension_total)`, o el programa se sale de rango del `std::vector` para cualquier tamaño que no sea múltiplo exacto de 64.

`BenchmarkResult` es un struct simple:

```cpp
struct BenchmarkResult {
    double tiempo_ms;
    double gflops;
    double ancho_banda_gbs;
    int iteraciones;
    void imprimir() const; // imprime tiempo, GFLOPS y ancho de banda
};
```

`benchmark()` debe:
- Validar `iteraciones >= 1` (si no, lanzar `std::invalid_argument`; evita una división entre cero al promediar).
- Ejecutar una repetición de "calentamiento" que **no** se mida (la primera ejecución suele ser más lenta por memoria "fría"; si la cuentas, el promedio queda distorsionado).
- Ejecutar `multiplicar()` `iteraciones` veces, cronometrando con `std::chrono::high_resolution_clock`, y promediar.
- Calcular GFLOPS = `(2 * filas * columnas * columnas_otra) / 1e9 / tiempo_promedio_segundos`.
- Calcular ancho de banda aproximado = `(3 * filas * columnas * sizeof(float)) / 1e9 / tiempo_promedio_segundos`.

### Clase `MatrizFactory`

Un único punto de creación, con un `enum class ComputeTarget { CPU, GPU, AUTO };`. Por ahora:

```cpp
static std::unique_ptr<Matriz> crear(int filas, int columnas, ComputeTarget target = ComputeTarget::AUTO);
```

`CPU` y `AUTO` devuelven un `MatrizCPU`. `GPU` debe lanzar `std::runtime_error` indicando que es una extensión futura (**no implementes CUDA ni GPU en esta tarea**, solo deja el punto de extensión limpio: agregar después una clase `MatrizGPU` sin tocar el código cliente).

### Clase `MatrizUtils`

Funciones estáticas de apoyo, independientes de la estrategia de cómputo:
- `inicializar_aleatorio(Matriz&)`
- `inicializar_identidad(Matriz&)`
- `inicializar_secuencial(Matriz&)` (llena con 1, 2, 3... útil para depurar)
- `validar_resultado(const Matriz& esperado, const Matriz& obtenido, float tolerancia = 1e-4)` → `bool`
- `imprimir(const Matriz&, int max_filas = 5, int max_columnas = 5)` (para no imprimir matrices gigantes completas)

**⚠️ `inicializar_aleatorio` también corre en paralelo con `#pragma omp parallel for` (para que llenar matrices grandes no sea el cuello de botella). `rand()`/`srand()` de C no son seguros para llamarse desde varios hilos a la vez: tienen estado interno compartido, y usarlos aquí es comportamiento indefinido (puede parecer que funciona, y fallar solo a veces).** Usa en su lugar `<random>` con un generador por hilo, por ejemplo un `std::mt19937` declarado `thread_local` o uno por hilo dentro de la región paralela, sembrado con una semilla fija combinada con `omp_get_thread_num()` para que los resultados sean reproducibles entre corridas.

### Principio de diseño a respetar

El código cliente (demo, pruebas, ejemplos de red neuronal) **nunca** debe ver `#pragma omp`, el tamaño de bloque, ni detalles de paralelización. Solo debe llamar a `MatrizFactory::crear(...)`, `->multiplicar(...)` y `->benchmark(...)`. Esto es intencional: es la separación entre interfaz y estrategia de cómputo que ya defendimos.

Usa nombres en `snake_case` para métodos y variables (consistente con lo ya mostrado: `get_filas`, `inicializar_aleatorio`), no mezcles con `camelCase` en otras partes del código.

## Estructura de carpetas esperada

La librería es **header-only** (toda la implementación vive en los `.hpp` de `include/matriz/`, igual que en el diseño original). No necesitas separar declaración/implementación en archivos `.cpp` dentro de `src/`; si al final no usas esa carpeta, no la crees vacía.

```
matriz-paralela/
├── CMakeLists.txt
├── README.md
├── .gitignore                      (ignora build/, *.o, resultados.csv generados)
├── include/
│   └── matriz/
│       ├── matriz.hpp              (clase abstracta Matriz + BenchmarkResult + ComputeTarget)
│       ├── matriz_cpu.hpp          (MatrizCPU: OpenMP + tiling)
│       ├── matriz_factory.hpp
│       └── matriz_utils.hpp
├── apps/
│   ├── demo.cpp                    (ejecutable principal: ver sección "Funcionalidad" abajo)
│   └── benchmark.cpp               (ejecutable que corre y exporta los benchmarks)
├── tests/
│   └── test_matriz.cpp             (pruebas de corrección — ver abajo)
└── scripts/
    └── graficar_resultados.py      (opcional: lee resultados.csv y genera una gráfica; no es parte de los criterios de aceptación)
```

**Dónde va la implementación "ingenua" de referencia** (un solo hilo, sin bloques, usada solo para comparar en la demo y en las pruebas): **no la pongas dentro de `include/matriz/`**, porque no es parte de la arquitectura pública que estamos defendiendo — es solo una vara de medir. Impleméntala como una función libre pequeña directamente en `apps/demo.cpp` (y, si la necesitas también en pruebas, en un header interno como `tests/referencia_ingenua.hpp`, fuera de `include/`).

### CMake

- Mínimo CMake 3.16. Crea un target de librería `INTERFACE` (header-only) llamado `matriz_paralela` que exponga `include/` y enlace `OpenMP::OpenMP_CXX`.
- `find_package(OpenMP REQUIRED)`: si no se encuentra, CMake debe fallar en la configuración con un mensaje claro (por ejemplo, recordando que en macOS hace falta `brew install libomp`), no compilar silenciosamente sin paralelismo.
- Ejecutables esperados, enlazados contra `matriz_paralela`: `demo` (de `apps/demo.cpp`), `benchmark` (de `apps/benchmark.cpp`), y `test_matriz` (de `tests/test_matriz.cpp`, registrado con `enable_testing()` + `add_test(...)` para correr con `ctest`).
- Flags de compilación en Release: `-O3 -march=native -Wall -Wextra -std=c++17` (vía `CMAKE_CXX_FLAGS_RELEASE` o equivalente) además de lo que agregue `OpenMP::OpenMP_CXX`. El objetivo es compilar **sin ningún warning** de `-Wall -Wextra`; si queda alguno que no puedas evitar (por ejemplo, de una dependencia externa), explica por qué en el README en vez de simplemente ignorarlo.

## Qué debe poder hacer el programa (funcionalidad)

1. **Multiplicar matrices cuadradas y rectangulares** (siempre que las dimensiones sean compatibles; si no, lanzar `std::invalid_argument` con un mensaje claro).
2. **Medir su propio desempeño** con `benchmark()`, reportando tiempo, GFLOPS y ancho de banda.
3. **`apps/demo.cpp`** debe reproducir, con datos reales medidos en esa máquina (no inventados):
   - Una multiplicación simple de verificación (matriz identidad × matriz B, debe dar B, comparando con tolerancia, nunca con `==`).
   - Una simulación de "capa densa" de red neuronal: entrada `[batch, entrada]` × pesos `[entrada, salida]` + bias, para mostrar la aplicación a deep learning.
   - Una tabla de comparación: tiempo del método ingenuo (un solo hilo, sin bloques) contra `MatrizCPU`, para los tamaños 256, 512, 1024 (agrega 2048 solo si el método ingenuo no tarda más de ~30 segundos en esa máquina; si tarda más, omite ese tamaño y dilo explícitamente en la salida del programa en vez de dejarlo corriendo indefinidamente).
4. **`apps/benchmark.cpp`** debe correr un barrido de tamaños de matriz (al menos 3 tamaños) y de número de hilos (al menos 3 valores, incluyendo `1` y el máximo detectado con `omp_get_max_threads()`), usando `omp_set_num_threads(n)` dentro del mismo proceso para cambiar de un valor a otro (no dependas de relanzar el proceso con `OMP_NUM_THREADS`). Exporta los resultados a `resultados.csv` con columnas: `tamano,hilos,tiempo_ms,gflops,speedup_vs_1_hilo`, donde `speedup_vs_1_hilo = tiempo_con_1_hilo_del_mismo_tamano / tiempo_con_n_hilos`. Corre al menos 3 repeticiones por combinación tamaño/hilos y promedia (usa el mismo `benchmark()` de la librería, que ya promedia y descarta el calentamiento).

## Pruebas obligatorias (`tests/test_matriz.cpp`)

Usa un framework ligero (Catch2 header-only si está disponible, o si prefieres evitar dependencias externas, unas aserciones simples con `assert`/códigos de salida — pero que sean pruebas reales, no solo prints). Como mínimo:

- Multiplicar matriz identidad × B da B, **comparando con una tolerancia** (por ejemplo `1e-4`, usando `validar_resultado`), nunca con igualdad exacta de `float`: la paralelización y los bloques suman los números en un orden distinto al método ingenuo, así que el resultado será *casi* idéntico, no bit a bit idéntico.
- El resultado de `MatrizCPU` coincide (con tolerancia) con el de un triple ciclo de referencia para matrices pequeñas **que deliberadamente no sean múltiplo de `BLOCK_SIZE`** (por ejemplo 7×7 o 100×130), para verificar que el recorte de bloques en los bordes funciona. Usa `inicializar_secuencial` o aleatorias con semilla fija (vía `<random>`, no `rand()`) para que la prueba sea reproducible.
- Multiplicar dimensiones incompatibles lanza `std::invalid_argument`.
- `MatrizFactory::crear(..., ComputeTarget::GPU)` lanza `std::runtime_error`.
- `benchmark(..., 0)` o con `iteraciones` negativo lanza `std::invalid_argument`.
- El programa compila y las pruebas pasan con `ctest`.

## Comentarios y legibilidad del código

Esto es tan importante como que compile: el código debe poder explicarse en la defensa oral sin tener que releerlo media hora antes. Para cada optimización (el `#pragma omp` y el particionamiento en bloques), escribe un comentario breve en español que explique **por qué** está ahí (qué problema resuelve), no solo qué hace la línea. Evita nombres de variable de una sola letra salvo los índices de ciclos (`i`, `j`, `k`, `ii`, `jj`, `kk`, que ya son el estándar al hablar de multiplicación de matrices). Mantén `multiplicar()` como una función legible aunque tenga varios niveles de ciclos anidados: con indentación clara y comentarios en los puntos clave (dónde empieza cada bloque, dónde se acumula la suma) basta, no hace falta partirla en funciones más pequeñas si eso complica seguir el flujo de los ciclos.

## README.md que debes generar

Debe explicar, en español y en lenguaje simple (nada de relleno ni jerga innecesaria):
- Qué hace el proyecto y por qué (una red neuronal es, en el fondo, puras multiplicaciones de matrices).
- Las dos ideas clave (paralelismo entre núcleos, organización en bloques de caché) explicadas en una o dos frases cada una, sin fórmulas.
- Cómo compilarlo (`cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build`), y qué instalar si falla por no encontrar OpenMP (por ejemplo en macOS).
- Cómo correr la demo (`./build/demo`) y las pruebas (`ctest --test-dir build`).
- Cómo correr el benchmark (`./build/benchmark`) y, si generas la gráfica opcional, cómo verla.
- Una tabla con los resultados **reales** que obtuviste al compilar y correr en tu entorno (no copies los números de ejemplo de este documento: son solo el formato esperado, no el resultado real).
- Mención breve del equipo: Equipo 11 — Castorela Cuevas Uriel, Espino Carvajal Marco Moisés, Salinas Gonzales Diego Nahúm — ESCOM IPN, materia Cómputo Paralelo.

## Fuera de alcance (no lo hagas en esta tarea)

- No implementes CUDA/GPU real; solo deja el punto de extensión (`ComputeTarget::GPU` lanzando excepción).
- No agregues FP16/INT8 ni vectorización explícita con intrínsecos (AVX). La autovectorización que haga el compilador con `-O3 -march=native` es suficiente; no la fuerces a mano.
- No inventes ni copies cifras de rendimiento de ningún documento: todo benchmark que aparezca en el README o en los CSV debe salir de una ejecución real en la máquina donde compilaste.

## Criterios de aceptación (checklist final)

- [ ] El proyecto compila con `cmake --build build` en Release, sin errores y sin warnings de `-Wall -Wextra` (o con cada warning restante justificado en el README).
- [ ] `ctest` corre y todas las pruebas pasan, incluyendo la de tamaños no múltiplos de `BLOCK_SIZE`.
- [ ] Corriste el programa **más de una vez** sobre el mismo tamaño de matriz y los resultados numéricos son siempre los mismos (dentro de tolerancia): eso confirma que no hay condición de carrera.
- [ ] `inicializar_aleatorio` usa `<random>` con generadores seguros para hilos, no `rand()`/`srand()` dentro de la región paralela.
- [ ] Dentro de `MatrizCPU::multiplicar`, el ciclo más interno indexa vectores crudos obtenidos una sola vez (vía `get_datos()`), no llama a `get()`/`set()` elemento por elemento.
- [ ] `apps/demo` corre y muestra: verificación de corrección, ejemplo de capa densa, y tabla comparativa ingenuo-vs-optimizado con números reales.
- [ ] `apps/benchmark` genera `resultados.csv` con datos reales de al menos 3 tamaños de matriz y al menos 3 cantidades de hilos, incluyendo 1 y el máximo disponible.
- [ ] El código cliente (demo, tests) nunca usa `#pragma omp` ni conoce el tamaño de bloque directamente: solo pasa por `Matriz` / `MatrizFactory`.
- [ ] La implementación "ingenua" de referencia vive fuera de `include/matriz/` (solo en `apps/` o `tests/`), no contamina la librería.
- [ ] README.md completo, en español, simple y sin relleno, con los pasos de compilación/ejecución y una tabla de resultados reales.
- [ ] Se incluye el nombre del equipo (Equipo 11) y los tres integrantes en el README.
