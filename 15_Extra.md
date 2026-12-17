# Información Extra — Scripts de barrido

En el proyecto hay **cinco scripts** de bash para automatizar la ejecución y comparación de resultados:

| Script | Qué hace |
|---|---|
| `run_all.sh` | **Master** — ejecuta los 3 scripts con valores por defecto y **un baseline consistente** para todos. |
| `run_multi.sh` | **Multi-tamaño** — barre 4 tamaños por programa (vector y matrix) con baseline consistente por tamaño. |
| `run_cmp_vector.sh` | Barrido regular (`seq`, `omp`, `mpi`, `hybrid`) para `vector_heat`. |
| `run_cmp_matrix.sh` | Barrido regular (`seq`, `omp`, `mpi`, `hybrid`) para `matrix_heat`. |
| `run_cmp_opt_unroll.sh` | Compara `seq` vs `seq_u2`, `seq_u4`, `seq_u8` (desenrollado). Sirve para vector y matrix. |

Todos los scripts:

- Detectan si stdout es un TTY (`[ -t 1 ]`) y solo emiten colores ANSI en terminal. Al redirigir a fichero con `| tee` o `>>`, la salida es texto plano (sin `^[[0;32m` ni similares).
- Aceptan la variable de entorno **`BASELINE_SEQ`** para usar un baseline externo. Si no está definida, miden su propio baseline.
- Calculan `Speedup` y `Eficiencia` contra el baseline canónico (no contra el `seq` interno del programa), garantizando comparabilidad entre configuraciones.
- Añaden `--oversubscribe` automáticamente cuando `pMPI > 4` (núcleos físicos del Ryzen 3 3100).

---

## 1. Script master: `run_all.sh`

Ejecuta los 3 scripts con los valores por defecto y **un único baseline** por programa. Mide `seq` una vez para vector (`N=720720, IT=100`) y otra para matrix (`N=1000, IT=50`), y pasa ese valor a todos los barridos vía `BASELINE_SEQ`.

### Uso

```bash
./run_all.sh
```

### Salida

- `./Resultados/baseline.txt` — los dos baselines canónicos.
- `./Resultados/cmp_vector_out.txt`
- `./Resultados/cmp_matrix_out.txt`
- `./Resultados/cmp_opt_unroll_vector.txt`
- `./Resultados/cmp_opt_unroll_matrix.txt`

### Verificación

Los ficheros `cmp_vector_out.txt` y `cmp_opt_unroll_vector.txt` deben reportar el **mismo** `t_seq (baseline)`. Ídem para matrix. Se puede comprobar con:

```bash
grep "t_seq (baseline)" ./Resultados/cmp_*.txt
```

---

## 2. Script multi-tamaño: `run_multi.sh`

Ejecuta los barridos regular + unroll para **4 tamaños** por programa. Para cada `(N, IT)` mide el baseline una vez y lo usa en ambos barridos (regular y unroll). Garantiza comparabilidad entre `seq/omp/mpi/hybrid` y `seq_u2/u4/u8` **dentro de cada tamaño**.

### Tamaños elegidos (cubren L2 / L3 / DRAM del Ryzen 3 3100)

| Programa | `N` | `N_ITER` | Working set (2 buffers, `double`) | Régimen de caché |
|---|---:|---:|---:|---|
| Vector | 32 000 | 200 | 512 KB | L2 |
| Vector | 128 000 | 100 | 2 MB | L2 miss → L3 |
| Vector | 720 720 | 100 | 11.5 MB | L3 |
| Vector | 2 000 000 | 50 | 32 MB | DRAM |
| Matrix | 256 | 100 | 1 MB | L2/L3 |
| Matrix | 512 | 100 | 4 MB | L3 |
| Matrix | 1000 | 50 | 16 MB | Límite L3 |
| Matrix | 2000 | 30 | 64 MB | DRAM |

### Uso

```bash
./run_multi.sh            # all: vector + matrix
./run_multi.sh vector     # solo vector
./run_multi.sh matrix     # solo matrix
```

### Salida

- `./Resultados/multi/<tag>_<N>_regular.txt` — barrido regular de ese tamaño.
- `./Resultados/multi/<tag>_<N>_unroll.txt` — barrido desenrollado de ese tamaño.
- Al final imprime una **tabla resumen** con el mejor Speedup de cada barrido por tamaño.

---

## 3. Ejemplos de uso

```bash
# 1) Master: valores default con baseline consistente
./run_all.sh

# 2) Multi-tamaño: vector y matrix
./run_multi.sh

# 3) Solo un tamaño concreto (llamando directamente a los scripts)
BASELINE_SEQ=0.086178 ./run_cmp_vector.sh ./Ejecutables/vector_heat 720720 100 \
    | tee ./Resultados/cmp_vector_manual.txt

# 4) Comprobar que el baseline es consistente
grep "t_seq (baseline)" ./Resultados/cmp_*.txt
```

---

## 4. Notas sobre el baseline

- **¿Por qué es importante?** Antes, cada script medía su propio `seq` al arrancar; dos ejecuciones del mismo script podían diferir en 2–4 % (frecuencia dinámica, ruido del sistema). Eso hacía que Speedups de distintos ficheros **no se pudieran comparar**.
- **Cómo se garantiza ahora:** `run_all.sh` (o `run_multi.sh`) mide `seq` **una vez** y lo pasa vía `BASELINE_SEQ` a los barridos. Todos los Speedup se calculan contra ese valor canónico.
- **Si ejecutas un script suelto sin `BASELINE_SEQ`:** funciona igual que antes, mide su propio baseline. Útil para pruebas rápidas, pero los resultados no serán comparables con los del `run_all.sh`.
- **Los scripts ya no leen el `Speedup:` que imprime el programa** (que usa el `seq` interno de la propia ejecución). Recalculan `Speedup = BASELINE / t_par` externamente. Es lo correcto para comparar códigos.

---

## 5. Pasos para dejar todo funcionando

```bash
# 1) Aplicar los 3 cambios de BASELINE_SEQ en los 3 scripts existentes
#    (sección "1) SECUENCIAL" / "1) Baseline secuencial")

# 2) Crear run_all.sh y run_multi.sh
nano run_all.sh
nano run_multi.sh
chmod +x run_all.sh run_multi.sh

# 3) Actualizar 15_Extra.md
nano 15_Extra.md

# 4) Re-ejecutar todo
./run_all.sh
./run_multi.sh

# 5) Verificar consistencia de baseline
grep "t_seq (baseline)" ./Resultados/cmp_*.txt
# Los dos de vector deben coincidir; los dos de matrix deben coincidir
```

Con esto, todos los Speedups son comparables: la comparación regular vs unroll (a igualdad de baseline) te dirá **cuánto aporta realmente el desenrollado** sobre la mejor config paralela, sin que la varianza del `seq` contamine el resultado.