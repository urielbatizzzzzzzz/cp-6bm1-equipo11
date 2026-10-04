/*
 * matmul.c - Multiplicación de matrices ingenua (triple ciclo i-j-k), doble precisión.
 *
 * Uso:   ./matmul_XX [n] [reps] [etiqueta]
 * Ej.:   ./matmul_03 512 5 c_03
 *
 * Protocolo: 1 corrida de calentamiento descartada + `reps` corridas medidas.
 * Reloj: clock_gettime(CLOCK_MONOTONIC). Sin E/S dentro de la región medida.
 * Salida (una línea CSV por repetición, sin encabezado):
 *   variante,n,rep,tiempo_s,gflops,cpu_over_wall,checksum
 */
#define _POSIX_C_SOURCE 199309L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double wall_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static double cpu_now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static void matmul(int n, const double *A, const double *B, double *C)
{
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            double s = 0.0;
            for (int k = 0; k < n; k++)
                s += A[(size_t)i * n + k] * B[(size_t)k * n + j];
            C[(size_t)i * n + j] = s;
        }
}

static double checksum(int n, const double *C)
{
    double s = 0.0;
    for (size_t i = 0; i < (size_t)n * n; i++)
        s += C[i];
    return s;
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 512;
    int reps = argc > 2 ? atoi(argv[2]) : 5;
    const char *label = argc > 3 ? argv[3] : "c";
    if (n <= 0 || reps <= 0) {
        fprintf(stderr, "uso: %s [n>0] [reps>0] [etiqueta]\n", argv[0]);
        return 1;
    }

    size_t nn = (size_t)n * n;
    double *A = malloc(nn * sizeof *A);
    double *B = malloc(nn * sizeof *B);
    double *C = malloc(nn * sizeof *C);
    if (!A || !B || !C) {
        fprintf(stderr, "sin memoria para n=%d\n", n);
        return 1;
    }

    /* Valores deterministas y pequeños: el checksum es reproducible entre variantes. */
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            A[(size_t)i * n + j] = (double)((i + j) % 7) * 0.1;
            B[(size_t)i * n + j] = (double)((i * 3 + j) % 5) * 0.2;
        }

    matmul(n, A, B, C); /* calentamiento, descartado */

    double flops = 2.0 * (double)n * n * n;
    for (int r = 1; r <= reps; r++) {
        double c0 = cpu_now(), t0 = wall_now();
        matmul(n, A, B, C);
        double t1 = wall_now(), c1 = cpu_now();
        double t = t1 - t0;
        printf("%s,%d,%d,%.6f,%.4f,%.3f,%.6e\n",
               label, n, r, t, flops / t * 1e-9, (c1 - c0) / t, checksum(n, C));
    }

    free(A);
    free(B);
    free(C);
    return 0;
}
