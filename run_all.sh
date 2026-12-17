#!/bin/bash
# ============================================================
# Master script: runs all barridos with default values and a
# SINGLE, consistent baseline per (program, N, IT).
#
# Uso:
#   ./run_all.sh
#
# Salida en ./Resultados/:
#   baseline.txt              (los baselines medidos)
#   cmp_vector_out.txt        (regular barrido, vector)
#   cmp_matrix_out.txt        (regular barrido, matrix)
#   cmp_opt_unroll_vector.txt (unroll barrido, vector)
#   cmp_opt_unroll_matrix.txt (unroll barrido, matrix)
# ============================================================

VEC_PROG="./Ejecutables/vector_heat"
VEC_N=720720; VEC_IT=100
MAT_PROG="./Ejecutables/matrix_heat"
MAT_N=1000;   MAT_IT=50

if [ -t 1 ]; then
    GRN='\033[0;32m'; YLW='\033[1;33m'; CYN='\033[0;36m'; RED='\033[0;31m'; NC='\033[0m'
else
    GRN=''; YLW=''; CYN=''; RED=''; NC=''
fi

[ -x "$VEC_PROG" ] || { echo -e "${RED}ERROR:${NC} no es ejecutable: $VEC_PROG"; exit 1; }
[ -x "$MAT_PROG" ] || { echo -e "${RED}ERROR:${NC} no es ejecutable: $MAT_PROG"; exit 1; }

mkdir -p ./Resultados

# ------------------------------------------------------------
# 1) Medir baselines UNA vez
# ------------------------------------------------------------
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Measuring canonical baselines (once per program)${NC}"
echo -e "${CYN}============================================================${NC}"

VEC_OUT=$(mpirun -np 1 "$VEC_PROG" seq "$VEC_N" "$VEC_IT" 2>&1)
VEC_BASE=$(echo "$VEC_OUT" | grep -E "^Tiempo secuencial:" | awk '{print $3}')
[ -z "$VEC_BASE" ] && { echo -e "${RED}ERROR: no se pudo medir vector baseline${NC}"; exit 1; }
echo -e "${YLW}Vector baseline (N=$VEC_N, IT=$VEC_IT): $VEC_BASE s${NC}"

MAT_OUT=$(mpirun -np 1 "$MAT_PROG" seq "$MAT_N" "$MAT_IT" 2>&1)
MAT_BASE=$(echo "$MAT_OUT" | grep -E "^Tiempo secuencial:" | awk '{print $3}')
[ -z "$MAT_BASE" ] && { echo -e "${RED}ERROR: no se pudo medir matrix baseline${NC}"; exit 1; }
echo -e "${YLW}Matrix baseline (N=$MAT_N, IT=$MAT_IT): $MAT_BASE s${NC}"

# Persistir
cat > ./Resultados/baseline.txt <<EOF
# Baselines measured once by run_all.sh (canonical, for comparison)
vector_N=${VEC_N} vector_IT=${VEC_IT} baseline=${VEC_BASE}
matrix_N=${MAT_N} matrix_IT=${MAT_IT} baseline=${MAT_BASE}
EOF

# ------------------------------------------------------------
# 2) Ejecutar los 3 scripts con baseline consistente
# ------------------------------------------------------------
echo ""
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Running run_cmp_vector.sh${NC}"
echo -e "${CYN}============================================================${NC}"
BASELINE_SEQ="$VEC_BASE" ./run_cmp_vector.sh "$VEC_PROG" "$VEC_N" "$VEC_IT" \
    | tee ./Resultados/cmp_vector_out.txt

echo ""
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Running run_cmp_matrix.sh${NC}"
echo -e "${CYN}============================================================${NC}"
BASELINE_SEQ="$MAT_BASE" ./run_cmp_matrix.sh "$MAT_PROG" "$MAT_N" "$MAT_IT" \
    | tee ./Resultados/cmp_matrix_out.txt

echo ""
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Running run_cmp_opt_unroll.sh (vector)${NC}"
echo -e "${CYN}============================================================${NC}"
BASELINE_SEQ="$VEC_BASE" ./run_cmp_opt_unroll.sh "$VEC_PROG" "$VEC_N" "$VEC_IT" \
    | tee ./Resultados/cmp_opt_unroll_vector.txt

echo ""
echo -e "${CYN}============================================================${NC}"
echo -e "${CYN} Running run_cmp_opt_unroll.sh (matrix)${NC}"
echo -e "${CYN}============================================================${NC}"
BASELINE_SEQ="$MAT_BASE" ./run_cmp_opt_unroll.sh "$MAT_PROG" "$MAT_N" "$MAT_IT" \
    | tee ./Resultados/cmp_opt_unroll_matrix.txt

# ------------------------------------------------------------
# 3) Resumen final
# ------------------------------------------------------------
echo ""
echo -e "${GRN}============================================================${NC}"
echo -e "${GRN} SUMMARY — consistent baselines${NC}"
echo -e "${GRN}============================================================${NC}"
echo -e "${YLW}Vector baseline (canonical): $VEC_BASE s${NC}"
echo -e "${YLW}Matrix baseline (canonical): $MAT_BASE s${NC}"
echo ""
echo -e "${GRN}Ficheros en ./Resultados/:${NC}"
ls -1 ./Resultados/*.txt 2>/dev/null | sed 's/^/  /'
echo ""
echo -e "${GRN}Comprobación:${NC}"
echo "  Los cuatro ficheros deben reportar el MISMO baseline:"
echo "    vector: $VEC_BASE s   (en cmp_vector_out.txt y cmp_opt_unroll_vector.txt)"
echo "    matrix: $MAT_BASE s   (en cmp_matrix_out.txt y cmp_opt_unroll_matrix.txt)"
echo "  Si no es así, revisa que los scripts tengan el bloque BASELINE_SEQ."