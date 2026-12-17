# Práctica 11 — SPD 3º GIC (V 12:40): Ecuación del Calor con OpenMP y MPI

Este repositorio contiene el material, código fuente y documentación para el desarrollo y defensa de la práctica **P11 (V 12:40)** de Sistemas Paralelos y Distribuidos: resolución simplificada de la ecuación del calor sobre un vector 1D y una matriz cuadrada N×N, usando versiones secuencial, OpenMP, MPI y MPI+OpenMP.

---

## 1. Archivos incluidos y contenido de cada uno

| Archivo | Descripción |
|---|---|
| `10_Primer_Prompt.md` | Primer prompt enviado a la IA (DeepSeek) con los requisitos iniciales del enunciado de la práctica y las condiciones de simplificación. |
| `11_Codigo_Fuente.md` | Nota introductoria que indica dónde se encuentra el código fuente definitivo generado y optimizado. |
| `12_Instrucciones_de_Compilación.md` | Guía de compilación con `mpicc`, explicación detallada de cada flag (`-O3`, `-fopenmp`, `-fno-tree-vectorize`, `-lm`) y órdenes de compilación. |
| `13_Instrucciones_de_Ejecución.md` | **Guía de ejecución (parte 1):** parámetros de `mpirun`, argumentos de `matrix_heat` y `vector_heat` (`modo`, `N`, `N_ITER`, `pMPI`, `pOMP`), uso de `--oversubscribe` y reglas del Ryzen 3 3100. Incluye además la guía específica para `matrix_heat`. |
| `13_Instrucciones_de_Ejecución_Vector.md` | **Guía de ejecución (parte 2):** equivalente a la anterior pero centrada en `vector_heat` (vector 1D de `N` elementos, halos de 1 celda, ejemplos con `720720`). |
| `14_Extra.md` | **Extra:** información sobre los scripts de comparación automática `run_cmp_vector.sh` y `run_cmp_matrix.sh`. |
| `Codigo-Fuente/00_vector_heat.c` | Código C completo de la ecuación del calor sobre vector 1D: secuencial, OpenMP, MPI y híbrido. |
| `Codigo-Fuente/01_matrix_heat.c` | Código C completo de la ecuación del calor sobre matriz N×N: secuencial, OpenMP, MPI y híbrido. |
| `Ejecutables/vector_heat`, `Ejecutables/matrix_heat` | Binarios compilados listos para ejecutar. |
| `run_cmp_vector.sh`, `run_cmp_matrix.sh` | Scripts automatizados para barrer configuraciones, medir tiempos, comprobar errores y calcular Speedup/Eficiencia. |

---

## 2. Resumen de la aplicación

- **Vector (`00_vector_heat.c`)**: media ponderada `0.5*v[k] + 0.25*v[k+1] + 0.25*v[k-1]` durante `N_ITER` iteraciones, con bordes fijos.
- **Matriz (`01_matrix_heat.c`)**: media de 5 puntos `0.2*(m[i][j] + m[i-1][j] + m[i+1][j] + m[i][j-1] + m[i][j+1])` sobre matriz `N×N` durante `N_ITER` iteraciones, con bordes fijos.
- **Tipos probados**: `double` (por defecto en `typedef double TypeVector`; adaptable a `int32`).
- **Modos**: `seq`, `omp`, `mpi`, `hybrid`.
- **Validación**: error relativo máximo `< 1e-4` frente a la versión secuencial.
- **Métricas**: repetición `NUM_REPET=5`, mínimo de tiempos, `Speedup = t_sec / t_par`, `Eficiencia = Speedup / (pMPI * pOMP)`.

---

## 3. Compilación rápida

```bash
# Vector
mpicc -O3 -fopenmp -fno-tree-vectorize ./Codigo-Fuente/00_vector_heat.c -o ./Ejecutables/vector_heat -lm

# Matriz
mpicc -O3 -fopenmp -fno-tree-vectorize ./Codigo-Fuente/01_matrix_heat.c -o ./Ejecutables/matrix_heat -lm
```

Detalle de parámetros en `12_Instrucciones_de_Compilación.md`.

---

## 4. Ejecución rápida

```bash
# Secuencial
mpirun -np 1 ./Ejecutables/vector_heat seq 720720 100
mpirun -np 1 ./Ejecutables/matrix_heat seq 1000 50

# OpenMP
mpirun -np 1 ./Ejecutables/vector_heat omp 720720 100 4

# MPI
mpirun -np 4 ./Ejecutables/vector_heat mpi 720720 100 4

# Híbrido (con --oversubscribe si -np > 4 núcleos físicos)
mpirun --oversubscribe -np 8 ./Ejecutables/vector_heat hybrid 720720 100 8 1
```

Detalle completo en:
- `13_Instrucciones_de_Ejecución.md` → parámetros generales de `mpirun` y guía de `matrix_heat`.
- `13_Instrucciones_de_Ejecución_Vector.md` → guía específica de `vector_heat`.

---

## 5. Scripts de comparación automática (`14_Extra.md`)

Generados para ejecutar todas las variantes y comparar resultados:

```bash
./run_cmp_vector.sh >> cmp_vector_out.txt
./run_cmp_matrix.sh >> cmp_matrix_out.txt
```

Ambos scripts calculan automáticamente la mejor configuración en función de la aceleración y eficiencia obtenidas.

> **Nota:** estos scripts se hicieron **antes** de las versiones optimizadas. Se compararán aparte en la presentación (versión original vs. versión optimizada).

---

## 6. Guías de ejecución en detalle (`13_...`)

### 6.1 `13_Instrucciones_de_Ejecución.md`
Cubre:
- Estructura general del comando `mpirun`.
- Opciones de `mpirun` (`-np`, `--oversubscribe`, `--bind-to`, `--map-by`, etc.).
- Argumentos de `matrix_heat` (`modo`, `N`, `N_ITER`, `pMPI`, `pOMP`).
- Ejemplos completos para todos los modos (`seq`, `omp`, `mpi`, `hybrid`).
- Regla de oro para `--oversubscribe` en el Ryzen 3 3100.

### 6.2 `13_Instrucciones_de_Ejecución_Vector.md`
Cubre:
- Los mismos parámetros, pero con `vector_heat`.
- Particularidades del vector 1D: `N` = nº de elementos, divisibilidad por `pMPI`, halos de 1 celda.
- Ejemplos con `N = 720720` (número con muchos factores, recomendado por el enunciado).
- Reparto de trabajo y comunicación de halos en MPI.

---

## 7. Información del procesador utilizado

Datos obtenidos mediante CPU-Z:

| Característica | Valor |
|---|---|
| **Procesador** | AMD Ryzen 3 3100 4-Core Processor |
| **Nombre en clave** | Matisse |
| **TDP máximo** | 65.0 W |
| **Encapsulado** | Socket AM4 (1331) |
| **Tecnología** | 7 nm |
| **Voltaje núcleo** | 1.140 V |
| **Familia / Modelo / Stepping** | F / 1 / 0 |
| **Ext. Family / Ext. Model / Revision** | 17 / 71 / MTS-B0 |
| **Instrucciones** | MMX(+), SSE(1,2,3,4,1,4,2,4A), SSSE3, x86-64, AES, AVX, AVX2, FMA3, SHA |
| **Velocidad de reloj** | 3892.52 MHz |
| **Multiplicador** | x39.0 (5.5 – 39.0) |
| **Bus Speed** | 99.81 MHz |
| **Núcleos físicos** | 4 |
| **Hilos lógicos (SMT)** | 8 |
| **Caché L1 Data** | 4 × 32 KB (8-way) |
| **Caché L1 Instrucciones** | 4 × 32 KB (8-way) |
| **Caché L2** | 4 × 512 KB (8-way) |
| **Caché L3** | 2 × 8 MB (16-way) — 16 MB totales |

### Implicaciones para la paralelización

- **Núcleos físicos**: 4 → máximo de procesos/hilos sin SMT.
- **Hilos lógicos**: 8 → máximo útil de paralelismo simultáneo (`pMPI × pOMP ≤ 8`).
- **OpenMPI por defecto detecta 4 slots**; para `-np > 4` se usa `--oversubscribe`, que en este caso activa los hilos SMT reales del procesador (no sobresuscripción real).
- **Caché L2 por núcleo**: 512 KB; **L3 total**: 16 MB. Los tamaños de prueba se eligen para observar el efecto de la jerarquía de memoria (cerca de L2/L3).