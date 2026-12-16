# Compilación de `vector_heat` y `matrix_heat` — Guía de parámetros

> Práctica **SPD P11 — V 12:40**  
> Compilador: `mpicc` (OpenMPI) con OpenMP y sin vectorización automática

---

## 1. Comandos de compilación

```bash
# Vector
mpicc -O3 -fopenmp -fno-tree-vectorize vector_heat.c -o vector_heat -lm

# Matriz
mpicc -O3 -fopenmp -fno-tree-vectorize matrix_heat.c -o matrix_heat -lm
```

---

## 2. Explicación de cada parámetro

| Parámetro | Qué hace |
|---|---|
| `mpicc` | Compilador envoltorio de OpenMPI. Llama a `gcc` añadiendo los `-I` y `-L` de MPI y enlazando `libmpi`. Es el que debes usar porque tus programas incluyen `<mpi.h>` y llaman a `MPI_Init`, `MPI_Scatter`, etc. |
| `-O3` | Nivel de optimización **alto**. Activa optimizaciones agresivas: inline de funciones, desenrollado de bucles, reordenación de instrucciones, eliminación de código muerto. Es el nivel que exige la práctica para medir rendimiento realista. |
| `-fopenmp` | Activa **OpenMP**. Habilita las directivas `#pragma omp ...` y enlaza con `libgomp`. Sin este flag, los `#pragma omp` se ignoran y el programa compila pero corre secuencial. |
| `-fno-tree-vectorize` | **Desactiva** la vectorización automática de bucles que hace GCC. La práctica lo exige para que **todas las configuraciones se comparen sin instrucciones SIMD** (AVX/SSE), ya que el compilador las inserta de forma no determinista y falsearía las comparaciones entre versiones. |
| `vector_heat.c` / `matrix_heat.c` | Fichero fuente C. |
| `-o vector_heat` / `-o matrix_heat` | Nombre del ejecutable de salida. Si no se indica, `gcc` lo llama `a.out`. |
| `-lm` | Enlaza con la **biblioteca matemática** (`libm`). Necesario porque el código usa `fabs` y `fmax` de `<math.h>`. Sin `-lm`, el enlazador falla con *"undefined reference to `fabs`"*. |

---

## 3. Orden de los flags: ¿importa?

En GCC/`mpicc` el orden de los flags **de compilación** no importa:

```bash
mpicc -O3 -fopenmp -fno-tree-vectorize vector_heat.c -o vector_heat -lm
mpicc vector_heat.c -o vector_heat -fopenmp -O3 -fno-tree-vectorize -lm
```

Ambos son equivalentes. Lo único crítico es que **`-lm` vaya al final** (después del fichero fuente), porque el enlazador procesa bibliotecas de izquierda a derecha y necesita ver primero las referencias (`fabs`, `fmax`) para luego resolverlas con `libm`.

---

## 4. Verificar que compiló correctamente

```bash
# Debe existir y ser ejecutable
ls -l vector_heat matrix_heat

# Ver flags usados en la compilación (opcional)
mpicc -O3 -fopenmp -fno-tree-vectorize vector_heat.c -o vector_heat -lm -v

# Comprobar que OpenMP está activo
./vector_heat 2>&1 | head -3
```

Si al ejecutar sin argumentos ves el mensaje de uso, el binario funciona.

---

## 5. Compilación de depuración (opcional, para debug)

Si algo falla y quieres ver errores con más detalle:

```bash
mpicc -O0 -g -fopenmp -fno-tree-vectorize vector_heat.c -o vector_heat_dbg -lm
```

| Flag | Para qué |
|---|---|
| `-O0` | Sin optimización → código más fácil de depurar, pero **mucho más lento**. No lo uses para medir rendimiento. |
| `-g` | Incluye símbolos de depuración (útil con `gdb`). |

---

## 6. Compilación sin `mpicc` (solo por curiosidad, no recomendada)

Si quisieras compilar la parte secuencial/OpenMP sin MPI:

```bash
gcc -O3 -fopenmp -fno-tree-vectorize vector_heat.c -o vector_heat_seq -lm
```

Pero **fallará** porque tus fuentes incluyen `<mpi.h>` y usan `MPI_Init`, `MPI_Wtime`, etc. Por eso debes usar siempre `mpicc`.

---

## 7. Resumen en una línea

> ```bash
> mpicc -O3 -fopenmp -fno-tree-vectorize <fuente.c> -o <ejecutable> -lm
> ```
>
> - `mpicc` → compilador MPI (envuelve a gcc y añade libmpi).
> - `-O3` → optimización alta.
> - `-fopenmp` → activa OpenMP.
> - `-fno-tree-vectorize` → desactiva SIMD automático (exigencia de la práctica).
> - `<fuente.c>` → tu código.
> - `-o <ejecutable>` → nombre del binario.
> - `-lm` → enlaza `libm` (matemáticas: `fabs`, `fmax`).

---
