#!/bin/bash
# ============================================================
# Compara seq (baseline canónico) vs seq_u2, seq_u4, seq_u8.
# Uso:
#   ./run_cmp_opt_unroll.sh [PROG] [N] [N_ITER]
#
# Ejemplo:
#   ./run_cmp_opt_unroll.sh ./Ejecutables/vector_heat 720720 100 \
#       | tee ./Resultados/cmp_opt_unroll_vector.txt
#   ./run_cmp_opt_unroll.sh ./Ejecutables/matrix_heat 1000 50 \
#       | tee ./Resultados/cmp_opt_unroll_matrix.txt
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

mkdir -p ./Resultados

TMP=$(mktemp)
trap "rm -f $TMP" EXIT

echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Barrido desenrollado: $PROG  (N=$N, N_ITER=$IT)${NC}"
echo -e "${CYN}============================================================${NC}"

# ------------------------------------------------------------
# 1) Baseline secuencial
# ------------------------------------------------------------
if [ -n "$BASELINE_SEQ" ]; then
    T_BASE="$BASELINE_SEQ"
    echo -e "${YLW}>>> Using EXTERNAL baseline (BASELINE_SEQ): $T_BASE s${NC}"
    echo -e "${YLW}>>> (measured once by run_all.sh — consistent across barridos)${NC}"
else
    echo -e "${YLW}>>> $PROG seq $N $IT${NC}"
    OUT=$(mpirun -np 1 "$PROG" seq "$N" "$IT" 2>&1)
    echo "$OUT"
    T_BASE=$(echo "$OUT" | grep -E "^Tiempo secuencial:" | awk '{print $3}')
    [ -z "$T_BASE" ] && { echo -e "${RED}ERROR: no se pudo parsear el tiempo base${NC}"; exit 1; }
fi

echo -e "${YLW}>>> t_seq (baseline) = $T_BASE s${NC}"

# ------------------------------------------------------------
# 2) Desenrollados
# ------------------------------------------------------------
for M in "seq_u2" "seq_u4" "seq_u8"; do
    echo ""
    echo -e "${YLW}>>> $PROG $M $N $IT${NC}"

    OUT=$(mpirun -np 1 "$PROG" "$M" "$N" "$IT" 2>&1)
    echo "$OUT"

    T_ACT=$(echo "$OUT" | grep -E "^Tiempo paralelo:"    | awk '{print $3}')
    ERR=$(echo "$OUT"   | grep -E "^Error relativo max:" | awk '{print $4}')

    if [ -z "$T_ACT" ]; then
        echo -e "${RED}   !! No se pudo parsear la salida${NC}"
        continue
    fi

    SP=$(awk -v a="$T_BASE" -v b="$T_ACT" 'BEGIN{printf "%.6f", a/b}')

    printf "%s %s %s %s %s\n" "$M" "$T_BASE" "$T_ACT" "$SP" "$ERR" >> "$TMP"
done

# ------------------------------------------------------------
# 3) Tabla comparativa
# ------------------------------------------------------------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} COMPARACIÓN DE DESENROLLADO (N=$N, N_ITER=$IT)${NC}"
echo -e "${GRN}============================================================${NC}"
echo ""
printf "%-10s %-14s %-14s %-12s %-12s %-10s\n" \
       "Modo" "t_base(s)" "t_modo(s)" "Speedup" "Ahorro(%)" "Error"
printf "%-10s %-14s %-14s %-12s %-12s %-10s\n" \
       "----" "--------" "--------" "-------" "---------" "-----"

printf "%-10s %-14s %-14s %-12s %-12s %-10s\n" \
       "seq" "$T_BASE" "$T_BASE" "1.000000" "0.00" "0.000000e+00"

sort -k4 -rn "$TMP" | while read -r M TB TA SP ERR; do
    AHORRO=$(awk -v b="$TB" -v a="$TA" 'BEGIN{printf "%.2f", (1 - a/b)*100}')
    printf "%-10s %-14s %-14s %-12s %-12s %-10s\n" \
           "$M" "$TB" "$TA" "$SP" "$AHORRO" "$ERR"
done

# ------------------------------------------------------------
# 4) Mejor desenrollado
# ------------------------------------------------------------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} MEJOR DESENROLLADO${NC}"
echo -e "${GRN}============================================================${NC}"

BEST=$(sort -k4 -rn "$TMP" | head -1)
echo "$BEST" | awk -v b="$T_BASE" '{
    printf "Modo            : %s\n", $1
    printf "t_base          : %s s\n", $2
    printf "t_modo          : %s s\n", $3
    printf "Speedup vs seq  : %s\n", $4
    printf "Ahorro          : %.2f%%\n", (1 - $3/b)*100
    printf "Error relativo  : %s\n", $5
}'

echo ""
echo -e "${CYN}Comando para reproducir la ganadora:${NC}"
BEST_MODE=$(echo "$BEST" | awk '{print $1}')
echo "  mpirun -np 1 $PROG $BEST_MODE $N $IT"
echo ""