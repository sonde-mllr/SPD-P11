#!/bin/bash
# ============================================================
# Multi-size barrido for vector, matrix, and unroll versions.
# Measures baseline ONCE per (prog, N, IT), then runs all configs
# (regular + unroll) with the SAME baseline for fair comparison.
#
# Uso:
#   ./run_multi.sh           # all (vector + matrix)
#   ./run_multi.sh vector    # solo vector
#   ./run_multi.sh matrix    # solo matrix
#
# Salida:
#   ./Resultados/multi/<tag>_<N>_regular.txt
#   ./Resultados/multi/<tag>_<N>_unroll.txt
# ============================================================

VEC_PROG="./Ejecutables/vector_heat"
MAT_PROG="./Ejecutables/matrix_heat"

# (N, IT) pairs — elegidos para cubrir L2 / L3 / DRAM
VEC_SIZES=("32000 200" "128000 100" "720720 100" "2000000 50")
MAT_SIZES=("256 100" "512 100" "1000 50" "2000 30")

MODE="${1:-all}"

if [ -t 1 ]; then
    GRN='\033[0;32m'; YLW='\033[1;33m'; CYN='\033[0;36m'; RED='\033[0;31m'; NC='\033[0m'
else
    GRN=''; YLW=''; CYN=''; RED=''; NC=''
fi

mkdir -p ./Resultados/multi

# ------------------------------------------------------------
# Medir baseline (seq) de un (prog, N, IT)
# ------------------------------------------------------------
measure_seq() {
    local PROG="$1" N="$2" IT="$3"
    mpirun -np 1 "$PROG" seq "$N" "$IT" 2>&1 \
        | grep -E "^Tiempo secuencial:" \
        | awk '{print $3}'
}

# ------------------------------------------------------------
# Ejecutar un (prog, N, IT) con baseline consistente
# ------------------------------------------------------------
run_one() {
    local TAG="$1" PROG="$2" N="$3" IT="$4"

    echo ""
    echo -e "${CYN}===============================================================${NC}"
    echo -e "${CYN} $TAG: N=$N  IT=$IT${NC}"
    echo -e "${CYN}===============================================================${NC}"

    # Medir baseline UNA vez
    local BASE
    BASE=$(measure_seq "$PROG" "$N" "$IT")
    if [ -z "$BASE" ]; then
        echo -e "${RED}  ERROR: could not measure baseline for $TAG N=$N${NC}"
        return 1
    fi
    echo -e "${YLW}>>> Baseline (seq, measured once): $BASE s${NC}"

    local BARRIO="run_cmp_${TAG}.sh"
    if [ ! -x "./$BARRIO" ]; then
        echo -e "${RED}  ERROR: missing script ./$BARRIO${NC}"
        return 1
    fi

    # Barrido regular (seq, omp, mpi, hybrid)
    echo "  -> Running regular barrido..."
    BASELINE_SEQ="$BASE" "./$BARRIO" "$PROG" "$N" "$IT" \
        > "./Resultados/multi/${TAG}_${N}_regular.txt" 2>&1

    # Barrido unroll (seq_u2, seq_u4, seq_u8) con MISMO baseline
    echo "  -> Running unroll barrido..."
    BASELINE_SEQ="$BASE" ./run_cmp_opt_unroll.sh "$PROG" "$N" "$IT" \
        > "./Resultados/multi/${TAG}_${N}_unroll.txt" 2>&1

    echo "  -> ./Resultados/multi/${TAG}_${N}_regular.txt"
    echo "  -> ./Resultados/multi/${TAG}_${N}_unroll.txt"
}

# ------------------------------------------------------------
# Extraer ganador de un fichero de barrido
# ------------------------------------------------------------
extract_winner() {
    local FILE="$1"
    if [ ! -f "$FILE" ]; then
        echo "N/A"
        return
    fi
    local SP
    SP=$(awk '/7\) MEJOR GLOBAL/,0' "$FILE" | grep -m1 "^Speedup" | awk '{print $3}')
    [ -z "$SP" ] && echo "N/A" || echo "$SP"
}

# ------------------------------------------------------------
# Main
# ------------------------------------------------------------
if [ "$MODE" = "vector" ] || [ "$MODE" = "all" ]; then
    for cfg in "${VEC_SIZES[@]}"; do
        read -r N IT <<< "$cfg"
        run_one "vector" "$VEC_PROG" "$N" "$IT"
    done
fi

if [ "$MODE" = "matrix" ] || [ "$MODE" = "all" ]; then
    for cfg in "${MAT_SIZES[@]}"; do
        read -r N IT <<< "$cfg"
        run_one "matrix" "$MAT_PROG" "$N" "$IT"
    done
fi

# ------------------------------------------------------------
# Summary
# ------------------------------------------------------------
echo ""
echo -e "${GRN}===============================================================${NC}"
echo -e "${GRN} SUMMARY — best Speedup per size (regular vs unroll)${NC}"
echo -e "${GRN}===============================================================${NC}"
echo ""
printf "%-10s %-10s %-16s %-16s\n" "Prog" "N" "Regular (best)" "Unroll (best)"
printf "%-10s %-10s %-16s %-16s\n" "----" "---" "--------------" "-------------"

for f in ./Resultados/multi/*_regular.txt; do
    [ -f "$f" ] || continue
    base=$(basename "$f" _regular.txt)
    tag="${base%%_*}"
    N="${base#*_}"

    SP_REG=$(extract_winner "$f")
    SP_UNR=$(extract_winner "./Resultados/multi/${tag}_${N}_unroll.txt")

    printf "%-10s %-10s %-16s %-16s\n" "$tag" "$N" "$SP_REG" "$SP_UNR"
done

echo ""
echo -e "${GRN}Files in ./Resultados/multi/${NC}"