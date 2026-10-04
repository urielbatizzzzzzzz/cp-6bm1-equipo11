/*
 * hello_omp.c - Prueba mínima de OpenMP.
 *
 *   gcc -fopenmp hello_omp.c -o hello_omp
 *   OMP_NUM_THREADS=4 ./hello_omp     # deben salir 4 líneas
 */
#include <stdio.h>
#include <omp.h>

int main(void)
{
#pragma omp parallel
    {
        printf("Hola desde el hilo %d de %d\n",
               omp_get_thread_num(), omp_get_num_threads());
    }
    return 0;
}
