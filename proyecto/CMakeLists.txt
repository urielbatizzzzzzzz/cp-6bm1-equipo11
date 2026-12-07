cmake_minimum_required(VERSION 3.16)
project(matriz_paralela LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Sin tipo de compilación explícito se usa Release: los benchmarks sin -O3 no dicen nada.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilación" FORCE)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -Wall -Wextra")

# OpenMP es obligatorio: sin él el programa compilaría, pero en un solo hilo,
# y todas las mediciones de paralelismo serían falsas. Mejor fallar aquí.
find_package(OpenMP)
if(NOT OpenMP_CXX_FOUND)
  message(FATAL_ERROR
    "No se encontró OpenMP para C++.\n"
    "  Ubuntu/WSL: sudo apt install build-essential (g++ ya trae OpenMP)\n"
    "  macOS:      brew install libomp  (o usar g++ de Homebrew: brew install gcc)")
endif()

# Librería header-only: sólo expone include/ y la dependencia de OpenMP.
add_library(matriz_paralela INTERFACE)
target_include_directories(matriz_paralela INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(matriz_paralela INTERFACE OpenMP::OpenMP_CXX)

add_executable(demo apps/demo.cpp)
target_link_libraries(demo PRIVATE matriz_paralela)

add_executable(benchmark apps/benchmark.cpp)
target_link_libraries(benchmark PRIVATE matriz_paralela)

# Red neuronal entrenada con la librería: la multiplicación como núcleo del Deep Learning.
add_executable(red_neuronal apps/red_neuronal.cpp)
target_link_libraries(red_neuronal PRIVATE matriz_paralela)

# Exporta mediciones reales a visor/datos.js para el visor web (visor/index.html).
add_executable(visor apps/visor.cpp)
target_link_libraries(visor PRIVATE matriz_paralela)

# Modo en vivo: servidor web mínimo (sockets POSIX) que corre la librería cuando el
# visor lo pide y le transmite el avance. Sólo Linux/WSL/macOS.
find_package(Threads REQUIRED)
add_executable(en_vivo apps/en_vivo.cpp)
target_link_libraries(en_vivo PRIVATE matriz_paralela Threads::Threads)

enable_testing()
add_executable(test_matriz tests/test_matriz.cpp)
target_link_libraries(test_matriz PRIVATE matriz_paralela)
add_test(NAME test_matriz COMMAND test_matriz)
