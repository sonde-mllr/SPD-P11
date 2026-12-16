# Práctica 11 — SPD 3º GIC (V 12:40): Ecuación del Calor con OpenMP y MPI

Este repositorio contiene el material, código fuente y documentación para el desarrollo y defensa de la práctica **P11 (V 12:40)** de Sistemas Paralelos y Distribuidos: resolución simplificada de la ecuación del calor sobre un vector 1D y una matriz cuadrada N×N, usando versiones secuencial, OpenMP, MPI y MPI+OpenMP.

---

## 1. Archivos incluidos y contenido de cada uno

| Archivo | Descripción |
|---|---|
| `10_Primer_Prompt.md` | Primer prompt enviado a la IA (DeepSeek) con los requisitos iniciales del enunciado de la práctica y las condiciones de simplificación. |
| `11_Codigo_Fuente.md` | Nota introductoria que indica dónde se encuentra el código fuente definitivo generado y optimizado. |
| `12_Instrucciones_de_Compilación.md` | Guía de compilación con `mpicc`, explicación detallada de cada flag (`-O3`, `-fopenmp`, `-fno-tree-vectorize`, `-lm`) y órdenes de compilación. |
| `13_Instrucciones_de_Ejecución.md` | Guía completa de `mpirun` y de los argumentos de los ejecutables (`modo`, `N`, `N_ITER`, `pMPI`, `pOMP`), incluyendo el uso de `--oversubscribe`. |
| `14_Extra.md` | Información sobre los scripts de comparación automática `run_cmp_vector.sh` y `run_cmp_matrix.sh`. |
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

Detalle de todos los parámetros y combinaciones en `13_Instrucciones_de_Ejecución.md`.

---

## 5. Scripts de comparación automática

Generados para ejecutar todas las variantes y comparar resultados:

```bash
./run_cmp_vector.sh >> cmp_vector_out.txt
./run_cmp_matrix.sh >> cmp_matrix_out.txt
```

Ambos scripts calculan automáticamente la mejor configuración en función de la aceleración y eficiencia obtenidas.
Pero se hicieron antes que las versiones optimizadas, lo compararemos a parte en la presentación

---

## 6. Información del procesador utilizado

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