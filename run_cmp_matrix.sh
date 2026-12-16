#!/bin/bash
# ============================================================
# Barrido completo para MATRIZ: seq, omp, mpi, hybrid.
# Muestra mejor config por modo y mejor global.
#
# Uso:
#   ./barrido_todo_matrix.sh ./matrix_heat 1000 50
#   ./barrido_todo_matrix.sh ./matrix_heat 2000 30
#
# Nota: N es la dimensión de la matriz NxN. Debe ser divisible
# por pMPI (reparto por bloques de filas). N=1000 es divisible
# por 1,2,4,8; N=1024 también; N=2000 también.
# ============================================================

PROG="${1:-./Ejecutables/matrix_heat}"
N="${2:-1000}"
IT="${3:-50}"

# Colores solo si stdout es un terminal (evita escapes ANSI en ficheros)
if [ -t 1 ]; then
    GRN='\033[0;32m'; YLW='\033[1;33m'; CYN='\033[0;36m'; RED='\033[0;31m'; NC='\033[0m'
else
    GRN=''; YLW=''; CYN=''; RED=''; NC=''
fi

[ -x "$PROG" ] || { echo -e "${RED}ERROR:${NC} no es ejecutable: $PROG"; exit 1; }

PHYS_CORES=4     # Ryzen 3 3100: 4 núcleos físicos / 8 hilos lógicos

# Validación: N debe ser divisible por los pMPI que probamos (1,2,4,8)
for P in 1 2 4 8; do
    if [ $((N % P)) -ne 0 ]; then
        echo -e "${RED}ERROR:${NC} N=$N no es divisible por pMPI=$P."
        echo "  Usa N múltiplo de 8 (ej. 512, 1000, 1024, 2000, 2048)."
        exit 1
    fi
done

TMP_SEQ=$(mktemp); TMP_OMP=$(mktemp); TMP_MPI=$(mktemp); TMP_HYB=$(mktemp)
trap "rm -f $TMP_SEQ $TMP_OMP $TMP_MPI $TMP_HYB" EXIT

# ------------------------------------------------------------
# 1) SECUENCIAL (baseline canónico)
# ------------------------------------------------------------
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} 1) SECUENCIAL (baseline) — MATRIZ ${N}x${N}, IT=${IT}${NC}"
echo -e "${CYN}============================================================${NC}"

SEQ_OUT=$(mpirun -np 1 "$PROG" seq "$N" "$IT" 2>&1)
echo "$SEQ_OUT"

T_SEQ=$(echo "$SEQ_OUT" | grep -E "^Tiempo secuencial:" | awk '{print $3}')
[ -z "$T_SEQ" ] && { echo -e "${RED}ERROR: no se pudo parsear t_seq${NC}"; exit 1; }

echo ""
echo -e "${YLW}>>> t_seq (baseline) = $T_SEQ s${NC}"
echo "1 1 1 $T_SEQ 1.000000 1.000000 0.0" > "$TMP_SEQ"

# ------------------------------------------------------------
# Función auxiliar: ejecuta una configuración y devuelve
# la línea "P T TOTAL TPAR SPEEDUP EFF ERR".
# ------------------------------------------------------------
run_cfg() {
    local mode="$1" P="$2" T="$3"
    local OV=""
    [ "$P" -gt "$PHYS_CORES" ] && OV="--oversubscribe"

    local OUT
    case "$mode" in
        omp)    OUT=$(mpirun -np 1 "$PROG" omp    "$N" "$IT" "$T"            2>&1) ;;
        mpi)    OUT=$(mpirun $OV -np "$P" "$PROG" mpi    "$N" "$IT" "$P"      2>&1) ;;
        hybrid) OUT=$(mpirun $OV -np "$P" "$PROG" hybrid "$N" "$IT" "$P" "$T" 2>&1) ;;
        *) return 1 ;;
    esac

    local TPAR ERR
    TPAR=$(echo "$OUT" | grep -E "^Tiempo paralelo:"    | awk '{print $3}')
    ERR=$(echo "$OUT"  | grep -E "^Error relativo max:" | awk '{print $4}')
    [ -z "$TPAR" ] && return 2

    local TOTAL=$((P * T))
    local SP EF
    SP=$(awk -v a="$T_SEQ" -v b="$TPAR" 'BEGIN{printf "%.6f", a/b}')
    EF=$(awk -v s="$SP"   -v t="$TOTAL" 'BEGIN{printf "%.6f", s/t}')

    printf "%s %s %s %s %s %s %s\n" "$P" "$T" "$TOTAL" "$TPAR" "$SP" "$EF" "$ERR"
}

# ------------------------------------------------------------
# 2) OPENMP: 1 proceso, hilos = 1, 2, 4, 8
# ------------------------------------------------------------
echo ""
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} 2) OPENMP${NC}"
echo -e "${CYN}============================================================${NC}"

for T in 1 2 4 8; do
    echo -e "${YLW}>>> omp pOMP=$T${NC}"
    LINE=$(run_cfg omp 1 "$T") || { echo -e "${RED}   fallo${NC}"; continue; }
    echo "$LINE" | awk '{printf "   t_par=%s  speedup=%s  ef=%s\n", $4, $5, $6}'
    echo "$LINE" >> "$TMP_OMP"
done

# ------------------------------------------------------------
# 3) MPI: pMPI = 1, 2, 4, 8 (oversubscribe si P > 4)
# ------------------------------------------------------------
echo ""
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} 3) MPI${NC}"
echo -e "${CYN}============================================================${NC}"

for P in 1 2 4 8; do
    OV=""
    [ "$P" -gt "$PHYS_CORES" ] && OV=" --oversubscribe"
    echo -e "${YLW}>>> mpi pMPI=$P$OV${NC}"
    LINE=$(run_cfg mpi "$P" 1) || { echo -e "${RED}   fallo${NC}"; continue; }
    echo "$LINE" | awk '{printf "   t_par=%s  speedup=%s  ef=%s\n", $4, $5, $6}'
    echo "$LINE" >> "$TMP_MPI"
done

# ------------------------------------------------------------
# 4) HYBRID: combinaciones pMPI × pOMP
# ------------------------------------------------------------
echo ""
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} 4) HYBRID${NC}"
echo -e "${CYN}============================================================${NC}"

HYB_CFGS=("1 1" "2 1" "4 1" "1 2" "2 2" "1 4" "8 1" "4 2" "2 4" "1 8")
for cfg in "${HYB_CFGS[@]}"; do
    read -r P T <<< "$cfg"
    OV=""
    [ "$P" -gt "$PHYS_CORES" ] && OV=" --oversubscribe"
    TOTAL=$((P * T))
    echo -e "${YLW}>>> hybrid pMPI=$P pOMP=$T (total=$TOTAL)$OV${NC}"
    LINE=$(run_cfg hybrid "$P" "$T") || { echo -e "${RED}   fallo${NC}"; continue; }
    echo "$LINE" | awk '{printf "   t_par=%s  speedup=%s  ef=%s\n", $4, $5, $6}'
    echo "$LINE" >> "$TMP_HYB"
done

# ------------------------------------------------------------
# 5) TABLAS DETALLADAS POR MODO
# ------------------------------------------------------------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} 5) RESULTADOS DETALLADOS — MATRIZ ${N}x${N}${NC}"
echo -e "${GRN}============================================================${NC}"

show_table() {
    local name="$1" file="$2"
    echo ""
    echo -e "${CYN}--- $name ---${NC}"
    printf "%-6s %-6s %-6s %-12s %-12s %-12s %-10s\n" \
           "pMPI" "pOMP" "Total" "t_par(s)" "Speedup" "Eficiencia" "Error"
    printf "%-6s %-6s %-6s %-12s %-12s %-12s %-10s\n" \
           "----" "----" "-----" "--------" "-------" "----------" "-----"
    sort -k5 -rn "$file" | while read -r P T TOTAL TPAR SP EF ERR; do
        printf "%-6s %-6s %-6s %-12s %-12s %-12s %-10s\n" \
               "$P" "$T" "$TOTAL" "$TPAR" "$SP" "$EF" "$ERR"
    done
}

show_table "SECUENCIAL" "$TMP_SEQ"
show_table "OPENMP"     "$TMP_OMP"
show_table "MPI"        "$TMP_MPI"
show_table "HYBRID"     "$TMP_HYB"

# ------------------------------------------------------------
# 6) MEJOR DE CADA MODO
# ------------------------------------------------------------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} 6) MEJOR CONFIGURACIÓN POR MODO${NC}"
echo -e "${GRN}============================================================${NC}"

best_of() {
    local name="$1" file="$2"
    local b
    b=$(sort -k5 -rn "$file" | head -1)
    [ -z "$b" ] && return
    echo "$b" | awk -v n="$name" '{
        printf "%-10s pMPI=%s  pOMP=%s  Total=%s  Speedup=%s  Eficiencia=%s\n",
               n, $1, $2, $3, $5, $6
    }'
}

best_of "OPENMP" "$TMP_OMP"
best_of "MPI"    "$TMP_MPI"
best_of "HYBRID" "$TMP_HYB"

# ------------------------------------------------------------
# 7) MEJOR GLOBAL
# ------------------------------------------------------------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} 7) MEJOR GLOBAL (mayor Speedup) — MATRIZ ${N}x${N}${NC}"
echo -e "${GRN}============================================================${NC}"

ALL_TMP=$(mktemp)
{
    awk '{print "omp "    $0}' "$TMP_OMP"
    awk '{print "mpi "    $0}' "$TMP_MPI"
    awk '{print "hybrid " $0}' "$TMP_HYB"
} > "$ALL_TMP"

BEST=$(sort -k6 -rn "$ALL_TMP" | head -1)
rm -f "$ALL_TMP"

MODE=$(echo "$BEST" | awk '{print $1}')
P=$(echo "$BEST"    | awk '{print $2}')
T=$(echo "$BEST"    | awk '{print $3}')
TOT=$(echo "$BEST"  | awk '{print $4}')
TPAR=$(echo "$BEST" | awk '{print $5}')
SP=$(echo "$BEST"   | awk '{print $6}')
EF=$(echo "$BEST"   | awk '{print $7}')

echo -e "${YLW}Modo    : $MODE${NC}"
echo -e "${YLW}pMPI    : $P   pOMP: $T   Total: $TOT${NC}"
echo -e "${YLW}t_par   : $TPAR s${NC}"
echo -e "${YLW}Speedup : $SP${NC}"
echo -e "${YLW}Efic.   : $EF${NC}"

OV=""
[ "$P" -gt "$PHYS_CORES" ] && OV="--oversubscribe "
echo ""
echo -e "${CYN}Comando para reproducirlo:${NC}"
case "$MODE" in
    omp)    echo "  mpirun -np 1 $PROG omp $N $IT $T" ;;
    mpi)    echo "  mpirun ${OV}-np $P $PROG mpi $N $IT $P" ;;
    hybrid) echo "  mpirun ${OV}-np $P $PROG hybrid $N $IT $P $T" ;;
esac
echo ""