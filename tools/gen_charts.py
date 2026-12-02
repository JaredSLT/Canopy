#!/usr/bin/env python3
"""Transcribe the two Flora Series 10-part sources and the workbook climate block.

Inputs are local snapshots, not blog charts:
  data/gh_feed_program.json  — week objects from the live feed-program page
  data/gh_pdf_page1.txt      — pdftotext -layout of weekly page 1 only
  the workbook xlsx          — extras and climate rows

Page 2 of the PDF is a collapsed stage chart and is not read.
"""

import json
import re
import zipfile
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
XLSX = Path("/home/deckardcain/Desktop/Weed/flora_series_weekly_feed_calculator.xlsx")
PDF_TXT = Path("/tmp/canopy-src/gh10.txt")
PROGRAM = Path("/tmp/canopy-src/program.json")

PRODUCTS = ["micro", "gro", "bloom", "cal", "flor", "kool", "rapid", "armor", "ripen", "kleen"]
PROG_NAME = {
    "micro": "FloraMicro",
    "gro": "FloraGro",
    "bloom": "FloraBloom",
    "cal": "CALiMAGic",
    "flor": "Floralicious Plus",
    "kool": "Liquid KoolBloom",
    "rapid": "RapidStart",
    "armor": "ArmorSi",
    "ripen": "Ripen",
    "kleen": "FloraKleen",
}
LABELS = [
    "Veg 1", "Veg 2", "Veg 3", "Veg 4",
    "Bloom 1", "Bloom 2", "Bloom 3", "Bloom 4", "Bloom 5", "Bloom 6", "Bloom 7",
    "Ripen", "Flush",
]
# Character columns from pdftotext -layout of page 1, verified 2026-11-26.
COLS = [52, 69, 80, 97, 113, 128, 143, 160, 174, 189, 204, 220, 235]
NEEDLE = [
    ("FloraMicro", "micro"),
    ("FloraGro", "gro"),
    ("FloraGrow", "gro"),
    ("FloraBloom", "bloom"),
    ("CALiMAGic", "cal"),
    ("Floralicious", "flor"),
    ("Liquid KoolBloom", "kool"),
    ("RapidStart", "rapid"),
    ("Ripen (", "ripen"),
    ("Armor Si", "armor"),
    ("FloraKleen", "kleen"),
    ("EC range", "ec"),
    ("PPM range", "ppm"),
    ("Total Nitrogen", "n"),
]


def nearest_week(pos):
    best = min(range(13), key=lambda i: abs(COLS[i] - pos))
    if abs(COLS[best] - pos) > 8:
        raise SystemExit(f"number at column {pos} is not on a week column")
    return best


def tokens(line):
    return [(m.start(), m.group()) for m in re.finditer(r"\d+(?:\.\d+)?(?:-\d+(?:\.\d+)?)?", line)]


def blank_week():
    return {k: None for k in PRODUCTS}


def parse_pdf():
    page = PDF_TXT.read_text().split("\f")[0].splitlines()
    marks = []
    for i, line in enumerate(page):
        if line.strip() in ("AGGRESSIVE", "MEDIUM", "LIGHT"):
            marks.append((line.strip().lower(), i))
    out = {}
    for si, (name, start) in enumerate(marks):
        end = marks[si + 1][1] if si + 1 < len(marks) else len(page)
        weeks = [blank_week() for _ in range(13)]
        meta = {"n": [None] * 13, "ec": [None] * 13, "ppm": [None] * 13}
        for line in page[start:end]:
            kind = None
            for needle, key in NEEDLE:
                if needle in line:
                    kind = key
                    break
            if not kind:
                continue
            seen = set()
            for pos, tok in tokens(line):
                if pos < 48:
                    continue
                week = nearest_week(pos)
                if week in seen:
                    raise SystemExit(f"two numbers landed on week {week + 1}: {line!r}")
                seen.add(week)
                if kind in PRODUCTS:
                    weeks[week][kind] = float(tok)
                else:
                    meta[kind][week] = tok
        out[name] = {"weeks": weeks, "meta": meta}
    return out


def split_range(text):
    if text is None:
        return -1.0, -1.0
    if "-" not in text:
        value = float(text)
        return value, value
    lo, hi = text.split("-", 1)
    return float(lo), float(hi)


def program_tables():
    raw = json.loads(PROGRAM.read_text())
    out = {}
    for strength in ("light", "medium", "aggressive"):
        weeks = []
        for n in range(1, 14):
            src = raw[f"fs10p-{strength}-w{n:02d}"]
            ml = {k: None for k in PRODUCTS}
            for key, pname in PROG_NAME.items():
                if pname in src["lines"]:
                    ml[key] = src["lines"][pname]
            ec_lo, ec_hi = split_range(src["ec"]) if src["ec"] else (-1.0, -1.0)
            ppm_lo, ppm_hi = split_range(src["ppm"]) if src["ppm"] else (-1.0, -1.0)
            weeks.append({
                "stage": src["stage"] or "Flush",
                "hours": 18 if src["photo"] == "18H" else 12,
                "n": src["n"] if src["n"] is not None else -1,
                "ec_lo": ec_lo,
                "ec_hi": ec_hi,
                "ppm_lo": int(ppm_lo) if ppm_lo >= 0 else -1,
                "ppm_hi": int(ppm_hi) if ppm_hi >= 0 else -1,
                "ml": ml,
            })
        out[strength] = weeks
    return out


def load_xlsx():
    ns = "{http://schemas.openxmlformats.org/spreadsheetml/2006/main}"
    with zipfile.ZipFile(XLSX) as zf:
        root = ET.fromstring(zf.read("xl/sharedStrings.xml"))
        strings = []
        for si in root.findall(f"{ns}si"):
            strings.append("".join((t.text or "") for t in si.iter(f"{ns}t")))
        sheet = ET.fromstring(zf.read("xl/worksheets/sheet1.xml"))
    cells = {}
    for cell in sheet.iter(f"{ns}c"):
        ref = cell.attrib.get("r")
        kind = cell.attrib.get("t")
        value = cell.find(f"{ns}v")
        if not ref or value is None or value.text is None:
            continue
        cells[ref] = strings[int(value.text)] if kind == "s" else value.text
    return cells


def colname(n):
    name = ""
    while n:
        n, rem = divmod(n - 1, 26)
        name = chr(65 + rem) + name
    return name


def week_cell(cells, row, week, offset):
    # Week groups start at column B (2). offset 0/1/2 = light/medium/heavy.
    col = 2 + (week - 1) * 3 + offset
    return cells.get(colname(col) + str(row), "")


def num_or_none(text):
    text = (text or "").strip()
    if text in ("", "---", "—", "-"):
        return None
    return float(text)


def parse_band(text):
    text = (text or "").strip().replace("†", "").replace("*", "")
    ambient = "ambient" in text.lower()
    text = text.replace("(ambient)", "").strip()
    if text in ("", "—", "-", "---"):
        return None
    if "-" in text:
        lo, hi = text.split("-", 1)
        return float(lo), float(hi), ambient
    value = float(text)
    return value, value, ambient


def workbook_blocks(cells):
    extras_rows = {
        "bioroot": 13,
        "diamond": 15,
        "molasses": 16,
        "mammoth": 17,
        "hydroguard": 18,
        "hygrozyme": 19,
        "maxicrop": 20,
        "yucca": 21,
    }
    extras = {name: [] for name in extras_rows}
    for week in range(1, 14):
        for name, row in extras_rows.items():
            triple = [num_or_none(week_cell(cells, row, week, i)) for i in range(3)]
            extras[name].append(triple)
    climate = []
    for week in range(1, 14):
        def band(row):
            return parse_band(week_cell(cells, row, week, 0))

        stage = week_cell(cells, 24, week, 0)
        photo = week_cell(cells, 42, week, 0)
        hours = int(photo.split("/")[0])
        item = {"stage": stage, "hours": hours}
        for key, row in (
            ("rh", 25), ("vpd", 26), ("day", 27), ("night", 28), ("root", 29),
            ("co2", 36), ("ach", 37), ("ppfd", 38), ("ppfd_co2", 39),
            ("dli", 40), ("dli_co2", 41), ("ph_hydro", 43), ("ph_coco", 44), ("ph_soil", 45),
        ):
            parsed = band(row)
            if parsed is None:
                raise SystemExit(f"missing workbook band {key} week {week}")
            item[key] = parsed
        climate.append(item)
    return extras, climate


def c_ml(value):
    if value is None:
        return "-1"
    if float(value).is_integer():
        return f"{int(value)}.0"
    return str(value)


def emit_gh(path, fn, weeks, source_note):
    lines = [
        "/* Generated by tools/gen_charts.py. Do not edit by hand. */",
        f"/* {source_note} */",
        f'#include "canopy/{path.stem}.h"',
        "",
        "static const canopy_gh_week k_weeks[CANOPY_GH_WEEKS] = {",
    ]
    for i, week in enumerate(weeks):
        ml = ", ".join(c_ml(week["ml"][k]) for k in PRODUCTS)
        stage = week["stage"].replace('"', "")
        lines.append(
            "    {"
            f'"{LABELS[i]}", "{stage}", {week["hours"]}, '
            f'{c_ml(week["n"])}, {c_ml(week["ec_lo"])}, {c_ml(week["ec_hi"])}, '
            f'{week["ppm_lo"]}, {week["ppm_hi"]}, '
            f"{{{ml}}}"
            "},"
        )
    lines += [
        "};",
        "",
        f"const canopy_gh_week *{fn}(void)",
        "{",
        "    return k_weeks;",
        "}",
        "",
    ]
    path.write_text("\n".join(lines))


def emit_header(path, fn):
    guard = "CANOPY_" + path.stem.upper() + "_H"
    path.write_text(
        f"#ifndef {guard}\n#define {guard}\n\n"
        '#include "canopy/gh_week.h"\n\n'
        f"const canopy_gh_week *{fn}(void);\n\n"
        f"#endif\n"
    )


def emit_extras(path, extras):
    names = list(extras)
    lines = [
        "/* Generated by tools/gen_charts.py from the workbook extra rows.",
        " * These rates are not on either General Hydroponics 10-part artifact.",
        " * Mycorrhizae is a transplant note and has no weekly rate.",
        " */",
        '#include "canopy/extras.h"',
        "",
        "static const double k_extra[CANOPY_EXTRA_COUNT][CANOPY_GH_WEEKS][3] = {",
    ]
    for name in names:
        rows = []
        for triple in extras[name]:
            rows.append("{" + ", ".join(c_ml(v) for v in triple) + "}")
        lines.append("    {" + ", ".join(rows) + "},")
    lines += [
        "};",
        "",
        "double canopy_extra_ml_per_gal(int extra, int strength, int week)",
        "{",
        "    if (extra < 0 || extra >= CANOPY_EXTRA_COUNT) return -1;",
        "    if (strength < 0 || strength > 2) return -1;",
        "    if (week < 1 || week > CANOPY_GH_WEEKS) return -1;",
        "    return k_extra[extra][week - 1][strength];",
        "}",
        "",
    ]
    path.write_text("\n".join(lines))


def emit_climate(path, climate):
    lines = [
        "/* Generated by tools/gen_charts.py.",
        " * Workbook targets from flora_series_weekly rows 24-45.",
        " * These are workbook targets, not a General Hydroponics or peer-reviewed optimum.",
        " */",
        '#include "canopy/workbook_climate.h"',
        "",
        "static const canopy_workbook_row k_weeks[CANOPY_GH_WEEKS] = {",
    ]
    keys = [
        "rh", "vpd", "day", "night", "root", "co2", "ach", "ppfd", "ppfd_co2",
        "dli", "dli_co2", "ph_hydro", "ph_coco", "ph_soil",
    ]
    for i, week in enumerate(climate):
        parts = [f'"{LABELS[i]}"', f'"{week["stage"]}"', str(week["hours"])]
        for key in keys:
            lo, hi, ambient = week[key]
            parts.append(c_ml(lo))
            parts.append(c_ml(hi))
            if key == "co2":
                parts.append("1" if ambient else "0")
        lines.append("    {" + ", ".join(parts) + "},")
    lines += [
        "};",
        "",
        "const canopy_workbook_row *canopy_workbook_week(int week)",
        "{",
        "    if (week < 1 || week > CANOPY_GH_WEEKS) return 0;",
        "    return &k_weeks[week - 1];",
        "}",
        "",
    ]
    path.write_text("\n".join(lines))


def pdf_as_weeks(pdf):
    out = {}
    for strength, block in pdf.items():
        weeks = []
        for i in range(13):
            ec = block["meta"]["ec"][i]
            ppm = block["meta"]["ppm"][i]
            nitrogen = block["meta"]["n"][i]
            ec_lo, ec_hi = split_range(ec) if ec else (-1.0, -1.0)
            ppm_lo, ppm_hi = split_range(ppm) if ppm else (-1.0, -1.0)
            stage = "Flush" if i == 12 else ("Ripen" if i == 11 else "")
            weeks.append({
                "stage": stage,
                "hours": 18 if i < 4 else 12,
                "n": float(nitrogen) if nitrogen is not None else -1,
                "ec_lo": ec_lo,
                "ec_hi": ec_hi,
                "ppm_lo": int(ppm_lo) if ppm_lo >= 0 else -1,
                "ppm_hi": int(ppm_hi) if ppm_hi >= 0 else -1,
                "ml": block["weeks"][i],
            })
        out[strength] = weeks
    return out


def fill_pdf_stages(pdf_weeks, program):
    for strength in pdf_weeks:
        for i, week in enumerate(pdf_weeks[strength]):
            week["stage"] = program[strength][i]["stage"]
            week["hours"] = program[strength][i]["hours"]


def check_bases(pdf_weeks, program):
    base = ["micro", "gro", "bloom", "kool", "rapid", "ripen", "kleen"]
    additive = ["cal", "flor", "armor"]
    print("BASE / EC / PPM mismatches (expect none):")
    any_base = False
    for strength in ("light", "medium", "aggressive"):
        for i in range(13):
            a = pdf_weeks[strength][i]
            b = program[strength][i]
            for key in base:
                if a["ml"][key] != b["ml"][key]:
                    any_base = True
                    print(" ", strength, i + 1, key, a["ml"][key], b["ml"][key])
            for field in ("n", "ec_lo", "ec_hi", "ppm_lo", "ppm_hi", "hours"):
                if a[field] != b[field]:
                    any_base = True
                    print(" ", strength, i + 1, field, a[field], b[field])
    if not any_base:
        print("  none")
    print("ADDITIVE mismatches:")
    for strength in ("light", "medium", "aggressive"):
        for i in range(13):
            diffs = []
            for key in additive:
                av = pdf_weeks[strength][i]["ml"][key]
                bv = program[strength][i]["ml"][key]
                if av != bv:
                    diffs.append(f"{key}: pdf={av} program={bv}")
            if diffs:
                print(f"  {strength} week {i + 1}: " + "; ".join(diffs))


def main():
    pdf = parse_pdf()
    program = program_tables()
    pdf_weeks = pdf_as_weeks(pdf)
    fill_pdf_stages(pdf_weeks, program)
    check_bases(pdf_weeks, program)
    cells = load_xlsx()
    # Workbook GH block must match the program snapshot.
    wb_rows = {"micro": 3, "gro": 4, "bloom": 5, "cal": 6, "flor": 7, "kool": 8, "rapid": 9, "ripen": 10, "armor": 11, "kleen": 12}
    print("WORKBOOK vs PROGRAM:")
    mismatch = False
    for si, strength in enumerate(("light", "medium", "aggressive")):
        for week in range(1, 14):
            for key, row in wb_rows.items():
                got = num_or_none(week_cell(cells, row, week, si))
                exp = program[strength][week - 1]["ml"][key]
                if got != exp:
                    mismatch = True
                    print(" ", strength, week, key, got, exp)
    if not mismatch:
        print("  none")
    extras, climate = workbook_blocks(cells)
    note_pdf = "Printed weekly chart GH_FeedChartFloraSeries10PartUSR_250611ae page 1. Page 2 is not used."
    note_prog = "generalhydroponics.com flora-series-10-part feed program, Delivery: Hand-mix, captured 2026-11-26."
    for strength in ("light", "medium", "aggressive"):
        emit_header(ROOT / "include/canopy" / f"gh_pdf_{strength}.h", f"canopy_gh_pdf_{strength}_table")
        emit_header(ROOT / "include/canopy" / f"gh_program_{strength}.h", f"canopy_gh_program_{strength}_table")
        emit_gh(ROOT / "src/recipe" / f"gh_pdf_{strength}.c", f"canopy_gh_pdf_{strength}_table", pdf_weeks[strength], note_pdf)
        emit_gh(ROOT / "src/recipe" / f"gh_program_{strength}.c", f"canopy_gh_program_{strength}_table", program[strength], note_prog)
    emit_extras(ROOT / "src/recipe/extras.c", extras)
    emit_climate(ROOT / "src/domain/workbook_climate.c", climate)
    (ROOT / "data").mkdir(exist_ok=True)
    (ROOT / "data/gh_program.json").write_text(json.dumps(program, indent=1) + "\n")
    (ROOT / "data/gh_pdf.json").write_text(json.dumps(pdf_weeks, indent=1) + "\n")
    (ROOT / "data/workbook_extras.json").write_text(json.dumps(extras, indent=1) + "\n")
    (ROOT / "data/workbook_climate.json").write_text(json.dumps(climate, indent=1) + "\n")
    print("wrote charts")


if __name__ == "__main__":
    main()
