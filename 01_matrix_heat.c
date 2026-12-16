/* ============================================================
 * matrix_heat.c
 * Ecuación del calor sobre MATRIZ NxN:
 *   m2[i][j] = 0.2*(m[i][j] + m[i-1][j] + m[i+1][j]
 *                   + m[i][j-1] + m[i][j+1])
 * Versiones: secuencial, OpenMP, MPI y MPI+OpenMP.
 * ============================================================ */

#include <stdio.h>      // printf, atoi
#include <stdlib.h>     // malloc, free, rand, srand
#include <string.h>     // memcpy, strcmp
#include <math.h>       // fabs, fmax
#include <mpi.h>        // MPI
#include <omp.h>        // OpenMP

#define NUM_REPET 5     // Repeticiones para el tiempo mínimo
typedef double TypeVector;  // Tipo de elemento (cambiar a int + MPI_INT para int32)

/* ------------------------------------------------------------
 * Inicializa la matriz con random en [1, N].
 * Se almacena en memoria lineal (row-major): idx = i*N + j.
 * ------------------------------------------------------------ */
void init_matrix(TypeVector *m, int N) {
    size_t total = (size_t)N * N;                                    // Nº total de elementos (evita overflow)
    for (size_t i = 0; i < total; ++i)                               // Recorre toda la matriz
        m[i] = 1.0 + (rand() / (double)RAND_MAX) * (N - 1);          // Random en [1,N]
}

/* ------------------------------------------------------------
 * Error relativo máximo entre dos matrices.
 * ------------------------------------------------------------ */
double max_rel_error_matrix(TypeVector *a, TypeVector *b, int N) {
    double max_err = 0.0;                                            // Error máximo
    size_t total = (size_t)N * N;                                    // Total elementos
    for (size_t i = 0; i < total; ++i) {                             // Recorre todos
        double diff  = fabs((double)a[i] - (double)b[i]);            // Diferencia absoluta
        double denom = fmax(1.0, fabs((double)a[i]));                // Denominador seguro
        double rel   = diff / denom;                                 // Error relativo
        if (rel > max_err) max_err = rel;                            // Máximo
    }
    return max_err;                                                  // Devuelve
}

/* ------------------------------------------------------------
 * Versión SECUENCIAL.
 * ------------------------------------------------------------ */
void run_seq_matrix(TypeVector *init, TypeVector *result, int N, int N_ITER) {
    size_t total = (size_t)N * N;                                    // Total elementos
    TypeVector *m  = (TypeVector*)malloc(total * sizeof(TypeVector)); // Buffer actual
    TypeVector *m2 = (TypeVector*)malloc(total * sizeof(TypeVector)); // Buffer siguiente
    memcpy(m, init, total * sizeof(TypeVector));                     // Copia inicial

    for (int it = 0; it < N_ITER; ++it) {                            // Iteraciones temporales
        for (int i = 1; i < N - 1; ++i) {                            // Filas interiores
            for (int j = 1; j < N - 1; ++j) {                        // Columnas interiores
                size_t idx = (size_t)i * N + j;                      // Índice lineal (i,j)
                m2[idx] = 0.2 * ( m[idx]                             // Centro
                                + m[(size_t)(i - 1) * N + j]         // Arriba
                                + m[(size_t)(i + 1) * N + j]         // Abajo
                                + m[(size_t)i * N + (j - 1)]         // Izquierda
                                + m[(size_t)i * N + (j + 1)] );      // Derecha
            }
        }
        // Bordes fijos: columnas 0 y N-1
        for (int i = 0; i < N; ++i) {                                // Recorre filas
            m2[(size_t)i * N + 0]     = m[(size_t)i * N + 0];        // Columna izquierda
            m2[(size_t)i * N + N - 1] = m[(size_t)i * N + N - 1];    // Columna derecha
        }
        // Bordes fijos: filas 0 y N-1
        for (int j = 0; j < N; ++j) {                                // Recorre columnas
            m2[0 * N + j]               = m[0 * N + j];              // Fila superior
            m2[(size_t)(N - 1) * N + j] = m[(size_t)(N - 1) * N + j];// Fila inferior
        }
        TypeVector *tmp = m; m = m2; m2 = tmp;                       // Swap de buffers
    }
    memcpy(result, m, total * sizeof(TypeVector));                   // Copia resultado
    free(m); free(m2);                                               // Libera
}

/* ------------------------------------------------------------
 * Versión OpenMP.
 * collapse(2) fusiona los dos bucles en uno solo para repartir
 * mejor el trabajo entre hilos.
 * ------------------------------------------------------------ */
void run_omp_matrix(TypeVector *init, TypeVector *result, int N, int N_ITER, int pOMP) {
    size_t total = (size_t)N * N;                                    // Total
    TypeVector *m  = (TypeVector*)malloc(total * sizeof(TypeVector)); // Buffer actual
    TypeVector *m2 = (TypeVector*)malloc(total * sizeof(TypeVector)); // Buffer siguiente
    memcpy(m, init, total * sizeof(TypeVector));                     // Copia inicial
    omp_set_num_threads(pOMP);                                       // Hilos OpenMP

    for (int it = 0; it < N_ITER; ++it) {                            // Iteraciones
        #pragma omp parallel for collapse(2) schedule(static)        // Paraleliza i,j
        for (int i = 1; i < N - 1; ++i) {                            // Filas interiores
            for (int j = 1; j < N - 1; ++j) {                        // Columnas interiores
                size_t idx = (size_t)i * N + j;                      // Índice lineal
                m2[idx] = 0.2 * ( m[idx]                             // Centro
                                + m[(size_t)(i - 1) * N + j]         // Arriba
                                + m[(size_t)(i + 1) * N + j]         // Abajo
                                + m[(size_t)i * N + (j - 1)]         // Izquierda
                                + m[(size_t)i * N + (j + 1)] );      // Derecha
            }
        }
        for (int i = 0; i < N; ++i) {                                // Bordes columnas
            m2[(size_t)i * N + 0]     = m[(size_t)i * N + 0];        // Izquierda
            m2[(size_t)i * N + N - 1] = m[(size_t)i * N + N - 1];    // Derecha
        }
        for (int j = 0; j < N; ++j) {                                // Bordes filas
            m2[0 * N + j]               = m[0 * N + j];              // Superior
            m2[(size_t)(N - 1) * N + j] = m[(size_t)(N - 1) * N + j];// Inferior
        }
        TypeVector *tmp = m; m = m2; m2 = tmp;                       // Swap
    }
    memcpy(result, m, total * sizeof(TypeVector));                   // Resultado
    free(m); free(m2);                                               // Libera
}

/* ------------------------------------------------------------
 * Intercambio de halos en MPI (por filas).
 * Cada proceso tiene n_local filas reales + 1 halo arriba + 1 halo abajo.
 * m_local[0..N-1]       = halo superior
 * m_local[N..n_local*N] = filas reales
 * m_local[(n_local+1)*N] = halo inferior
 * ------------------------------------------------------------ */
void exchange_halos_matrix(TypeVector *m_local, int pid, int pMPI, int n_local, int N) {
    MPI_Status status;                                               // Estado comunicación
    if (pid > 0) {                                                   // Hay vecino arriba
        MPI_Sendrecv(&m_local[1 * N], N, MPI_DOUBLE, pid - 1, 20,    // Envía mi primera fila real
                     &m_local[0 * N], N, MPI_DOUBLE, pid - 1, 21,    // Recibe halo superior
                     MPI_COMM_WORLD, &status);                       // Comunicador
    }
    if (pid < pMPI - 1) {                                            // Hay vecino abajo
        MPI_Sendrecv(&m_local[(size_t)n_local * N], N, MPI_DOUBLE, pid + 1, 21, // Envía última fila real
                     &m_local[(size_t)(n_local + 1) * N], N, MPI_DOUBLE, pid + 1, 20, // Recibe halo inferior
                     MPI_COMM_WORLD, &status);                       // Comunicador
    }
}

/* ------------------------------------------------------------
 * Versión MPI pura.
 * Reparto por bloques de filas: n_local = N / pMPI filas por proceso.
 * ------------------------------------------------------------ */
void run_mpi_matrix(TypeVector *init_full, TypeVector *result_full,
                    int N, int N_ITER, int pid, int pMPI, int n_local) {
    size_t local_total = (size_t)(n_local + 2) * N;                  // Filas locales + 2 halos
    TypeVector *m_local  = (TypeVector*)malloc(local_total * sizeof(TypeVector)); // Buffer actual
    TypeVector *m2_local = (TypeVector*)malloc(local_total * sizeof(TypeVector)); // Buffer siguiente

    MPI_Scatter(init_full, n_local * N, MPI_DOUBLE,                  // Reparte n_local*N elementos
                &m_local[N], n_local * N, MPI_DOUBLE,                // Cada proceso recibe sus filas
                0, MPI_COMM_WORLD);                                  // Root = 0

    exchange_halos_matrix(m_local, pid, pMPI, n_local, N);           // Halos iniciales

    for (int it = 0; it < N_ITER; ++it) {                            // Iteraciones
        int li_start = (pid == 0) ? 2 : 1;                           // Fila local inicial
        int li_end   = (pid == pMPI - 1) ? n_local - 1 : n_local;    // Fila local final

        for (int li = li_start; li <= li_end; ++li) {                // Filas locales a computar
            for (int j = 1; j < N - 1; ++j) {                        // Columnas interiores
                size_t idx = (size_t)li * N + j;                     // Índice local
                m2_local[idx] = 0.2 * ( m_local[idx]                 // Centro
                    + m_local[(size_t)(li - 1) * N + j]              // Arriba
                    + m_local[(size_t)(li + 1) * N + j]              // Abajo
                    + m_local[(size_t)li * N + (j - 1)]              // Izquierda
                    + m_local[(size_t)li * N + (j + 1)] );           // Derecha
            }
        }

        // Bordes fijos: columnas 0 y N-1 de las filas reales
        for (int li = 1; li <= n_local; ++li) {                      // Filas reales
            m2_local[(size_t)li * N + 0]     = m_local[(size_t)li * N + 0];     // Izquierda
            m2_local[(size_t)li * N + N - 1] = m_local[(size_t)li * N + N - 1]; // Derecha
        }
        // Fila global 0 (la tiene el proceso 0 en li=1)
        if (pid == 0) {
            for (int j = 0; j < N; ++j)                              // Todas las columnas
                m2_local[1 * N + j] = m_local[1 * N + j];            // Copia fija
        }
        // Fila global N-1 (la tiene el último proceso en li=n_local)
        if (pid == pMPI - 1) {
            for (int j = 0; j < N; ++j)                              // Todas las columnas
                m2_local[(size_t)n_local * N + j] = m_local[(size_t)n_local * N + j]; // Copia fija
        }

        TypeVector *tmp = m_local; m_local = m2_local; m2_local = tmp; // Swap

        if (it < N_ITER - 1)                                         // Si no es la última iteración
            exchange_halos_matrix(m_local, pid, pMPI, n_local, N);   // Actualiza halos
    }

    MPI_Gather(&m_local[N], n_local * N, MPI_DOUBLE,                 // Reúne las filas reales
               result_full, n_local * N, MPI_DOUBLE,                 // en root
               0, MPI_COMM_WORLD);                                   // Root = 0

    free(m_local); free(m2_local);                                   // Libera
}

/* ------------------------------------------------------------
 * Versión HÍBRIDA MPI+OpenMP.
 * ------------------------------------------------------------ */
void run_hybrid_matrix(TypeVector *init_full, TypeVector *result_full,
                       int N, int N_ITER, int pid, int pMPI,
                       int n_local, int pOMP) {
    size_t local_total = (size_t)(n_local + 2) * N;                  // Filas locales + halos
    TypeVector *m_local  = (TypeVector*)malloc(local_total * sizeof(TypeVector)); // Buffer actual
    TypeVector *m2_local = (TypeVector*)malloc(local_total * sizeof(TypeVector)); // Buffer siguiente

    MPI_Scatter(init_full, n_local * N, MPI_DOUBLE,                  // Reparto inicial
                &m_local[N], n_local * N, MPI_DOUBLE,                // a cada proceso
                0, MPI_COMM_WORLD);                                  // desde root

    exchange_halos_matrix(m_local, pid, pMPI, n_local, N);           // Halos iniciales
    omp_set_num_threads(pOMP);                                       // Hilos OpenMP

    for (int it = 0; it < N_ITER; ++it) {                            // Iteraciones
        int li_start = (pid == 0) ? 2 : 1;                           // Fila local inicial
        int li_end   = (pid == pMPI - 1) ? n_local - 1 : n_local;    // Fila local final

        #pragma omp parallel for collapse(2) schedule(static)        // Paraleliza i,j
        for (int li = li_start; li <= li_end; ++li) {                // Filas locales
            for (int j = 1; j < N - 1; ++j) {                        // Columnas interiores
                size_t idx = (size_t)li * N + j;                     // Índice local
                m2_local[idx] = 0.2 * ( m_local[idx]                 // Centro
                    + m_local[(size_t)(li - 1) * N + j]              // Arriba
                    + m_local[(size_t)(li + 1) * N + j]              // Abajo
                    + m_local[(size_t)li * N + (j - 1)]              // Izquierda
                    + m_local[(size_t)li * N + (j + 1)] );           // Derecha
            }
        }

        for (int li = 1; li <= n_local; ++li) {                      // Bordes columnas
            m2_local[(size_t)li * N + 0]     = m_local[(size_t)li * N + 0];     // Izq.
            m2_local[(size_t)li * N + N - 1] = m_local[(size_t)li * N + N - 1]; // Der.
        }
        if (pid == 0) {                                              // Fila global 0
            for (int j = 0; j < N; ++j)
                m2_local[1 * N + j] = m_local[1 * N + j];            // Fija
        }
        if (pid == pMPI - 1) {                                       // Fila global N-1
            for (int j = 0; j < N; ++j)
                m2_local[(size_t)n_local * N + j] = m_local[(size_t)n_local * N + j]; // Fija
        }

        TypeVector *tmp = m_local; m_local = m2_local; m2_local = tmp; // Swap

        if (it < N_ITER - 1)                                         // Si no es última
            exchange_halos_matrix(m_local, pid, pMPI, n_local, N);   // Actualiza halos
    }

    MPI_Gather(&m_local[N], n_local * N, MPI_DOUBLE,                 // Reúne
               result_full, n_local * N, MPI_DOUBLE,                 // en root
               0, MPI_COMM_WORLD);                                   // desde 0

    free(m_local); free(m2_local);                                   // Libera
}

/* ------------------------------------------------------------
 * main: igual estructura que vector_heat.c pero con matriz.
 * ------------------------------------------------------------ */
int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);                                          // Inicializa MPI

    int pid, pMPI_actual;                                            // Rango y tamaño
    MPI_Comm_rank(MPI_COMM_WORLD, &pid);                             // Mi rango
    MPI_Comm_size(MPI_COMM_WORLD, &pMPI_actual);                     // Nº procesos

    if (argc < 4) {                                                  // Faltan argumentos
        if (pid == 0)
            printf("Uso:\n"
                   "  %s seq    N N_ITER\n"
                   "  %s omp    N N_ITER pOMP\n"
                   "  %s mpi    N N_ITER pMPI\n"
                   "  %s hybrid N N_ITER pMPI pOMP\n",
                   argv[0], argv[0], argv[0], argv[0]);              // Ayuda
        MPI_Finalize(); return 1;
    }

    char *mode = argv[1];                                            // Modo
    int N       = atoi(argv[2]);                                     // Dimensión NxN
    int N_ITER  = atoi(argv[3]);                                     // Iteraciones
    int pOMP = 1, pMPI = 1;                                          // Por defecto

    if (strcmp(mode, "omp") == 0) {                                  // OpenMP
        pOMP = atoi(argv[4]);                                        // Hilos
    } else if (strcmp(mode, "mpi") == 0) {                           // MPI
        pMPI = atoi(argv[4]);                                        // Procesos
    } else if (strcmp(mode, "hybrid") == 0) {                        // Híbrido
        pMPI = atoi(argv[4]);                                        // Procesos
        pOMP = atoi(argv[5]);                                        // Hilos
    } else if (strcmp(mode, "seq") != 0) {                           // Desconocido
        if (pid == 0) printf("Modo no válido\n");
        MPI_Finalize(); return 1;
    }

    if ((strcmp(mode, "seq") == 0 || strcmp(mode, "omp") == 0) && pMPI_actual != 1) {
        if (pid == 0) printf("Ejecutar con: mpirun -np 1 %s ...\n", argv[0]); // 1 proceso
        MPI_Finalize(); return 1;
    }
    if ((strcmp(mode, "mpi") == 0 || strcmp(mode, "hybrid") == 0) && pMPI_actual != pMPI) {
        if (pid == 0) printf("Ejecutar con: mpirun -np %d %s ...\n", pMPI, argv[0]); // Coherencia
        MPI_Finalize(); return 1;
    }
    if (N % pMPI != 0) {                                             // Divisible
        if (pid == 0) printf("N debe ser divisible por pMPI\n");
        MPI_Finalize(); return 1;
    }

    size_t total = (size_t)N * N;                                    // Total elementos
    TypeVector *init_full = NULL, *result_sec = NULL, *result_par = NULL; // Buffers globales
    if (pid == 0) {                                                  // Solo root
        init_full  = (TypeVector*)malloc(total * sizeof(TypeVector)); // Matriz inicial
        result_sec = (TypeVector*)malloc(total * sizeof(TypeVector)); // Resultado sec.
        result_par = (TypeVector*)malloc(total * sizeof(TypeVector)); // Resultado par.
        srand(0);                                                    // Semilla fija
        init_matrix(init_full, N);                                   // Inicializa
    }

    double t_sec = 0.0, t_par = 0.0;                                 // Tiempos mínimos

    /* -------- Secuencial -------- */
    if (pid == 0) {                                                  // Solo root
        double min_t = 1e30;                                         // Mínimo
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // Repeticiones
            double start = MPI_Wtime();                              // Inicio
            run_seq_matrix(init_full, result_sec, N, N_ITER);        // Ejecuta secuencial
            double end = MPI_Wtime();                                // Fin
            double t = end - start;                                  // Duración
            if (t < min_t) min_t = t;                                // Mínimo
        }
        t_sec = min_t;                                               // Guarda
    }
    MPI_Barrier(MPI_COMM_WORLD);                                     // Sincroniza

    /* -------- Paralelo -------- */
    if (strcmp(mode, "omp") == 0) {                                  // OpenMP
        double min_t = 1e30;                                         // Mínimo
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // Repeticiones
            double start = MPI_Wtime();                              // Inicio
            run_omp_matrix(init_full, result_par, N, N_ITER, pOMP);  // Ejecuta
            double end = MPI_Wtime();                                // Fin
            double t = end - start;                                  // Duración
            if (t < min_t) min_t = t;                                // Mínimo
        }
        t_par = min_t;                                               // Guarda
    } else if (strcmp(mode, "mpi") == 0) {                           // MPI
        double min_t = 1e30;                                         // Mínimo
        int n_local = N / pMPI;                                      // Filas por proceso
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // Repeticiones
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza
            double start = MPI_Wtime();                              // Inicio
            run_mpi_matrix(init_full, result_par, N, N_ITER, pid, pMPI, n_local); // Ejecuta
            double end = MPI_Wtime();                                // Fin
            if (pid == 0) {                                          // Root
                double t = end - start;                              // Duración
                if (t < min_t) min_t = t;                            // Mínimo
            }
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza
        }
        if (pid == 0) t_par = min_t;                                 // Guarda
    } else if (strcmp(mode, "hybrid") == 0) {                        // Híbrido
        double min_t = 1e30;                                         // Mínimo
        int n_local = N / pMPI;                                      // Filas por proceso
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // Repeticiones
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza
            double start = MPI_Wtime();                              // Inicio
            run_hybrid_matrix(init_full, result_par, N, N_ITER,
                              pid, pMPI, n_local, pOMP);             // Ejecuta
            double end = MPI_Wtime();                                // Fin
            if (pid == 0) {                                          // Root
                double t = end - start;                              // Duración
                if (t < min_t) min_t = t;                            // Mínimo
            }
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza
        }
        if (pid == 0) t_par = min_t;                                 // Guarda
    } else {                                                         // seq
        if (pid == 0) {
            t_par = t_sec;                                           // Igual
            memcpy(result_par, result_sec, total * sizeof(TypeVector)); // Mismo resultado
        }
    }

    /* -------- Resultados -------- */
    if (pid == 0) {                                                  // Root
        double err = max_rel_error_matrix(result_sec, result_par, N); // Error relativo
        double speedup = t_sec / t_par;                              // Aceleración
        double efficiency = speedup / (pMPI * pOMP);                 // Eficiencia

        printf("Modo: %s\n", mode);                                  // Modo
        printf("N=%d, N_ITER=%d, pMPI=%d, pOMP=%d\n", N, N_ITER, pMPI, pOMP); // Parámetros
        printf("Tiempo secuencial: %.6f s\n", t_sec);                // Tiempo sec.
        printf("Tiempo paralelo:   %.6f s\n", t_par);                // Tiempo par.
        printf("Speedup: %.6f\n", speedup);                          // Speedup
        printf("Eficiencia: %.6f\n", efficiency);                    // Eficiencia
        printf("Error relativo max: %.6e\n", err);                   // Error
        if (err > 1e-4) printf("*** ERROR EN RESULTADOS ***\n");     // Chequeo

        free(init_full);                                             // Libera
        free(result_sec);                                            // Libera
        free(result_par);                                            // Libera
    }

    MPI_Finalize();                                                  // Finaliza MPI
    return 0;                                                        // Fin
}