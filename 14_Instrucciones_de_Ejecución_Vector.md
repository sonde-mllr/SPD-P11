# `mpirun ./vector_heat` — Guía de parámetros

> Referencia rápida para ejecutar y entender la práctica **SPD P11 — V 12:40**  
> Programa: `vector_heat` (ecuación del calor sobre vector 1D de **N** elementos)
> El programa `matrix_heat` recibe los mismos parámetros, sustituyendo `N` por la dimensión de la matriz cuadrada N×N.

---

## 1. Estructura general del comando

```bash
mpirun [opciones-mpirun] -np <procesos> ./vector_heat <modo> <N> <N_ITER> [pMPI] [pOMP]
```

Se divide en **dos partes**:

| Parte | Qué es |
|---|---|
| `mpirun ...` | Lanzador MPI: arranca los procesos y los conecta |
| `./vector_heat ...` | Tu programa: recibe sus argumentos propios |

---

## 2. Opciones de `mpirun` (antes del ejecutable)

| Opción | Significado |
|---|---|
| `mpirun` | Lanzador de MPI. Arranca `-np` copias del programa y las conecta por MPI. |
| `-np N` (o `-n N`) | **Number of Processes**: nº de procesos MPI a lanzar. Debe coincidir con `pMPI` en modos `mpi` y `hybrid`. |
| `--oversubscribe` | Permite lanzar **más procesos que núcleos físicos** detectados por OpenMPI. Tu Ryzen 3 3100 tiene 4 núcleos físicos; sin este flag, `-np 8` falla con *"not enough slots"*. Con él, OpenMPI usa los 8 hilos lógicos (SMT). **No es sobresuscripción real** en tu caso: son hilos de hardware que existen. |
| `-hostfile fichero` | (Opcional) Lista de máquinas donde lanzar procesos. No se usa en local. |
| `--bind-to core` | (Opcional) Fija cada proceso a un núcleo concreto. Reduce migración y mejora localidad de caché. |
| `--map-by core` | (Opcional) Política de reparto de procesos sobre núcleos. |
| `--allow-run-as-root` | (Opcional) Permite ejecutar como root (útil en contenedores o WSL). |
| `-x VAR=valor` | (Opcional) Exporta variables de entorno a los procesos MPI. Ej: `-x OMP_NUM_THREADS=2`. |

---

## 3. Argumentos de `./vector_heat` (después del ejecutable)

El `main` espera esta firma:

```
./vector_heat <modo> <N> <N_ITER> [pMPI] [pOMP]
```

| Posición | Nombre | Significado | Ejemplo |
|---|---|---|---|
| `argv[1]` | `modo` | Versión a ejecutar: `seq`, `omp`, `mpi` o `hybrid`. | `hybrid` |
| `argv[2]` | `N` | **Número de elementos del vector 1D**. Debe ser divisible por `pMPI`. Se recomienda usar números con muchos factores (ej. `720720`). | `720720` |
| `argv[3]` | `N_ITER` | **Nº de iteraciones** temporales del stencil. | `100` |
| `argv[4]` | `pMPI` | **Nº de procesos MPI**. Solo en modos `mpi` y `hybrid`. Debe coincidir con `-np`. | `4` |
| `argv[5]` | `pOMP` | **Nº de hilos OpenMP por proceso**. Solo en modos `omp` y `hybrid`. | `2` |

### Cómo se interpreta según el modo

| Modo | Argumentos que usa | Ejemplo completo |
|---|---|---|
| `seq` | `N`, `N_ITER` | `mpirun -np 1 ./vector_heat seq 720720 100` |
| `omp` | `N`, `N_ITER`, `pOMP` | `mpirun -np 1 ./vector_heat omp 720720 100 4` |
| `mpi` | `N`, `N_ITER`, `pMPI` | `mpirun -np 4 ./vector_heat mpi 720720 100 4` |
| `hybrid` | `N`, `N_ITER`, `pMPI`, `pOMP` | `mpirun -np 4 ./vector_heat hybrid 720720 100 4 2` |

> En `seq` y `omp` el programa exige `mpirun -np 1` (solo 1 proceso MPI).  
> En `mpi` y `hybrid`, `-np` debe ser igual a `pMPI`; si no, el programa aborta con:  
> *"Ejecutar con: mpirun -np X ..."*

---

## 4. Desglose de un ejemplo concreto

```bash
mpirun --oversubscribe -np 4 ./vector_heat hybrid 720720 100 4 2
```

| Trozo | Qué hace |
|---|---|
| `mpirun` | Lanza el job MPI |
| `--oversubscribe` | Permite usar hilos SMT si `-np` > núcleos físicos (aquí `-np 4` no lo necesita, pero el script lo añade por si acaso) |
| `-np 4` | Arranca **4 procesos MPI** |
| `./vector_heat` | Ejecutable |
| `hybrid` | Modo MPI + OpenMP |
| `720720` | Vector de **720 720 elementos** (5.76 MB por vector en `double`; ~11.5 MB contando los dos buffers `v` y `v2`) |
| `100` | **100 iteraciones** del stencil |
| `4` | `pMPI = 4` → cada proceso tiene `720720 / 4 = 180 180` elementos |
| `2` | `pOMP = 2` → cada proceso usa 2 hilos OpenMP |

**Total de unidades de ejecución**: `pMPI × pOMP = 4 × 2 = 8` hilos de hardware  
(los 8 lógicos de tu Ryzen 3 3100).

### Reparto del trabajo

- **4 procesos MPI** se reparten los 720 720 elementos → **180 180 elementos por proceso** (+ 2 celdas halo: una a la izquierda y una a la derecha).
- Cada proceso, con **2 hilos OpenMP**, paralela el bucle interior `k` sobre sus 180 180 elementos mediante `#pragma omp parallel for schedule(static)`.
- Entre procesos vecinos se intercambian **halos de 1 elemento** (`double` = 8 bytes por mensaje en cada dirección) en cada iteración mediante `MPI_Sendrecv`.
- Los bordes globales (`k = 0` y `k = N - 1`) permanecen fijos y no se computan.

---

## 5. Comandos equivalentes para todos los modos

```bash
# Secuencial (1 proceso, 1 hilo)
mpirun -np 1 ./vector_heat seq 720720 100

# OpenMP (1 proceso, 4 hilos)
mpirun -np 1 ./vector_heat omp 720720 100 4

# MPI puro (4 procesos, 1 hilo cada uno)
mpirun -np 4 ./vector_heat mpi 720720 100 4

# MPI sobre SMT (8 procesos, necesita --oversubscribe)
mpirun --oversubscribe -np 8 ./vector_heat mpi 720720 100 8

# Híbrido (4 procesos × 2 hilos = 8, sin oversubscribe porque pMPI=4)
mpirun -np 4 ./vector_heat hybrid 720720 100 4 2

# Híbrido con 8 procesos × 1 hilo (necesita --oversubscribe)
mpirun --oversubscribe -np 8 ./vector_heat hybrid 720720 100 8 1
```

---

## 6. Regla de oro para `--oversubscribe`

| `-np` (procesos MPI) | ¿Necesita `--oversubscribe` en Ryzen 3 3100? |
|---|---|
| 1, 2, 3, 4 | No — cabes en los 4 núcleos físicos |
| 5, 6, 7, 8 | Sí — OpenMPI solo cuenta 4 slots físicos |
| > 8 | Sí, pero ya es sobresuscripción real (degradará) |

> **Regla mental**: `-np` cuenta **procesos MPI**, no hilos OpenMP.  
> Los hilos OpenMP no se pasan a `mpirun`, se pasan al programa como `pOMP`.

---

## 7. Resumen en una línea

> ```bash
> mpirun [opciones] -np <procesos> ./vector_heat <modo> <N> <N_ITER> [pMPI] [pOMP]
> ```
>
> - `-np` = procesos MPI lanzados (debe coincidir con `pMPI` en modos `mpi`/`hybrid`).
> - `modo` = `seq` / `omp` / `mpi` / `hybrid`.
> - `N` = nº de elementos del vector 1D.
> - `N_ITER` = nº de iteraciones.
> - `pMPI` = nº de procesos MPI.
> - `pOMP` = nº de hilos OpenMP por proceso.
> - `--oversubscribe` = permiso para usar los 8 hilos lógicos cuando `-np > 4`.

---

## 8. Recordatorio rápido: Ryzen 3 3100

| Característica | Valor |
|---|---|
| Núcleos físicos | **4** |
| Hilos lógicos (SMT) | **8** |
| `nproc` devuelve | `8` |
| Slots que ve OpenMPI por defecto | `4` |
| Máximo útil de `pMPI × pOMP` | **8** |
| Más de 8 | sobresuscripción real → degrada |

---