# Práctica 11 — SPD 3º GIC (V 12:40): Ecuación del Calor con OpenMP y MPI

Este repositorio contiene el material, código fuente, scripts de automatización y documentación para el desarrollo y defensa de la práctica **P11 (V 12:40)** de Sistemas Paralelos y Distribuidos: resolución simplificada de la ecuación del calor sobre un vector 1D y una matriz cuadrada N×N.

Se incluyen versiones **secuencial**, **OpenMP**, **MPI**, **híbrida (MPI+OpenMP)** y versiones optimizadas mediante **desenrollado de bucles (unroll 2, 4 y 8)** tanto en secuencial (`seq_u2`, `seq_u4`, `seq_u8`) como en las versiones paralelas (`mpi_u4`, `hybrid_u4`).

---

## 1. Archivos incluidos y contenido de cada uno

| Archivo / Carpeta | Descripción |
|---|---|
| `10_Primer_Prompt.md` | Primer prompt enviado a la IA (DeepSeek) con los requisitos iniciales de la práctica y las condiciones de simplificación. |
| `11_Codigo_Fuente.md` | Documentación del código fuente definitivo generado y optimizado. |
| `12_Instrucciones_de_Compilación.md` | Guía de compilación con `mpicc`, explicación detallada de cada flag (`-O3`, `-fopenmp`, `-fno-tree-vectorize`, `-lm`) y órdenes de compilación. |
| `13_Instrucciones_de_Ejecución_Matrix.md` | Guía de ejecución de `matrix_heat`: parámetros de `mpirun`, argumentos (`modo`, `N`, `N_ITER`, `pMPI`, `pOMP`), uso de `--oversubscribe`, tamaños recomendados y reglas del Ryzen 3 3100. |
| `14_Instrucciones_de_Ejecución_Vector.md` | Guía de ejecución de `vector_heat`: parámetros de `mpirun`, argumentos, particularidades del vector 1D, halos de 1 celda y ejemplos con `N=720720`. |
| `15_Extra.md` | Información sobre los 7 scripts de barrido, el uso de `BASELINE_SEQ` para baseline consistente y el flujo de comparación de optimizaciones. |
| `Codigo-Fuente/00_vector_heat.c` | Código C completo de la ecuación del calor sobre vector 1D: secuencial, desenrollados, OpenMP, MPI, híbrido y optimizaciones `mpi_u4` / `hybrid_u4`. |
| `Codigo-Fuente/01_matrix_heat.c` | Código C completo de la ecuación del calor sobre matriz N×N: secuencial, desenrollados, OpenMP, MPI, híbrido y optimizaciones `mpi_u4` / `hybrid_u4`. |
| `Ejecutables/vector_heat`, `Ejecutables/matrix_heat` | Binarios compilados listos para ejecutar. |
| `Resultados/` | Salidas `.txt` de los barridos, `baseline.txt` y subcarpetas `opt/` y `multi/`. |
| `run_all.sh` | Script maestro: mide el baseline canónico una vez por programa y ejecuta todos los barridos principales con un baseline consistente. |
| `run_multi.sh` | Barrido multi-tamaño (4 tamaños por programa, cubriendo L2/L3/DRAM) para versiones regular y unroll. |
| `run_cmp_vector.sh` | Barrido regular (`seq`, `omp`, `mpi`, `hybrid`) para `vector_heat`. |
| `run_cmp_matrix.sh` | Barrido regular (`seq`, `omp`, `mpi`, `hybrid`) para `matrix_heat` (valida divisibilidad de `N` por 1, 2, 4, 8). |
| `run_cmp_opt_unroll.sh` | Comparativa `seq` vs `seq_u2`, `seq_u4`, `seq_u8` (desenrollado secuencial). |
| `run_cmp_opt_mpi_vector.sh` | Comparativa `mpi`/`hybrid` base vs `mpi_u4`/`hybrid_u4` en `vector_heat`. |
| `run_cmp_opt_mpi_matrix.sh` | Comparativa `mpi`/`hybrid` base vs `mpi_u4`/`hybrid_u4` en `matrix_heat`. |

---

## 2. Resumen de la aplicación y modos disponibles

- **Vector (`00_vector_heat.c`)**: stencil 1D `0.5*v[k] + 0.25*v[k+1] + 0.25*v[k-1]` durante `N_ITER` iteraciones, con bordes fijos.
- **Matriz (`01_matrix_heat.c`)**: stencil 2D `0.2*(m[i][j] + m[i-1][j] + m[i+1][j] + m[i][j-1] + m[i][j+1])` sobre matriz `N×N` durante `N_ITER` iteraciones, con bordes fijos.
- **Tipos**: `double` por defecto (`typedef double TypeVector`; adaptable a `int32`).
- **Modos disponibles**:
  - Base: `seq`, `omp`, `mpi`, `hybrid`.
  - Desenrollado secuencial: `seq_u2`, `seq_u4`, `seq_u8`.
  - Desenrollado paralelo x4: `mpi_u4`, `hybrid_u4`.
- **Validación**: error relativo máximo `< 1e-4` frente a la versión secuencial (se imprime `*** ERROR EN RESULTADOS ***` si se supera).
- **Métricas**: `NUM_REPET=20` repeticiones por configuración (se toma el tiempo mínimo), `Speedup = t_sec / t_par`, `Eficiencia = Speedup / (pMPI * pOMP)`.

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

# Desenrollado secuencial
mpirun -np 1 ./Ejecutables/vector_heat seq_u4 720720 100
mpirun -np 1 ./Ejecutables/matrix_heat seq_u4 1000 50

# OpenMP
mpirun -np 1 ./Ejecutables/vector_heat omp 720720 100 4

# MPI base y optimizado (unroll4)
mpirun -np 4 ./Ejecutables/vector_heat mpi    720720 100 4
mpirun -np 4 ./Ejecutables/vector_heat mpi_u4 720720 100 4

# Híbrido (con --oversubscribe si pMPI > 4 núcleos físicos)
mpirun --oversubscribe -np 8 ./Ejecutables/vector_heat hybrid    720720 100 8 1
mpirun --oversubscribe -np 8 ./Ejecutables/vector_heat hybrid_u4 720720 100 8 1
```

Detalle completo en:
- `13_Instrucciones_de_Ejecución_Matrix.md` → guía específica de `matrix_heat`.
- `14_Instrucciones_de_Ejecución_Vector.md` → guía específica de `vector_heat`.

---

## 5. Scripts de automatización y baseline consistente (`15_Extra.md`)

Para que todos los barridos sean comparables entre sí, los scripts usan la variable de entorno **`BASELINE_SEQ`**, que fija un único tiempo secuencial canónico por programa. El script maestro mide una vez el baseline de vector (`0.073587 s` para `N=720720, IT=100`) y de matriz (`0.058613 s` para `N=1000, IT=50`), los guarda en `Resultados/baseline.txt` y los pasa a todos los scripts.

```bash
# 1) Barrido completo con baseline consistente
./run_all.sh

# 2) Comparativa de optimizaciones MPI/Híbrido con unroll4
BASELINE_SEQ=0.073587 ./run_cmp_opt_mpi_vector.sh ./Ejecutables/vector_heat 720720 100 \
    | tee ./Resultados/opt/cmp_opt_mpi_vector.txt

BASELINE_SEQ=0.058613 ./run_cmp_opt_mpi_matrix.sh ./Ejecutables/matrix_heat 1000 50 \
    | tee ./Resultados/opt/cmp_opt_mpi_matrix.txt

# 3) Barrido multi-tamaño (L2 / L3 / DRAM)
./run_multi.sh          # vector + matrix
./run_multi.sh vector   # solo vector
./run_multi.sh matrix   # solo matrix
```

Características de los scripts:
- Colores ANSI solo si stdout es un terminal (`[ -t 1 ]`), evitando caracteres extra al redirigir con `| tee` o `>>`.
- `--oversubscribe` automático cuando `pMPI > 4`.
- Recalculan `Speedup` y `Eficiencia` contra `BASELINE_SEQ` (no contra el `seq` interno de cada ejecución).

---

## 6. Resultados destacados

| Programa (`N`, `IT`) | Mejor regular (Speedup) | Mejor desenrollado secuencial | Mejor optimización paralela (`_u4`) |
|---|---|---|---|
| **Vector** (`720720`, `100`) | `mpi 8×1`: **5.27×** (`0.013969 s`) | `seq_u4`: **+3.40 %** (`0.071082 s`) | `mpi_u4` / `hybrid_u4` sobre SMT |
| **Matriz** (`1000`, `50`) | `mpi 8×1`: **3.34×** (`0.017574 s`) | `seq_u4`: **+0.76 %** (`0.058165 s`) | `hybrid 8×1 u4`: **3.25×** (+22.43 %), `hybrid 2×2 u4`: **+42.81 %** (Ef. 0.792) |

**Cuello de botella**: el problema es **memory-bound**. La intensidad aritmética (0.10–0.16 FLOP/B) está muy por debajo del punto de equilibrio del Ryzen 3 3100 (~0.75 FLOP/B). La comunicación MPI supone solo ~1–3 % del tiempo; las ganancias al pasar de 4 a 8 unidades de ejecución provienen del **paralelismo de memoria (MLP)** que aporta SMT, no del cómputo. En matriz, `mpi_u4` empeora (-29.26 % en 8×1) por presión de registros XMM en el stencil 2D, mientras que `hybrid_u4` mejora gracias al reparto OpenMP.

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
- **Caché L2 por núcleo**: 512 KB; **L3 total**: 16 MB. Los tamaños de prueba (`N=32000..2000000` en vector; `256..2000` en matriz) se eligen para observar el efecto de la jerarquía de memoria (cerca de L2/L3/DRAM).
