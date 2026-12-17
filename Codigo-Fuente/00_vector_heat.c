/* ============================================================
 * vector_heat.c
 * Resolución de la ecuación del calor sobre un VECTOR 1D:
 *   v2[k] = 0.5*v[k] + 0.25*v[k+1] + 0.25*v[k-1]
 * Versiones: secuencial, OpenMP, MPI y MPI+OpenMP.
 * ============================================================ */

#include <stdio.h>      // printf, atoi, etc.
#include <stdlib.h>     // malloc, free, rand, srand
#include <string.h>     // memcpy, strcmp
#include <math.h>       // fabs, fmax
#include <mpi.h>        // MPI_Init, MPI_Scatter, MPI_Wtime...
#include <omp.h>        // omp_set_num_threads

#define NUM_REPET 20     // Nº de repeticiones para quedarnos con el mínimo tiempo

typedef double TypeVector;  // Tipo de los elementos del vector.
                            // Si se quiere int32: cambiar a 'int' y usar MPI_INT.

/* ------------------------------------------------------------
 * Inicializa el vector con valores aleatorios en [1, N].
 * ------------------------------------------------------------ */
void init_vector(TypeVector *v, int N) {
    for (int i = 0; i < N; ++i)                                      // Recorre todo el vector
        v[i] = 1.0 + (rand() / (double)RAND_MAX) * (N - 1);          // rand()/RAND_MAX ∈ [0,1] → v[i] ∈ [1,N]
}

/* ------------------------------------------------------------
 * Calcula el error relativo máximo entre dos vectores.
 * Se usa para comprobar que la versión paralela es correcta.
 * ------------------------------------------------------------ */
double max_rel_error_vector(TypeVector *a, TypeVector *b, int N) {
    double max_err = 0.0;                                            // Error máximo acumulado
    for (int i = 0; i < N; ++i) {                                    // Recorre los N elementos
        double diff  = fabs((double)a[i] - (double)b[i]);            // Diferencia absoluta
        double denom = fmax(1.0, fabs((double)a[i]));                // Denominador (evita división por 0)
        double rel   = diff / denom;                                 // Error relativo del elemento
        if (rel > max_err) max_err = rel;                            // Guarda el mayor
    }
    return max_err;                                                  // Devuelve el error relativo máximo
}

/* ------------------------------------------------------------
 * Versión SECUENCIAL: un solo hilo.
 * Copia 'init' en un buffer de trabajo y aplica N_ITER iteraciones.
 * ------------------------------------------------------------ */
void run_seq_vector(TypeVector *init, TypeVector *result, int N, int N_ITER) {
    TypeVector *v  = (TypeVector*)malloc(N * sizeof(TypeVector));    // Buffer actual
    TypeVector *v2 = (TypeVector*)malloc(N * sizeof(TypeVector));    // Buffer siguiente
    memcpy(v, init, N * sizeof(TypeVector));                         // Copia el vector inicial

    for (int it = 0; it < N_ITER; ++it) {                            // Bucle de iteraciones temporales
        for (int k = 1; k < N - 1; ++k)                              // Recorre el interior (bordes fijos)
            v2[k] = 0.5 * v[k] + 0.25 * v[k + 1] + 0.25 * v[k - 1];  // Media ponderada de vecinos
        v2[0] = v[0];                                                // Borde izquierdo fijo
        v2[N - 1] = v[N - 1];                                        // Borde derecho fijo
        TypeVector *tmp = v; v = v2; v2 = tmp;                       // Swap: se reutilizan buffers
    }
    memcpy(result, v, N * sizeof(TypeVector));                       // Copia resultado final
    free(v); free(v2);                                               // Libera memoria
}

/* ------------------------------------------------------------
 * Versión OpenMP: paraleliza el bucle interior con 'pOMP' hilos.
 * ------------------------------------------------------------ */
void run_omp_vector(TypeVector *init, TypeVector *result, int N, int N_ITER, int pOMP) {
    TypeVector *v  = (TypeVector*)malloc(N * sizeof(TypeVector));    // Buffer actual
    TypeVector *v2 = (TypeVector*)malloc(N * sizeof(TypeVector));    // Buffer siguiente
    memcpy(v, init, N * sizeof(TypeVector));                         // Copia inicial
    omp_set_num_threads(pOMP);                                       // Fija nº de hilos OpenMP

    for (int it = 0; it < N_ITER; ++it) {                            // Iteraciones temporales
        #pragma omp parallel for schedule(static)                    // Paraleliza el for siguiente
        for (int k = 1; k < N - 1; ++k)                              // Interior del vector
            v2[k] = 0.5 * v[k] + 0.25 * v[k + 1] + 0.25 * v[k - 1];  // Cálculo independiente por k
        v2[0]     = v[0];                                            // Borde izquierdo
        v2[N - 1] = v[N - 1];                                        // Borde derecho
        TypeVector *tmp = v; v = v2; v2 = tmp;                       // Swap de buffers
    }
    memcpy(result, v, N * sizeof(TypeVector));                       // Copia resultado
    free(v); free(v2);                                               // Libera memoria
}

/* ------------------------------------------------------------
 * Intercambio de halos en MPI.
 * Cada proceso tiene v_local[0] (halo izq.) y v_local[n_local+1]
 * (halo der.). Se intercambian con los vecinos.
 * ------------------------------------------------------------ */
void exchange_halos_vector(TypeVector *v, int pid, int pMPI, int n_local) {
    MPI_Status status;                                               // Estado de la comunicación
    if (pid > 0) {                                                   // Si hay vecino a la izquierda
        MPI_Sendrecv(&v[1], 1, MPI_DOUBLE, pid - 1, 10,              // Envía mi primera celda real
                     &v[0], 1, MPI_DOUBLE, pid - 1, 11,              // Recibe halo izq. del vecino
                     MPI_COMM_WORLD, &status);                       // Comunicador y estado
    }
    if (pid < pMPI - 1) {                                            // Si hay vecino a la derecha
        MPI_Sendrecv(&v[n_local], 1, MPI_DOUBLE, pid + 1, 11,        // Envía mi última celda real
                     &v[n_local + 1], 1, MPI_DOUBLE, pid + 1, 10,    // Recibe halo der. del vecino
                     MPI_COMM_WORLD, &status);                       // Comunicador y estado
    }
}

/* ------------------------------------------------------------
 * Versión MPI pura: 'pMPI' procesos, cada uno con n_local = N/pMPI
 * elementos reales + 2 celdas halo.
 * ------------------------------------------------------------ */
void run_mpi_vector(TypeVector *init_full, TypeVector *result_full,
                    int N, int N_ITER, int pid, int pMPI, int n_local) {
    int local_size = n_local + 2;                                    // Tamaño local con halos
    TypeVector *v_local  = (TypeVector*)malloc(local_size * sizeof(TypeVector)); // Buffer actual
    TypeVector *v2_local = (TypeVector*)malloc(local_size * sizeof(TypeVector)); // Buffer siguiente

    MPI_Scatter(init_full, n_local, MPI_DOUBLE,                      // Reparte N elementos
                &v_local[1], n_local, MPI_DOUBLE,                    // Cada proceso recibe n_local
                0, MPI_COMM_WORLD);                                  // Root = proceso 0

    exchange_halos_vector(v_local, pid, pMPI, n_local);              // Rellena halos iniciales

    for (int it = 0; it < N_ITER; ++it) {                            // Iteraciones temporales
        int start = 1, end = n_local;                                // Rango local por defecto
        if (pid == 0)          start = 2;                            // Proceso 0 no toca su borde global
        if (pid == pMPI - 1)   end   = n_local - 1;                  // Último no toca su borde global

        for (int k = start; k <= end; ++k)                           // Recorre celdas reales
            v2_local[k] = 0.5 * v_local[k]                           // Cálculo del stencil
                        + 0.25 * v_local[k + 1]                      // Vecino derecho
                        + 0.25 * v_local[k - 1];                     // Vecino izquierdo

        if (pid == 0)          v2_local[1]       = v_local[1];       // Borde global izq. fijo
        if (pid == pMPI - 1)   v2_local[n_local] = v_local[n_local]; // Borde global der. fijo

        TypeVector *tmp = v_local; v_local = v2_local; v2_local = tmp; // Swap de buffers

        if (it < N_ITER - 1)                                         // En la última iteración no hace falta
            exchange_halos_vector(v_local, pid, pMPI, n_local);      // Actualiza halos para siguiente iter.
    }

    MPI_Gather(&v_local[1], n_local, MPI_DOUBLE,                     // Reúne los n_local de cada proceso
               result_full, n_local, MPI_DOUBLE,                     // en result_full del root
               0, MPI_COMM_WORLD);                                   // Root = proceso 0

    free(v_local); free(v2_local);                                   // Libera memoria
}

/* ------------------------------------------------------------
 * Versión HÍBRIDA MPI+OpenMP: MPI reparte dominio, OpenMP
 * paralela el bucle interno dentro de cada proceso.
 * ------------------------------------------------------------ */
void run_hybrid_vector(TypeVector *init_full, TypeVector *result_full,
                       int N, int N_ITER, int pid, int pMPI,
                       int n_local, int pOMP) {
    int local_size = n_local + 2;                                    // Tamaño local con halos
    TypeVector *v_local  = (TypeVector*)malloc(local_size * sizeof(TypeVector)); // Buffer actual
    TypeVector *v2_local = (TypeVector*)malloc(local_size * sizeof(TypeVector)); // Buffer siguiente

    MPI_Scatter(init_full, n_local, MPI_DOUBLE,                      // Reparto inicial
                &v_local[1], n_local, MPI_DOUBLE,                    // a cada proceso
                0, MPI_COMM_WORLD);                                  // desde root

    exchange_halos_vector(v_local, pid, pMPI, n_local);              // Halos iniciales
    omp_set_num_threads(pOMP);                                       // Fija hilos OpenMP

    for (int it = 0; it < N_ITER; ++it) {                            // Iteraciones temporales
        int start = 1, end = n_local;                                // Rango local
        if (pid == 0)          start = 2;                            // Borde global izq.
        if (pid == pMPI - 1)   end   = n_local - 1;                  // Borde global der.

        #pragma omp parallel for schedule(static)                    // Paraleliza el for
        for (int k = start; k <= end; ++k)                           // Celdas reales
            v2_local[k] = 0.5 * v_local[k]                           // Stencil
                        + 0.25 * v_local[k + 1]                      // Vecino derecho
                        + 0.25 * v_local[k - 1];                     // Vecino izquierdo

        if (pid == 0)          v2_local[1]       = v_local[1];       // Borde global izq.
        if (pid == pMPI - 1)   v2_local[n_local] = v_local[n_local]; // Borde global der.

        TypeVector *tmp = v_local; v_local = v2_local; v2_local = tmp; // Swap

        if (it < N_ITER - 1)                                         // Si no es la última
            exchange_halos_vector(v_local, pid, pMPI, n_local);      // Actualiza halos
    }

    MPI_Gather(&v_local[1], n_local, MPI_DOUBLE,                     // Reúne resultados
               result_full, n_local, MPI_DOUBLE,                     // en root
               0, MPI_COMM_WORLD);                                   // desde proceso 0

    free(v_local); free(v2_local);                                   // Libera memoria
}

/*
=======================================================================
#######################################################################
=======================================================================
                PRUEBAS DE OPTIMIZACIÓN NUESTRAS
=======================================================================
#######################################################################
=======================================================================
*/

// DESENROLLADO Secuencial 2,4 Y 8 VECES

void run_seq_vector_unroll2(TypeVector *init, TypeVector *result, int N, int N_ITER) {
    TypeVector *v  = (TypeVector*)malloc(N * sizeof(TypeVector));
    TypeVector *v2 = (TypeVector*)malloc(N * sizeof(TypeVector));
    memcpy(v, init, N * sizeof(TypeVector));

    for (int it = 0; it < N_ITER; ++it) {
        int k = 1;
        for (; k + 1 < N - 1; k += 2) {
            v2[k]     = 0.5*v[k]   + 0.25*v[k+1] + 0.25*v[k-1];
            v2[k + 1] = 0.5*v[k+1] + 0.25*v[k+2] + 0.25*v[k];
        }
        for (; k < N - 1; ++k)
            v2[k] = 0.5*v[k] + 0.25*v[k+1] + 0.25*v[k-1];

        v2[0]     = v[0];
        v2[N - 1] = v[N - 1];
        TypeVector *tmp = v; v = v2; v2 = tmp;
    }
    memcpy(result, v, N * sizeof(TypeVector));
    free(v); free(v2);
}


void run_seq_vector_unroll4(TypeVector *init, TypeVector *result, int N, int N_ITER) {
    TypeVector *v  = (TypeVector*)malloc(N * sizeof(TypeVector));
    TypeVector *v2 = (TypeVector*)malloc(N * sizeof(TypeVector));
    memcpy(v, init, N * sizeof(TypeVector));

    for (int it = 0; it < N_ITER; ++it) {
        int k = 1;
        for (; k + 3 < N - 1; k += 4) {
            v2[k]     = 0.5*v[k]   + 0.25*v[k+1] + 0.25*v[k-1];
            v2[k + 1] = 0.5*v[k+1] + 0.25*v[k+2] + 0.25*v[k];
            v2[k + 2] = 0.5*v[k+2] + 0.25*v[k+3] + 0.25*v[k+1];
            v2[k + 3] = 0.5*v[k+3] + 0.25*v[k+4] + 0.25*v[k+2];
        }
        for (; k < N - 1; ++k)
            v2[k] = 0.5*v[k] + 0.25*v[k+1] + 0.25*v[k-1];

        v2[0]     = v[0];
        v2[N - 1] = v[N - 1];
        TypeVector *tmp = v; v = v2; v2 = tmp;
    }
    memcpy(result, v, N * sizeof(TypeVector));
    free(v); free(v2);
}

void run_seq_vector_unroll8(TypeVector *init, TypeVector *result, int N, int N_ITER) {
    TypeVector *v  = (TypeVector*)malloc(N * sizeof(TypeVector));
    TypeVector *v2 = (TypeVector*)malloc(N * sizeof(TypeVector));
    memcpy(v, init, N * sizeof(TypeVector));

    for (int it = 0; it < N_ITER; ++it) {
        int k = 1;
        for (; k + 7 < N - 1; k += 8) {
            v2[k]     = 0.5*v[k]   + 0.25*v[k+1] + 0.25*v[k-1];
            v2[k + 1] = 0.5*v[k+1] + 0.25*v[k+2] + 0.25*v[k];
            v2[k + 2] = 0.5*v[k+2] + 0.25*v[k+3] + 0.25*v[k+1];
            v2[k + 3] = 0.5*v[k+3] + 0.25*v[k+4] + 0.25*v[k+2];
            v2[k + 4] = 0.5*v[k+4] + 0.25*v[k+5] + 0.25*v[k+3];
            v2[k + 5] = 0.5*v[k+5] + 0.25*v[k+6] + 0.25*v[k+4];
            v2[k + 6] = 0.5*v[k+6] + 0.25*v[k+7] + 0.25*v[k+5];
            v2[k + 7] = 0.5*v[k+7] + 0.25*v[k+8] + 0.25*v[k+6];
        }
        for (; k < N - 1; ++k)
            v2[k] = 0.5*v[k] + 0.25*v[k+1] + 0.25*v[k-1];

        v2[0]     = v[0];
        v2[N - 1] = v[N - 1];
        TypeVector *tmp = v; v = v2; v2 = tmp;
    }
    memcpy(result, v, N * sizeof(TypeVector));
    free(v); free(v2);
}

// Desenrollado sobre mpi y hybrid

/* ------------------------------------------------------------
 * Versión MPI pura con desenrollado x4 en el bucle interior
 * ------------------------------------------------------------ */
void run_mpi_vector_unroll4(TypeVector *init_full, TypeVector *result_full,
                            int N, int N_ITER, int pid, int pMPI, int n_local) {
    int local_size = n_local + 2;
    TypeVector *v_local  = (TypeVector*)malloc(local_size * sizeof(TypeVector));
    TypeVector *v2_local = (TypeVector*)malloc(local_size * sizeof(TypeVector));

    MPI_Scatter(init_full, n_local, MPI_DOUBLE,
                &v_local[1], n_local, MPI_DOUBLE,
                0, MPI_COMM_WORLD);

    exchange_halos_vector(v_local, pid, pMPI, n_local);

    for (int it = 0; it < N_ITER; ++it) {
        int start = 1, end = n_local;
        if (pid == 0)          start = 2;
        if (pid == pMPI - 1)   end   = n_local - 1;

        int k = start;
        for (; k + 3 <= end; k += 4) {
            v2_local[k]     = 0.5*v_local[k]   + 0.25*v_local[k+1] + 0.25*v_local[k-1];
            v2_local[k + 1] = 0.5*v_local[k+1] + 0.25*v_local[k+2] + 0.25*v_local[k];
            v2_local[k + 2] = 0.5*v_local[k+2] + 0.25*v_local[k+3] + 0.25*v_local[k+1];
            v2_local[k + 3] = 0.5*v_local[k+3] + 0.25*v_local[k+4] + 0.25*v_local[k+2];
        }
        for (; k <= end; ++k)
            v2_local[k] = 0.5*v_local[k] + 0.25*v_local[k+1] + 0.25*v_local[k-1];

        if (pid == 0)          v2_local[1]       = v_local[1];
        if (pid == pMPI - 1)   v2_local[n_local] = v_local[n_local];

        TypeVector *tmp = v_local; v_local = v2_local; v2_local = tmp;

        if (it < N_ITER - 1)
            exchange_halos_vector(v_local, pid, pMPI, n_local);
    }

    MPI_Gather(&v_local[1], n_local, MPI_DOUBLE,
               result_full, n_local, MPI_DOUBLE,
               0, MPI_COMM_WORLD);

    free(v_local); free(v2_local);
}

/* ------------------------------------------------------------
 * Versión HÍBRIDA MPI+OpenMP con desenrollado x4
 * ------------------------------------------------------------ */
void run_hybrid_vector_unroll4(TypeVector *init_full, TypeVector *result_full,
                               int N, int N_ITER, int pid, int pMPI,
                               int n_local, int pOMP) {
    int local_size = n_local + 2;
    TypeVector *v_local  = (TypeVector*)malloc(local_size * sizeof(TypeVector));
    TypeVector *v2_local = (TypeVector*)malloc(local_size * sizeof(TypeVector));

    MPI_Scatter(init_full, n_local, MPI_DOUBLE,
                &v_local[1], n_local, MPI_DOUBLE,
                0, MPI_COMM_WORLD);

    exchange_halos_vector(v_local, pid, pMPI, n_local);
    omp_set_num_threads(pOMP);

    for (int it = 0; it < N_ITER; ++it) {
        int start = 1, end = n_local;
        if (pid == 0)          start = 2;
        if (pid == pMPI - 1)   end   = n_local - 1;

        int n_elements = end - start + 1;
        int n_blocks   = n_elements / 4;
        int k_end_block = start + n_blocks * 4;   // exclusive

        #pragma omp parallel for schedule(static)
        for (int k = start; k < k_end_block; k += 4) {
            v2_local[k]     = 0.5*v_local[k]   + 0.25*v_local[k+1] + 0.25*v_local[k-1];
            v2_local[k + 1] = 0.5*v_local[k+1] + 0.25*v_local[k+2] + 0.25*v_local[k];
            v2_local[k + 2] = 0.5*v_local[k+2] + 0.25*v_local[k+3] + 0.25*v_local[k+1];
            v2_local[k + 3] = 0.5*v_local[k+3] + 0.25*v_local[k+4] + 0.25*v_local[k+2];
        }
        for (int k = k_end_block; k <= end; ++k)
            v2_local[k] = 0.5*v_local[k] + 0.25*v_local[k+1] + 0.25*v_local[k-1];

        if (pid == 0)          v2_local[1]       = v_local[1];
        if (pid == pMPI - 1)   v2_local[n_local] = v_local[n_local];

        TypeVector *tmp = v_local; v_local = v2_local; v2_local = tmp;

        if (it < N_ITER - 1)
            exchange_halos_vector(v_local, pid, pMPI, n_local);
    }

    MPI_Gather(&v_local[1], n_local, MPI_DOUBLE,
               result_full, n_local, MPI_DOUBLE,
               0, MPI_COMM_WORLD);

    free(v_local); free(v2_local);
}


/* ------------------------------------------------------------
 * main: parsea argumentos, lanza la versión pedida, mide tiempos
 * y comprueba corrección.
 * Modos: seq | seq_u2 | seq_u4 | seq_u8 | omp | mpi | mpi_u4 |
 *        hybrid | hybrid_u4
 * ------------------------------------------------------------ */
int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);

    int pid, pMPI_actual;
    MPI_Comm_rank(MPI_COMM_WORLD, &pid);
    MPI_Comm_size(MPI_COMM_WORLD, &pMPI_actual);

    if (argc < 4) {
        if (pid == 0)
            printf("Uso:\n"
                   "  %s seq       N N_ITER\n"
                   "  %s seq_u2    N N_ITER\n"
                   "  %s seq_u4    N N_ITER\n"
                   "  %s seq_u8    N N_ITER\n"
                   "  %s omp       N N_ITER pOMP\n"
                   "  %s mpi       N N_ITER pMPI\n"
                   "  %s mpi_u4    N N_ITER pMPI\n"
                   "  %s hybrid    N N_ITER pMPI pOMP\n"
                   "  %s hybrid_u4 N N_ITER pMPI pOMP\n",
                   argv[0], argv[0], argv[0], argv[0],
                   argv[0], argv[0], argv[0], argv[0], argv[0]);
        MPI_Finalize(); return 1;
    }

    char *mode = argv[1];
    int N       = atoi(argv[2]);   // nº de elementos del vector
    int N_ITER  = atoi(argv[3]);   // nº de iteraciones temporales
    int pOMP = 1, pMPI = 1;

    if (strcmp(mode, "omp") == 0) {
        pOMP = atoi(argv[4]);
    } else if (strcmp(mode, "mpi") == 0 || strcmp(mode, "mpi_u4") == 0) {
        pMPI = atoi(argv[4]);
    } else if (strcmp(mode, "hybrid") == 0 || strcmp(mode, "hybrid_u4") == 0) {
        pMPI = atoi(argv[4]);
        pOMP = atoi(argv[5]);
    } else if (strcmp(mode, "seq")    != 0 &&
               strcmp(mode, "seq_u2") != 0 &&
               strcmp(mode, "seq_u4") != 0 &&
               strcmp(mode, "seq_u8") != 0) {
        if (pid == 0) printf("Modo no válido\n");
        MPI_Finalize(); return 1;
    }

    int es_secuencial = (strcmp(mode, "seq")    == 0 ||
                         strcmp(mode, "omp")    == 0 ||
                         strcmp(mode, "seq_u2") == 0 ||
                         strcmp(mode, "seq_u4") == 0 ||
                         strcmp(mode, "seq_u8") == 0);

    if (es_secuencial && pMPI_actual != 1) {
        if (pid == 0) printf("Ejecutar con: mpirun -np 1 %s ...\n", argv[0]);
        MPI_Finalize(); return 1;
    }
    if ((strcmp(mode, "mpi")    == 0 || strcmp(mode, "mpi_u4")    == 0 ||
         strcmp(mode, "hybrid") == 0 || strcmp(mode, "hybrid_u4") == 0) &&
        pMPI_actual != pMPI) {
        if (pid == 0) printf("Ejecutar con: mpirun -np %d %s ...\n", pMPI, argv[0]);
        MPI_Finalize(); return 1;
    }
    if (N % pMPI != 0) {
        if (pid == 0) printf("N debe ser divisible por pMPI\n");
        MPI_Finalize(); return 1;
    }

    TypeVector *init_full = NULL, *result_sec = NULL, *result_par = NULL;
    if (pid == 0) {
        init_full  = (TypeVector*)malloc(N * sizeof(TypeVector));
        result_sec = (TypeVector*)malloc(N * sizeof(TypeVector));
        result_par = (TypeVector*)malloc(N * sizeof(TypeVector));
        srand(0);
        init_vector(init_full, N);
    }

    double t_sec = 0.0, t_par = 0.0;

    /* -------- Secuencial base (siempre, es el baseline) -------- */
    if (pid == 0) {
        double min_t = 1e30;
        for (int rep = 0; rep < NUM_REPET; ++rep) {
            double start = MPI_Wtime();
            run_seq_vector(init_full, result_sec, N, N_ITER);
            double end = MPI_Wtime();
            double t = end - start;
            if (t < min_t) min_t = t;
        }
        t_sec = min_t;
    }
    MPI_Barrier(MPI_COMM_WORLD);

    /* -------- Versión pedida -------- */
    if (strcmp(mode, "omp") == 0) {
        double min_t = 1e30;
        for (int rep = 0; rep < NUM_REPET; ++rep) {
            double start = MPI_Wtime();
            run_omp_vector(init_full, result_par, N, N_ITER, pOMP);
            double end = MPI_Wtime();
            double t = end - start;
            if (t < min_t) min_t = t;
        }
        t_par = min_t;
    } else if (strcmp(mode, "mpi") == 0) {
        double min_t = 1e30;
        int n_local = N / pMPI;
        for (int rep = 0; rep < NUM_REPET; ++rep) {
            MPI_Barrier(MPI_COMM_WORLD);
            double start = MPI_Wtime();
            run_mpi_vector(init_full, result_par, N, N_ITER, pid, pMPI, n_local);
            double end = MPI_Wtime();
            if (pid == 0) {
                double t = end - start;
                if (t < min_t) min_t = t;
            }
            MPI_Barrier(MPI_COMM_WORLD);
        }
        if (pid == 0) t_par = min_t;
    } else if (strcmp(mode, "mpi_u4") == 0) {
        double min_t = 1e30;
        int n_local = N / pMPI;
        for (int rep = 0; rep < NUM_REPET; ++rep) {
            MPI_Barrier(MPI_COMM_WORLD);
            double start = MPI_Wtime();
            run_mpi_vector_unroll4(init_full, result_par, N, N_ITER,
                                   pid, pMPI, n_local);
            double end = MPI_Wtime();
            if (pid == 0) {
                double t = end - start;
                if (t < min_t) min_t = t;
            }
            MPI_Barrier(MPI_COMM_WORLD);
        }
        if (pid == 0) t_par = min_t;
    } else if (strcmp(mode, "hybrid") == 0) {
        double min_t = 1e30;
        int n_local = N / pMPI;
        for (int rep = 0; rep < NUM_REPET; ++rep) {
            MPI_Barrier(MPI_COMM_WORLD);
            double start = MPI_Wtime();
            run_hybrid_vector(init_full, result_par, N, N_ITER,
                              pid, pMPI, n_local, pOMP);
            double end = MPI_Wtime();
            if (pid == 0) {
                double t = end - start;
                if (t < min_t) min_t = t;
            }
            MPI_Barrier(MPI_COMM_WORLD);
        }
        if (pid == 0) t_par = min_t;
    } else if (strcmp(mode, "hybrid_u4") == 0) {
        double min_t = 1e30;
        int n_local = N / pMPI;
        for (int rep = 0; rep < NUM_REPET; ++rep) {
            MPI_Barrier(MPI_COMM_WORLD);
            double start = MPI_Wtime();
            run_hybrid_vector_unroll4(init_full, result_par, N, N_ITER,
                                      pid, pMPI, n_local, pOMP);
            double end = MPI_Wtime();
            if (pid == 0) {
                double t = end - start;
                if (t < min_t) min_t = t;
            }
            MPI_Barrier(MPI_COMM_WORLD);
        }
        if (pid == 0) t_par = min_t;
    } else if (strcmp(mode, "seq_u2") == 0) {
        if (pid == 0) {
            double min_t = 1e30;
            for (int rep = 0; rep < NUM_REPET; ++rep) {
                double start = MPI_Wtime();
                run_seq_vector_unroll2(init_full, result_par, N, N_ITER);
                double end = MPI_Wtime();
                double t = end - start;
                if (t < min_t) min_t = t;
            }
            t_par = min_t;
        }
    } else if (strcmp(mode, "seq_u4") == 0) {
        if (pid == 0) {
            double min_t = 1e30;
            for (int rep = 0; rep < NUM_REPET; ++rep) {
                double start = MPI_Wtime();
                run_seq_vector_unroll4(init_full, result_par, N, N_ITER);
                double end = MPI_Wtime();
                double t = end - start;
                if (t < min_t) min_t = t;
            }
            t_par = min_t;
        }
    } else if (strcmp(mode, "seq_u8") == 0) {
        if (pid == 0) {
            double min_t = 1e30;
            for (int rep = 0; rep < NUM_REPET; ++rep) {
                double start = MPI_Wtime();
                run_seq_vector_unroll8(init_full, result_par, N, N_ITER);
                double end = MPI_Wtime();
                double t = end - start;
                if (t < min_t) min_t = t;
            }
            t_par = min_t;
        }
    } else { // seq
        if (pid == 0) {
            t_par = t_sec;
            memcpy(result_par, result_sec, N * sizeof(TypeVector));
        }
    }

    /* -------- Resultados -------- */
    if (pid == 0) {
        double err = max_rel_error_vector(result_sec, result_par, N);
        double speedup = t_sec / t_par;
        double efficiency = speedup / (pMPI * pOMP);

        printf("Modo: %s\n", mode);
        printf("N=%d, N_ITER=%d, pMPI=%d, pOMP=%d\n",
               N, N_ITER, pMPI, pOMP);
        printf("Tiempo secuencial: %.6f s\n", t_sec);
        printf("Tiempo paralelo:   %.6f s\n", t_par);
        printf("Speedup: %.6f\n", speedup);
        printf("Eficiencia: %.6f\n", efficiency);
        printf("Error relativo max: %.6e\n", err);
        if (err > 1e-4) printf("*** ERROR EN RESULTADOS ***\n");

        free(init_full);
        free(result_sec);
        free(result_par);
    }

    MPI_Finalize();
    return 0;
}