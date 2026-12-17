#!/bin/bash
# ============================================================
# run_cmp_opt_mpi_vector.sh
# ------------------------------------------------------------
# Compara las versiones base (mpi / hybrid) con las versiones
# optimizadas con desenrollado x4 (mpi_u4 / hybrid_u4) para
# vector_heat.
#
# Para cada configuración (pMPI, pOMP):
#   - mide t_base con mpi/hybrid
#   - mide t_u4   con mpi_u4/hybrid_u4
#   - calcula mejora (%), Speedup vs seq, y Eficiencia
#
# Usa un baseline CONSISTENTE (BASELINE_SEQ env o medido una vez)
# para que todos los speedups sean comparables.
#
# Uso:
#   ./run_cmp_opt_mpi_vector.sh [PROG] [N] [N_ITER]
#   BASELINE_SEQ=0.073587 ./run_cmp_opt_mpi_vector.sh
#
# Ejemplo:
#   ./run_cmp_opt_mpi_vector.sh ./Ejecutables/vector_heat 720720 100 \
#       | tee ./Resultados/opt/cmp_opt_mpi_vector.txt
# ============================================================

PROG="${1:-./Ejecutables/vector_heat}"
N="${2:-720720}"
IT="${3:-100}"

if [ -t 1 ]; then
    GRN='\033[0;32m'; YLW='\033[1;33m'; CYN='\033[0;36m'; RED='\033[0;31m'; NC='\033[0m'
else
    GRN=''; YLW=''; CYN=''; RED=''; NC=''
fi

[ -x "$PROG" ] || { echo -e "${RED}ERROR:${NC} no es ejecutable: $PROG"; exit 1; }

mkdir -p ./Resultados/opt

PHYS_CORES=4

TMP=$(mktemp)
trap "rm -f $TMP" EXIT

echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Optimización MPI/Hybrid vs Unroll4 — VECTOR${NC}"
echo -e "${CYN} PROG=$PROG  N=$N  IT=$IT${NC}"
echo -e "${CYN}============================================================${NC}"

# ------------------------------------------------------------
# Baseline (seq) — consistente para todos los speedups
# ------------------------------------------------------------
if [ -n "$BASELINE_SEQ" ]; then
    T_BASE="$BASELINE_SEQ"
    echo -e "${YLW}>>> Using EXTERNAL baseline (BASELINE_SEQ): $T_BASE s${NC}"
else
    SEQ_OUT=$(mpirun -np 1 "$PROG" seq "$N" "$IT" 2>&1)
    T_BASE=$(echo "$SEQ_OUT" | grep -E "^Tiempo secuencial:" | awk '{print $3}')
    [ -z "$T_BASE" ] && { echo -e "${RED}ERROR: no se pudo medir baseline${NC}"; exit 1; }
    echo -e "${YLW}>>> Baseline (seq, measured): $T_BASE s${NC}"
fi
echo ""

# ------------------------------------------------------------
# run_pair TYPE P T
#   TYPE = "mpi" | "hybrid"
# ------------------------------------------------------------
run_pair() {
    local TYPE="$1" P="$2" T="$3"
    local OV=""
    [ "$P" -gt "$PHYS_CORES" ] && OV="--oversubscribe"

    local BASE_ARGS UNROLL_ARGS
    if [ "$TYPE" = "mpi" ]; then
        BASE_ARGS="-np $P $PROG mpi    $N $IT $P"
        UNROLL_ARGS="-np $P $PROG mpi_u4 $N $IT $P"
    else
        BASE_ARGS="-np $P $PROG hybrid    $N $IT $P $T"
        UNROLL_ARGS="-np $P $PROG hybrid_u4 $N $IT $P $T"
    fi

    local tag="${P}x${T}"
    echo -e "${YLW}>>> ${TYPE} ${tag} (base vs unroll4) $OV${NC}"

    local OUT_B OUT_U TB TU ERR_B ERR_U
    OUT_B=$(mpirun $OV $BASE_ARGS 2>&1)
    TB=$(echo "$OUT_B" | grep -E "^Tiempo paralelo:" | awk '{print $3}')
    ERR_B=$(echo "$OUT_B" | grep -E "^Error relativo max:" | awk '{print $4}')

    OUT_U=$(mpirun $OV $UNROLL_ARGS 2>&1)
    TU=$(echo "$OUT_U" | grep -E "^Tiempo paralelo:" | awk '{print $3}')
    ERR_U=$(echo "$OUT_U" | grep -E "^Error relativo max:" | awk '{print $4}')

    if [ -z "$TB" ] || [ -z "$TU" ]; then
        echo -e "${RED}   fallo en ${tag}${NC}"
        return
    fi

    local TOTAL=$((P * T))
    local IMPROV SP EF
    IMPROV=$(awk -v b="$TB" -v u="$TU" 'BEGIN{printf "%.2f", (1 - u/b)*100}')
    SP=$(awk -v a="$T_BASE" -v b="$TU" 'BEGIN{printf "%.6f", a/b}')
    EF=$(awk -v s="$SP" -v t="$TOTAL" 'BEGIN{printf "%.6f", s/t}')

    printf "   t_base=%s  t_u4=%s  improv=%s%%  speedup=%s  ef=%s\n" \
           "$TB" "$TU" "$IMPROV" "$SP" "$EF"

    if [ "$ERR_U" != "0.000000e+00" ]; then
        echo -e "${RED}   !! error relativo no nulo: $ERR_U${NC}"
    fi

    printf "%s %s %s %s %s %s %s %s %s\n" \
           "$TYPE" "$P" "$T" "$TB" "$TU" "$IMPROV" "$SP" "$EF" "$ERR_U" >> "$TMP"
}

# ------------------------------------------------------------
# Configuraciones a comparar
# ------------------------------------------------------------
CONFIGS=("mpi 8 1" "mpi 4 1" "hybrid 2 2" "hybrid 4 2" "hybrid 8 1")

for cfg in "${CONFIGS[@]}"; do
    read -r TYPE P T <<< "$cfg"
    run_pair "$TYPE" "$P" "$T"
    echo ""
done

# ------------------------------------------------------------
# Tabla
# ------------------------------------------------------------
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} TABLA — UNROLL4 vs BASE (baseline seq=$T_BASE)${NC}"
echo -e "${GRN}============================================================${NC}"
echo ""
printf "%-8s %-6s %-12s %-12s %-10s %-12s %-10s %-8s\n" \
       "Type" "P×T" "t_base(s)" "t_u4(s)" "Improv(%)" "Speedup" "Efic." "Error"
printf "%-8s %-6s %-12s %-12s %-10s %-12s %-10s %-8s\n" \
       "----" "---" "--------" "-------" "---------" "-------" "-----" "-----"

sort -k7 -rn "$TMP" | while read -r TYPE P T TB TU IMPROV SP EF ERR; do
    printf "%-8s %-6s %-12s %-12s %-10s %-12s %-10s %-8s\n" \
           "$TYPE" "${P}x${T}" "$TB" "$TU" "$IMPROV" "$SP" "$EF" "$ERR"
done

# ------------------------------------------------------------
# Mejor config
# ------------------------------------------------------------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} MEJOR CONFIGURACIÓN (mayor Speedup con unroll4)${NC}"
echo -e "${GRN}============================================================${NC}"

BEST=$(sort -k7 -rn "$TMP" | head -1)
echo "$BEST" | awk '{
    printf "Type            : %s\n", $1
    printf "pMPI x pOMP     : %s x %s\n", $2, $3
    printf "t_base (no u4)  : %s s\n", $4
    printf "t_u4            : %s s\n", $5
    printf "Improvement     : %s%%\n", $6
    printf "Speedup vs seq  : %s\n", $7
    printf "Efficiency      : %s\n", $8
}'
echo ""