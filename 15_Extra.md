# Información Extra — Scripts de barrido y comparación

En el proyecto se incluyen **tres scripts de bash** que automatizan la ejecución de todas las configuraciones y comparan los resultados obtenidos. Los dos primeros barrren las versiones originales (secuencial, OpenMP, MPI e híbrido) y el tercero compara las versiones optimizadas con **desenrollado** (`seq_u2`, `seq_u4`, `seq_u8`).

Todos los scripts:

- Aceptan como argumentos el ejecutable, `N` y `N_ITER`.
- Imprimen colores en terminal, pero los **desactivan automáticamente si stdout no es un TTY** (para que al redirigir con `tee` o `>>` no aparezcan caracteres ANSI en el fichero).
- Calculan **Speedup** y **Eficiencia** usando como baseline un `seq` canónico medido una sola vez.
- Al final indican la **mejor configuración** según el criterio de cada script.

---

## 1. Resumen de los tres scripts

| Script | Qué hace | Cuándo usarlo |
|---|---|---|
| `run_cmp_vector.sh` | Barrido completo de `seq`, `omp`, `mpi`, `hybrid` para `vector_heat`. Calcula Speedup y Eficiencia frente al secuencial. | Versión **original** del vector (sin desenrollar). |
| `run_cmp_matrix.sh` | Igual que el anterior, pero para `matrix_heat`. Valida además que `N` sea divisible por 1, 2, 4 y 8. | Versión **original** de la matriz (sin desenrollar). |
| `run_cmp_opt_unroll.sh` | Compara `seq` (baseline) con `seq_u2`, `seq_u4` y `seq_u8`. | Versiones **optimizadas con desenrollado** (vector o matriz, se pasa el ejecutable como argumento). |

---

## 2. Requisitos previos

Antes de ejecutar los scripts asegúrate de:

1. **Binarios compilados y accesibles**:
   ```bash
   ls -l ./Ejecutables/vector_heat ./Ejecutables/matrix_heat
   ```
   Deben existir y tener permiso de ejecución. Si no, compílalos según `12_Instrucciones_de_Compilación.md`.

2. **Directorio de resultados** (opcional, recomendado):
   ```bash
   mkdir -p ./Resultados
   ```

3. **Permisos de ejecución** en los scripts:
   ```bash
   chmod +x run_cmp_vector.sh run_cmp_matrix.sh run_cmp_opt_unroll.sh
   ```

4. **Modo de energía en máximo rendimiento** para medidas fiables:
   ```bash
   powerprofilesctl set performance
   ```

---

## 3. `run_cmp_vector.sh` — Barrido completo de `vector_heat`

### 3.1 Qué hace

1. Mide el **baseline secuencial** (`mpirun -np 1 ./vector_heat seq N N_ITER`) y guarda su tiempo como `t_seq`.
2. Barre **OpenMP** con `pOMP ∈ {1, 2, 4, 8}`.
3. Barre **MPI** con `pMPI ∈ {1, 2, 4, 8}` (con `--oversubscribe` automático si `pMPI > 4`).
4. Barre **híbrido** con las 10 combinaciones: `(1,1), (2,1), (4,1), (1,2), (2,2), (1,4), (8,1), (4,2), (2,4), (1,8)`.
5. Imprime una tabla detallada por modo, la **mejor config por modo** y la **mejor global** (mayor Speedup).
6. Al final muestra el comando exacto para reproducir la ganadora.

### 3.2 Sintaxis

```bash
./run_cmp_vector.sh [PROG] [N] [N_ITER]
```

| Argumento | Por defecto | Significado |
|---|---|---|
| `PROG` | `./Ejecutables/vector_heat` | Ruta al ejecutable de vector |
| `N` | `720720` | Número de elementos del vector |
| `N_ITER` | `100` | Número de iteraciones |

### 3.3 Uso típico

```bash
# Guardar la salida en un fichero (recomendado para la presentación)
./run_cmp_vector.sh ./Ejecutables/vector_heat 720720 100 \
    | tee ./Resultados/cmp_vector.txt

# Otros tamaños para ver el efecto de la caché
./run_cmp_vector.sh ./Ejecutables/vector_heat 32000  500 | tee ./Resultados/cmp_vector_32k.txt
./run_cmp_vector.sh ./Ejecutables/vector_heat 128000 200 | tee ./Resultados/cmp_vector_128k.txt
./run_cmp_vector.sh ./Ejecutables/vector_heat 2000000 50 | tee ./Resultados/cmp_vector_2M.txt
```

### 3.4 Salida esperada (fragmento)

```
============================================================
 6) MEJOR CONFIGURACIÓN POR MODO
============================================================
OPENMP     pMPI=1  pOMP=4  Total=4  Speedup=2.10  Eficiencia=0.52
MPI        pMPI=8  pOMP=1  Total=8  Speedup=2.95  Eficiencia=0.37
HYBRID     pMPI=8  pOMP=1  Total=8  Speedup=2.90  Eficiencia=0.36

============================================================
 7) MEJOR GLOBAL (mayor Speedup)
============================================================
Modo    : mpi
pMPI    : 8   pOMP: 1   Total: 8
t_par   : 0.029352 s
Speedup : 2.953000
Efic.   : 0.369125

Comando para reproducirlo:
  mpirun --oversubscribe -np 8 ./Ejecutables/vector_heat mpi 720720 100 8
```

### 3.5 Observaciones

- `N=720720` es el valor recomendado por el enunciado (muchos factores: 2⁴·3²·5·7·11·13), lo que permite usar cualquier `pMPI` de la lista sin que aborte por divisibilidad.
- Si quieres ver el efecto de la caché, usa varios `N` (32k, 128k, 720k, 2M) como en el ejemplo.
- Los caracteres de color **no** se escriben en el fichero si rediriges con `| tee` o `>>` (el script detecta TTY con `[ -t 1 ]`).

---

## 4. `run_cmp_matrix.sh` — Barrido completo de `matrix_heat`

### 4.1 Qué hace

Idéntico a `run_cmp_vector.sh`, pero adaptado a matriz:

- **Valida** al inicio que `N` sea divisible por 1, 2, 4 y 8 (necesario para los `pMPI` que se prueban). Si no, aborta con un mensaje claro.
- El significado de `N` es la **dimensión** de la matriz `N×N`, no el número de elementos.
- Usa el baseline `mpirun -np 1 ./matrix_heat seq N N_ITER`.

### 4.2 Sintaxis

```bash
./run_cmp_matrix.sh [PROG] [N] [N_ITER]
```

| Argumento | Por defecto | Significado |
|---|---|---|
| `PROG` | `./Ejecutables/matrix_heat` | Ruta al ejecutable de matriz |
| `N` | `1000` | Dimensión N×N (debe ser divisible por 1, 2, 4, 8) |
| `N_ITER` | `50` | Número de iteraciones |

### 4.3 Uso típico

```bash
# Guardar salida
./run_cmp_matrix.sh ./Ejecutables/matrix_heat 1000 50 \
    | tee ./Resultados/cmp_matrix.txt

# Otros tamaños
./run_cmp_matrix.sh ./Ejecutables/matrix_heat 512  100 | tee ./Resultados/cmp_matrix_512.txt
./run_cmp_matrix.sh ./Ejecutables/matrix_heat 2000 30  | tee ./Resultados/cmp_matrix_2000.txt
```

### 4.4 Valores recomendados de `N` para `matrix_heat` (Ryzen 3 3100, `double`)

| `N` | Elementos | Bytes (2 matrices) | Régimen de caché |
|---:|---:|---:|---|
| 256 | 65 536 | 1 MB | L2/L3 |
| 512 | 262 144 | 4 MB | L3 |
| **1000** | 1 000 000 | **16 MB** | **Límite de L3** |
| 2000 | 4 000 000 | 64 MB | DRAM |

**No uses `N=720720`** en matriz: son `720720² = 5.19·10¹¹` elementos ≈ **4.16 TB de RAM**, lo que provoca un `segmentation fault` al fallar `malloc`.

### 4.5 Observaciones

- La validación de divisibilidad (`N % 1`, `% 2`, `% 4`, `% 8`) se hace antes de lanzar nada, para evitar ejecuciones que abortarían en el programa.
- `1000 = 2³·5³` es divisible por 1, 2, 4, 5, 8, 10, 20, … Cubre de sobra los `pMPI` usados.
- Igual que en el script de vector, los colores no se escriben al redirigir.

---

## 5. `run_cmp_opt_unroll.sh` — Comparación de desenrollado

### 5.1 Qué hace

1. Mide el **baseline secuencial** (`seq`, sin desenrollar) → `t_base`.
2. Ejecuta los tres modos optimizados con desenrollado: `seq_u2`, `seq_u4`, `seq_u8`.
3. Imprime una tabla comparativa con:
   - `t_base(s)` y `t_modo(s)`
   - `Speedup` frente a `seq`
   - `Ahorro (%)` = `(1 − t_modo / t_base) × 100`
   - `Error relativo máximo` (debe ser 0 o < 1e-4)
4. Al final indica la **mejor variante de desenrollado** y el comando para reproducirla.

> Este script sirve tanto para `vector_heat` como para `matrix_heat`: se diferencia por el ejecutable que se le pasa.

### 5.2 Sintaxis

```bash
./run_cmp_opt_unroll.sh [PROG] [N] [N_ITER]
```

| Argumento | Por defecto | Significado |
|---|---|---|
| `PROG` | `./Ejecutables/vector_heat` | Ruta al ejecutable (vector o matriz) |
| `N` | `720720` | Elementos (vector) o dimensión N×N (matriz) |
| `N_ITER` | `100` | Número de iteraciones |

### 5.3 Uso típico

```bash
# Vector (elementos)
./run_cmp_opt_unroll.sh ./Ejecutables/vector_heat 720720 100 \
    | tee ./Resultados/cmp_opt_unroll_vector.txt

# Matriz (dimensión N×N — recuerda que aquí N no puede ser 720720)
./run_cmp_opt_unroll.sh ./Ejecutables/matrix_heat 1000 50 \
    | tee ./Resultados/cmp_opt_unroll_matrix.txt
```

### 5.4 Salida esperada (fragmento)

```
============================================================
 COMPARACIÓN DE DESENROLLADO (N=720720, N_ITER=100)
============================================================

Modo       t_base(s)      t_modo(s)      Speedup      Ahorro(%)    Error
----       --------       --------       -------      ---------    -----
seq        0.086652       0.086652       1.000000     0.00         0.000000e+00
seq_u4     0.086652       0.070102       1.236000     19.10        0.000000e+00
seq_u8     0.086652       0.071234       1.216000     17.80        0.000000e+00
seq_u2     0.086652       0.074567       1.162000     13.94        0.000000e+00

============================================================
 MEJOR DESENROLLADO
============================================================
Modo            : seq_u4
t_base          : 0.086652 s
t_modo          : 0.070102 s
Speedup vs seq  : 1.236000
Ahorro          : 19.10%
Error relativo  : 0.000000e+00

Comando para reproducir la ganadora:
  mpirun -np 1 ./Ejecutables/vector_heat seq_u4 720720 100
```

### 5.5 Observaciones

- El script **no recompila**: asume que el ejecutable ya contiene los modos `seq_u2`, `seq_u4` y `seq_u8`. Si no los tienes, compila primero según `12_Instrucciones_de_Compilación.md`.
- En matriz, el ahorro esperado con `seq_u4` suele ser mayor que en vector, porque el stencil 2D tiene más lecturas por elemento (5 en lugar de 3).
- Si `seq_u8` sale **peor** que `seq_u4`, es señal de **spill de registros XMM**. Puedes confirmarlo con:
  ```bash
  mpicc -O3 -fopenmp -fno-tree-vectorize -S ./Codigo-Fuente/00_vector_heat.c -o vector.s
  grep -c 'movsd.*(%rsp)' vector.s
  ```
  (más escrituras a `(%rsp)` = más spills).

---

## 6. Tabla rápida de comandos

| Objetivo | Comando |
|---|---|
| Barrido completo vector | `./run_cmp_vector.sh ./Ejecutables/vector_heat 720720 100 \| tee ./Resultados/cmp_vector.txt` |
| Barrido completo matriz | `./run_cmp_matrix.sh ./Ejecutables/matrix_heat 1000 50 \| tee ./Resultados/cmp_matrix.txt` |
| Desenrollado vector | `./run_cmp_opt_unroll.sh ./Ejecutables/vector_heat 720720 100 \| tee ./Resultados/cmp_opt_unroll_vector.txt` |
| Desenrollado matriz | `./run_cmp_opt_unroll.sh ./Ejecutables/matrix_heat 1000 50 \| tee ./Resultados/cmp_opt_unroll_matrix.txt` |

---

## 7. Notas comunes

- **Redirección**: usar `| tee` (para ver en pantalla y guardar) o `>>` (para añadir). Los scripts desactivan los colores cuando stdout no es terminal, así que el fichero queda limpio, sin caracteres ANSI.
- **`N` en vector vs matriz**:
  - Vector: `N` = número de elementos.
  - Matriz: `N` = dimensión N×N (elementos = N²).
- **Divisibilidad**: `N` debe ser divisible por cada `pMPI` que se pruebe. `720720` (vector) y `1000` (matriz) cumplen de sobra.
- **`--oversubscribe`**: lo añaden automáticamente los scripts cuando `pMPI > 4` (núcleos físicos del Ryzen 3 3100).
- **Ficheros temporales**: los scripts crean ficheros en `/tmp` con `mktemp` y los borran al salir (`trap`). No dejan residuos.
- **`Resultados/`**: directorio recomendado para guardar las salidas. No lo crean los scripts; créalo tú antes con `mkdir -p ./Resultados`.