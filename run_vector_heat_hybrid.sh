#!/bin/bash
# ============================================================
# Barrido de configuraciones HÍBRIDAS (MPI+OpenMP).
# Al final SOLO indica la configuración con mayor Speedup.
#
# Uso:
#   ./barrido_hybrid.sh ./vector_heat 720720 100
#   ./barrido_hybrid.sh ./matrix_heat 1000   50
# ============================================================

PROG="${1:-./vector_heat}"
N="${2:-720720}"
IT="${3:-100}"

GRN='\033[0;32m'
YLW='\033[1;33m'
CYN='\033[0;36m'
RED='\033[0;31m'
NC='\033[0m'

if [ ! -x "$PROG" ]; then
    echo -e "${RED}ERROR:${NC} no existe o no es ejecutable: $PROG"
    exit 1
fi

RESULTS_FILE=$(mktemp)
trap "rm -f $RESULTS_FILE" EXIT

# Configuraciones a probar: "pMPI pOMP"
CONFIGS=(
    "1 1"
    "2 1"
    "4 1"
    "1 2"
    "1 4"
    "2 2"
    "8 1"
    "4 2"
    "2 4"
    "1 8"
)

echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Barrido híbrido: $PROG  (N=$N, N_ITER=$IT)${NC}"
echo -e "${CYN}============================================================${NC}"

for cfg in "${CONFIGS[@]}"; do
    read -r P T <<< "$cfg"
    TOTAL=$((P * T))

    OV=""
    if [ "$P" -gt 4 ]; then
        OV="--oversubscribe"
    fi

    echo ""
    echo -e "${YLW}>>> pMPI=$P  pOMP=$T  (total=$TOTAL)  $OV${NC}"

    OUTPUT=$(mpirun $OV -np $P "$PROG" hybrid "$N" "$IT" "$P" "$T" 2>&1)

    SPEEDUP=$(echo "$OUTPUT" | grep -E "^Speedup:"            | awk '{print $2}')
    EFF=$(echo "$OUTPUT"     | grep -E "^Eficiencia:"         | awk '{print $2}')
    TPAR=$(echo "$OUTPUT"    | grep -E "^Tiempo paralelo:"    | awk '{print $3}')
    TSEQ=$(echo "$OUTPUT"    | grep -E "^Tiempo secuencial:"  | awk '{print $3}')
    ERR=$(echo "$OUTPUT"     | grep -E "^Error relativo max:" | awk '{print $4}')

    if [ -z "$SPEEDUP" ]; then
        echo -e "${RED}   !! No se pudo parsear la salida${NC}"
        continue
    fi

    printf "   t_seq=%s  t_par=%s  speedup=%s  eficiencia=%s  error=%s\n" \
           "$TSEQ" "$TPAR" "$SPEEDUP" "$EFF" "$ERR"

    printf "%s %s %s %s %s %s %s\n" \
           "$P" "$T" "$TOTAL" "$TPAR" "$SPEEDUP" "$EFF" "$ERR" >> "$RESULTS_FILE"
done

# ---------- Tabla resumen (opcional, para la presentación) ----------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} TABLA DE RESULTADOS${NC}"
echo -e "${GRN}============================================================${NC}"

printf "%-6s %-6s %-6s %-12s %-12s %-12s %-10s\n" \
       "pMPI" "pOMP" "Total" "t_par(s)" "Speedup" "Eficiencia" "Error"
printf "%-6s %-6s %-6s %-12s %-12s %-12s %-10s\n" \
       "----" "----" "-----" "--------" "-------" "----------" "-----"

sort -k5 -rn "$RESULTS_FILE" | while read -r P T TOTAL TPAR SPEEDUP EFF ERR; do
    printf "%-6s %-6s %-6s %-12s %-12s %-12s %-10s\n" \
           "$P" "$T" "$TOTAL" "$TPAR" "$SPEEDUP" "$EFF" "$ERR"
done

# ---------- RESULTADO FINAL: solo mejor aceleración ----------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} MEJOR ACELERACIÓN${NC}"
echo -e "${GRN}============================================================${NC}"

BEST=$(sort -k5 -rn "$RESULTS_FILE" | head -1)
P_BEST=$(echo "$BEST" | awk '{print $1}')
T_BEST=$(echo "$BEST" | awk '{print $2}')
TOT_BEST=$(echo "$BEST" | awk '{print $3}')
SP_BEST=$(echo "$BEST" | awk '{print $5}')
EF_BEST=$(echo "$BEST" | awk '{print $6}')

echo -e "${YLW}pMPI=${P_BEST}  pOMP=${T_BEST}  (Total=${TOT_BEST})${NC}"
echo -e "${YLW}Speedup = ${SP_BEST}${NC}"
echo -e "${YLW}Eficiencia = ${EF_BEST}${NC}"

echo ""
echo -e "${CYN}Para reproducirla:${NC}"
OV_BEST=""
if [ "$P_BEST" -gt 4 ]; then
    OV_BEST="--oversubscribe "
fi
echo "  mpirun ${OV_BEST}-np ${P_BEST} ${PROG} hybrid ${N} ${IT} ${P_BEST} ${T_BEST}"