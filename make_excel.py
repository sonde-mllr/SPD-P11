#!/usr/bin/env python3
"""
make_excel.py — Genera ./Resultados/practica11_spd.xlsx
a partir de los .txt generados por run_all.sh, run_multi.sh y
run_cmp_opt_mpi_*.sh.

Uso:
    python3 make_excel.py
"""
import os, re, glob
from openpyxl import Workbook
from openpyxl.styles import Font, PatternFill, Alignment, Border, Side
from openpyxl.chart import BarChart, Reference
from openpyxl.utils import get_column_letter

ROOT = "./Resultados"
OUT  = os.path.join(ROOT, "practica11_spd.xlsx")

# ---------- estilos ----------
HDR_FILL = PatternFill("solid", fgColor="1F4E78")
HDR_FONT = Font(color="FFFFFF", bold=True)
BEST_FILL = PatternFill("solid", fgColor="FFF2CC")
BORDER = Border(*[Side(style="thin", color="BFBFBF")]*4)

def style_header(ws, row, ncols):
    for c in range(1, ncols+1):
        cell = ws.cell(row=row, column=c)
        cell.fill = HDR_FILL
        cell.font = HDR_FONT
        cell.alignment = Alignment(horizontal="center", vertical="center")
        cell.border = BORDER

def auto_width(ws, maxw=22):
    for col in ws.columns:
        col_letter = get_column_letter(col[0].column)
        longest = max((len(str(c.value)) if c.value is not None else 0) for c in col)
        ws.column_dimensions[col_letter].width = min(max(longest+2, 10), maxw)

# ---------- parsers ----------
def parse_regular(path):
    """Lee la sección '5) RESULTADOS DETALLADOS'.
    Devuelve lista de dict: mode, pMPI, pOMP, total, t_par, speedup, ef, error."""
    rows, mode = [], None
    if not os.path.exists(path): return rows
    with open(path, errors="ignore") as f:
        for line in f:
            m = re.match(r"--- (OPENMP|MPI|HYBRID|SECUENCIAL) ---", line.strip())
            if m:
                mode = m.group(1).lower()
                continue
            if mode is None: continue
            parts = line.split()
            if len(parts) >= 7 and re.match(r"^\d+$", parts[0]) and re.match(r"^\d+$", parts[1]):
                try:
                    rows.append({
                        "mode": mode,
                        "pMPI": int(parts[0]),
                        "pOMP": int(parts[1]),
                        "total": int(parts[2]),
                        "t_par": float(parts[3]),
                        "speedup": float(parts[4]),
                        "ef": float(parts[5]),
                        "error": parts[6],
                    })
                except ValueError:
                    pass
    return rows

def parse_unroll(path):
    """Lee 'COMPARACIÓN DE DESENROLLADO'."""
    rows = []
    if not os.path.exists(path): return rows
    with open(path, errors="ignore") as f:
        in_tbl = False
        for line in f:
            if "COMPARACIÓN DE DESENROLLADO" in line: in_tbl = True; continue
            if in_tbl and "MEJOR DESENROLLADO" in line: break
            if not in_tbl: continue
            p = line.split()
            if len(p) >= 6 and p[0] in ("seq","seq_u2","seq_u4","seq_u8"):
                try:
                    rows.append({
                        "mode": p[0],
                        "t_base": float(p[1]),
                        "t_modo": float(p[2]),
                        "speedup": float(p[3]),
                        "ahorro": float(p[4]),
                        "error": p[5],
                    })
                except ValueError:
                    pass
    return rows

def parse_opt_mpi(path):
    """Lee 'TABLA — UNROLL4 vs BASE'."""
    rows = []
    if not os.path.exists(path): return rows
    with open(path, errors="ignore") as f:
        in_tbl = False
        for line in f:
            if "TABLA — UNROLL4" in line: in_tbl = True; continue
            if in_tbl and "MEJOR CONFIGURACIÓN" in line: break
            if not in_tbl: continue
            p = line.split()
            if len(p) >= 8 and p[0] in ("mpi","hybrid"):
                try:
                    rows.append({
                        "type": p[0],
                        "P_T": p[1],
                        "t_base": float(p[2]),
                        "t_u4": float(p[3]),
                        "improv": float(p[4]),
                        "speedup": float(p[5]),
                        "ef": float(p[6]),
                        "error": p[7],
                    })
                except ValueError:
                    pass
    return rows

# ---------- helpers para escribir ----------
def add_sheet_regular(wb, title, rows):
    ws = wb.create_sheet(title)
    cols = ["mode","pMPI","pOMP","total","t_par","speedup","ef","error"]
    ws.append(cols); style_header(ws, 1, len(cols))
    best_i = max(rows, key=lambda r: r["speedup"]) if rows else None
    for r in sorted(rows, key=lambda x: -x["speedup"]):
        ws.append([r[c] for c in cols])
        if best_i and r == best_i:
            for c in range(1, len(cols)+1):
                ws.cell(row=ws.max_row, column=c).fill = BEST_FILL
    auto_width(ws)
    return ws

def add_sheet_unroll(wb, title, rows):
    ws = wb.create_sheet(title)
    cols = ["mode","t_base","t_modo","speedup","ahorro","error"]
    ws.append(cols); style_header(ws, 1, len(cols))
    for r in rows:
        ws.append([r[c] for c in cols])
        if r["mode"] != "seq" and r["ahorro"] == max(x["ahorro"] for x in rows):
            for c in range(1, len(cols)+1):
                ws.cell(row=ws.max_row, column=c).fill = BEST_FILL
    auto_width(ws)
    return ws

def add_sheet_opt_mpi(wb, title, rows):
    ws = wb.create_sheet(title)
    cols = ["type","P_T","t_base","t_u4","improv","speedup","ef","error"]
    ws.append(cols); style_header(ws, 1, len(cols))
    best_i = max(rows, key=lambda r: r["speedup"]) if rows else None
    for r in sorted(rows, key=lambda x: -x["speedup"]):
        ws.append([r[c] for c in cols])
        if best_i and r == best_i:
            for c in range(1, len(cols)+1):
                ws.cell(row=ws.max_row, column=c).fill = BEST_FILL
    auto_width(ws)
    return ws

# ---------- charts ----------
def add_chart_from_sheet(wb, sheet_name, title, row_start, row_end):
    ws = wb[sheet_name]
    chart = BarChart()
    chart.title = title
    chart.y_axis.title = "Speedup"
    data = Reference(ws, min_col=6, min_row=1, max_row=row_end)  # speedup col
    cats = Reference(ws, min_col=1, min_row=2, max_row=row_end)
    chart.add_data(data, titles_from_data=True)
    chart.set_categories(cats)
    ws.add_chart(chart, f"J2")

# ---------- MAIN ----------
wb = Workbook()
wb.remove(wb.active)

# Parseo
files = {
    "vec_regular":   os.path.join(ROOT, "cmp_vector_out.txt"),
    "mat_regular":   os.path.join(ROOT, "cmp_matrix_out.txt"),
    "vec_unroll":    os.path.join(ROOT, "cmp_opt_unroll_vector.txt"),
    "mat_unroll":    os.path.join(ROOT, "cmp_opt_unroll_matrix.txt"),
    "vec_opt_mpi":   os.path.join(ROOT, "opt", "cmp_opt_mpi_vector.txt"),
    "mat_opt_mpi":   os.path.join(ROOT, "opt", "cmp_opt_mpi_matrix.txt"),
}

vec_reg = parse_regular(files["vec_regular"])
mat_reg = parse_regular(files["mat_regular"])
vec_unr = parse_unroll(files["vec_unroll"])
mat_unr = parse_unroll(files["mat_unroll"])
vec_opt = parse_opt_mpi(files["vec_opt_mpi"])
mat_opt = parse_opt_mpi(files["mat_opt_mpi"])

# ---------- Hoja Resumen ----------
ws_res = wb.create_sheet("Resumen")
ws_res.append(["Programa","Mejor modo","pMPI","pOMP","Total","t_par (s)","Speedup","Eficiencia"])
style_header(ws_res, 1, 8)

def best_regular(rows):
    return max(rows, key=lambda r: r["speedup"]) if rows else None

for prog, rows in [("Vector", vec_reg), ("Matrix", mat_reg)]:
    b = best_regular(rows)
    if b:
        ws_res.append([prog, b["mode"], b["pMPI"], b["pOMP"], b["total"], b["t_par"], b["speedup"], b["ef"]])

# Best unroll
for prog, rows in [("Vector unroll", vec_unr), ("Matrix unroll", mat_unr)]:
    cand = [r for r in rows if r["mode"] != "seq"]
    if cand:
        b = max(cand, key=lambda r: r["speedup"])
        ws_res.append([prog, b["mode"], "-", "-", "-", b["t_modo"], b["speedup"], "-"])

# Best opt mpi
for prog, rows in [("Vector mpi_u4", vec_opt), ("Matrix mpi_u4", mat_opt)]:
    if rows:
        b = max(rows, key=lambda r: r["speedup"])
        ws_res.append([prog, f"{b['type']}_u4", b["P_T"].split("x")[0], b["P_T"].split("x")[1],
                       int(b["P_T"].split("x")[0])*int(b["P_T"].split("x")[1]),
                       b["t_u4"], b["speedup"], b["ef"]])

auto_width(ws_res)

# ---------- Hojas detalladas ----------
if vec_reg: add_sheet_regular(wb, "Vector_Regular", vec_reg)
if mat_reg: add_sheet_regular(wb, "Matrix_Regular", mat_reg)
if vec_unr: add_sheet_unroll(wb, "Vector_Unroll", vec_unr)
if mat_unr: add_sheet_unroll(wb, "Matrix_Unroll", mat_unr)
if vec_opt: add_sheet_opt_mpi(wb, "Vector_MPI_Unroll4", vec_opt)
if mat_opt: add_sheet_opt_mpi(wb, "Matrix_MPI_Unroll4", mat_opt)

# ---------- Charts ----------
if "Vector_Regular" in wb.sheetnames and vec_reg:
    add_chart_from_sheet(wb, "Vector_Regular", "Vector — Speedup", 1, len(vec_reg)+1)
if "Matrix_Regular" in wb.sheetnames and mat_reg:
    add_chart_from_sheet(wb, "Matrix_Regular", "Matrix — Speedup", 1, len(mat_reg)+1)

wb.save(OUT)
print(f"OK -> {OUT}")