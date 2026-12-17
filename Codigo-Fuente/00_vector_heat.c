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

#define NUM_REPET 5     // Nº de repeticiones para quedarnos con el mínimo tiempo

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

/* ------------------------------------------------------------
 * main: parsea argumentos, lanza la versión pedida, mide tiempos
 * y comprueba corrección.
 * ------------------------------------------------------------ */
int main(int argc, char **argv) {
    MPI_Init(&argc, &argv);                                          // Inicializa MPI

    int pid, pMPI_actual;                                            // Rango y tamaño reales
    MPI_Comm_rank(MPI_COMM_WORLD, &pid);                             // Mi identificador
    MPI_Comm_size(MPI_COMM_WORLD, &pMPI_actual);                     // Nº de procesos lanzados

    if (argc < 4) {                                                  // Faltan argumentos
        if (pid == 0)                                                // Solo root imprime
            printf("Uso:\n"
                   "  %s seq    N N_ITER\n"
                   "  %s omp    N N_ITER pOMP\n"
                   "  %s mpi    N N_ITER pMPI\n"
                   "  %s hybrid N N_ITER pMPI pOMP\n",
                   argv[0], argv[0], argv[0], argv[0]);              // Ayuda
        MPI_Finalize(); return 1;                                    // Termina MPI y sale
    }

    char *mode = argv[1];                                            // Modo: seq/omp/mpi/hybrid
    int N       = atoi(argv[2]);                                     // Tamaño del vector
    int N_ITER  = atoi(argv[3]);                                     // Nº de iteraciones
    int pOMP = 1, pMPI = 1;                                          // Valores por defecto

    if (strcmp(mode, "omp") == 0) {                                  // Modo OpenMP
        pOMP = atoi(argv[4]);                                        // Nº de hilos
    } else if (strcmp(mode, "mpi") == 0) {                           // Modo MPI
        pMPI = atoi(argv[4]);                                        // Nº de procesos
    } else if (strcmp(mode, "hybrid") == 0) {                        // Modo híbrido
        pMPI = atoi(argv[4]);                                        // Procesos
        pOMP = atoi(argv[5]);                                        // Hilos por proceso
    } else if (strcmp(mode, "seq") != 0) {                           // Modo desconocido
        if (pid == 0) printf("Modo no válido\n");                    // Aviso
        MPI_Finalize(); return 1;                                    // Sale
    }

    if ((strcmp(mode, "seq") == 0 || strcmp(mode, "omp") == 0) && pMPI_actual != 1) {
        if (pid == 0) printf("Ejecutar con: mpirun -np 1 %s ...\n", argv[0]); // seq/omp requieren 1 proceso
        MPI_Finalize(); return 1;
    }
    if ((strcmp(mode, "mpi") == 0 || strcmp(mode, "hybrid") == 0) && pMPI_actual != pMPI) {
        if (pid == 0) printf("Ejecutar con: mpirun -np %d %s ...\n", pMPI, argv[0]); // Coherencia
        MPI_Finalize(); return 1;
    }
    if (N % pMPI != 0) {                                             // Reparto debe ser exacto
        if (pid == 0) printf("N debe ser divisible por pMPI\n");     // Aviso
        MPI_Finalize(); return 1;
    }

    TypeVector *init_full = NULL, *result_sec = NULL, *result_par = NULL; // Buffers globales
    if (pid == 0) {                                                  // Solo root reserva
        init_full  = (TypeVector*)malloc(N * sizeof(TypeVector));    // Vector inicial
        result_sec = (TypeVector*)malloc(N * sizeof(TypeVector));    // Resultado secuencial
        result_par = (TypeVector*)malloc(N * sizeof(TypeVector));    // Resultado paralelo
        srand(0);                                                    // Semilla fija → reproducibilidad
        init_vector(init_full, N);                                   // Inicializa con random [1,N]
    }

    double t_sec = 0.0, t_par = 0.0;                                 // Tiempos mínimos

    /* -------- Secuencial (solo root) -------- */
    if (pid == 0) {                                                  // Solo proceso 0
        double min_t = 1e30;                                         // Mínimo inicial muy grande
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // NUM_REPET ejecuciones
            double start = MPI_Wtime();                              // Inicio cronómetro
            run_seq_vector(init_full, result_sec, N, N_ITER);        // Ejecuta secuencial
            double end = MPI_Wtime();                                // Fin cronómetro
            double t = end - start;                                  // Duración
            if (t < min_t) min_t = t;                                // Guarda mínimo
        }
        t_sec = min_t;                                               // Tiempo secuencial mínimo
    }
    MPI_Barrier(MPI_COMM_WORLD);                                     // Sincroniza todos los procesos

    /* -------- Paralelo según modo -------- */
    if (strcmp(mode, "omp") == 0) {                                  // OpenMP
        double min_t = 1e30;                                         // Mínimo
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // Repeticiones
            double start = MPI_Wtime();                              // Inicio
            run_omp_vector(init_full, result_par, N, N_ITER, pOMP);  // Ejecuta OpenMP
            double end = MPI_Wtime();                                // Fin
            double t = end - start;                                  // Duración
            if (t < min_t) min_t = t;                                // Mínimo
        }
        t_par = min_t;                                               // Tiempo paralelo
    } else if (strcmp(mode, "mpi") == 0) {                           // MPI
        double min_t = 1e30;                                         // Mínimo
        int n_local = N / pMPI;                                      // Elementos por proceso
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // Repeticiones
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza antes de medir
            double start = MPI_Wtime();                              // Inicio
            run_mpi_vector(init_full, result_par, N, N_ITER, pid, pMPI, n_local); // Ejecuta MPI
            double end = MPI_Wtime();                                // Fin
            if (pid == 0) {                                          // Solo root actualiza
                double t = end - start;                              // Duración
                if (t < min_t) min_t = t;                            // Mínimo
            }
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza tras medir
        }
        if (pid == 0) t_par = min_t;                                 // Guarda tiempo
    } else if (strcmp(mode, "hybrid") == 0) {                        // Híbrido
        double min_t = 1e30;                                         // Mínimo
        int n_local = N / pMPI;                                      // Elementos por proceso
        for (int rep = 0; rep < NUM_REPET; ++rep) {                  // Repeticiones
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza
            double start = MPI_Wtime();                              // Inicio
            run_hybrid_vector(init_full, result_par, N, N_ITER,
                              pid, pMPI, n_local, pOMP);             // Ejecuta híbrido
            double end = MPI_Wtime();                                // Fin
            if (pid == 0) {                                          // Solo root
                double t = end - start;                              // Duración
                if (t < min_t) min_t = t;                            // Mínimo
            }
            MPI_Barrier(MPI_COMM_WORLD);                             // Sincroniza
        }
        if (pid == 0) t_par = min_t;                                 // Guarda tiempo
    } else {                                                         // Modo seq
        if (pid == 0) {
            t_par = t_sec;                                           // Mismo tiempo
            memcpy(result_par, result_sec, N * sizeof(TypeVector));  // Mismo resultado
        }
    }

    /* -------- Resultados -------- */
    if (pid == 0) {                                                  // Solo root imprime
        double err = max_rel_error_vector(result_sec, result_par, N); // Error relativo máximo
        double speedup = t_sec / t_par;                              // Aceleración
        double efficiency = speedup / (pMPI * pOMP);                 // Eficiencia vs ideal

        printf("Modo: %s\n", mode);                                  // Modo ejecutado
        printf("N=%d, N_ITER=%d, pMPI=%d, pOMP=%d\n", N, N_ITER, pMPI, pOMP); // Parámetros
        printf("Tiempo secuencial: %.6f s\n", t_sec);                // Tiempo sec.
        printf("Tiempo paralelo:   %.6f s\n", t_par);                // Tiempo par.
        printf("Speedup: %.6f\n", speedup);                          // Aceleración
        printf("Eficiencia: %.6f\n", efficiency);                    // Eficiencia
        printf("Error relativo max: %.6e\n", err);                   // Error
        if (err > 1e-4) printf("*** ERROR EN RESULTADOS ***\n");     // Comprobación exigida

        free(init_full);                                             // Libera
        free(result_sec);                                            // Libera
        free(result_par);                                            // Libera
    }

    MPI_Finalize();                                                  // Finaliza MPI
    return 0;                                                        // Salida correcta
}