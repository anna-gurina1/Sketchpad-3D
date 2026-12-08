# -*- coding: utf-8 -*-
"""Генератор учебной BIM-модели здания в формате OBJ для Sketchpad 3D.

Каркас (колонны, балки, плиты, стены) и инженерные сети (воздуховоды, трубы,
кабельные лотки) по сетке осей. Каждый элемент — отдельная группа «o» с именем,
как при выгрузке из BIM-программ. Элементы стоят с зазором 5 мм, поэтому
в правильной модели коллизий нет; несколько ошибок проектирования добавлены
специально (как их находит проверка коллизий в Navisworks):
  этаж 2 — воздуховод по оси Б поднят и проходит сквозь балки;
  этаж 3 — участок воздуховода по оси В опущен и пересекает трубы;
  этаж 4 — стояк трубы сдвинут на ось колонн и проходит сквозь колонны;
  этаж 5 — кабельный лоток поднят в зону балок.

Запуск: python make_building.py [число_этажей] [путь_к_obj]
"""
import math
import sys

FLOORS = int(sys.argv[1]) if len(sys.argv) > 1 else 8
OUT = sys.argv[2] if len(sys.argv) > 2 else "building.obj"

H = 3.6                      # высота этажа, м
STEP = 6.0                   # шаг осей, м
NX, NY = 13, 6               # оси 1–13 по X и А–Е по Y
XS = [i * STEP for i in range(NX)]
YS = [j * STEP for j in range(NY)]
LET = "АБВГДЕ"
GAP = 0.005                  # зазор между элементами, 5 мм
SLAB = 0.25                  # толщина плиты
COL = 0.4                    # сечение колонны
BEAM_W, BEAM_H = 0.3, 0.6    # сечение балки

out = []
vcount = 0


def box(name, x0, x1, y0, y1, z0, z1):
    """Прямоугольный параллелепипед. Координаты Z-вверх, в файл пишется Y-вверх."""
    global vcount
    out.append(f"o {name}")
    pts = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
    for x, y, z in pts:
        out.append(f"v {x:.4f} {z:.4f} {-y:.4f}")
    b = vcount
    faces = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    for f in faces:
        out.append("f " + " ".join(str(b + i + 1) for i in f))
    vcount += 8


def pipe(name, axis, a0, a1, c1, c2, r, sides=8):
    """Труба — восьмиугольная призма вдоль оси X или Y; c1, c2 — координаты центра сечения."""
    global vcount
    out.append(f"o {name}")
    ring = [(c1 + r * math.cos(2 * math.pi * k / sides), c2 + r * math.sin(2 * math.pi * k / sides)) for k in range(sides)]
    for a in (a0, a1):
        for u, z in ring:
            x, y = (a, u) if axis == "x" else (u, a)
            out.append(f"v {x:.4f} {z:.4f} {-y:.4f}")
    b = vcount + 1
    for k in range(sides):
        k2 = (k + 1) % sides
        out.append(f"f {b + k} {b + k2} {b + sides + k2} {b + sides + k}")
    out.append("f " + " ".join(str(b + k) for k in range(sides)))
    out.append("f " + " ".join(str(b + sides + k) for k in reversed(range(sides))))
    vcount += 2 * sides


late = []   # плиты и стены пишутся в конце: они полупрозрачные и рисуются последними

for f in range(FLOORS):
    e = f + 1
    z0 = f * H + SLAB                 # верх плиты этажа
    top = (f + 1) * H                 # низ плиты следующего этажа
    # колонны
    for i, x in enumerate(XS):
        for j, y in enumerate(YS):
            box(f"Колонна {i + 1}{LET[j]} э{e}", x - COL / 2, x + COL / 2, y - COL / 2, y + COL / 2, z0 + GAP, top - GAP)
    # балки между колоннами
    bz0, bz1 = top - BEAM_H, top - GAP
    for j, y in enumerate(YS):
        for i in range(NX - 1):
            box(f"Балка {LET[j]}{i + 1}-{i + 2} э{e}", XS[i] + COL / 2 + GAP, XS[i + 1] - COL / 2 - GAP,
                y - BEAM_W / 2, y + BEAM_W / 2, bz0, bz1)
    for i, x in enumerate(XS):
        for j in range(NY - 1):
            box(f"Балка {i + 1}{LET[j]}-{LET[j + 1]} э{e}", x - BEAM_W / 2, x + BEAM_W / 2,
                YS[j] + COL / 2 + GAP, YS[j + 1] - COL / 2 - GAP, bz0, bz1)
    # воздуховоды вдоль X посередине пролётов, под балками; участки по 6 м
    for k in range(NY - 1):
        yc = YS[k] + STEP / 2
        dz1 = bz0 - 0.05
        if e == 2 and k == 1:
            dz1 = top - 0.2                       # ОШИБКА: поднят в зону балок
        for i in range(NX - 1):
            d1 = dz1
            d0 = d1 - 0.4
            if e == 3 and k == 2 and 3 <= i <= 5:
                d0, d1 = top - 1.35, top - 0.95   # ОШИБКА: участки опущены к трубам
            box(f"Воздуховод {k + 1}.{i + 1} э{e}", XS[i] + GAP, XS[i + 1] - GAP, yc - 0.3, yc + 0.3, d0, d1)
    # трубы вдоль Y посередине пролётов, ниже воздуховодов
    for k in range(NX - 1):
        xc = XS[k] + STEP / 2
        if e == 4 and k == 4:
            xc = XS[k]                            # ОШИБКА: стояк на оси колонн
        zc = top - 1.25
        for j in range(NY - 1):
            pipe(f"Труба {k + 1}.{j + 1} э{e}", "y", YS[j] + GAP, YS[j + 1] - GAP, xc, zc, 0.075)
    # кабельные лотки вдоль X
    for k, yc in enumerate((YS[0] + 4.5, YS[2] + 4.5, YS[4] + 4.5)):
        tz0, tz1 = top - 1.0, top - 0.9
        if e == 5 and k == 1:
            tz0, tz1 = top - 0.45, top - 0.35     # ОШИБКА: лоток в зоне балок
        for i in range(NX - 1):
            box(f"Лоток {k + 1}.{i + 1} э{e}", XS[i] + GAP, XS[i + 1] - GAP, yc - 0.2, yc + 0.2, tz0, tz1)
    # наружные стены по пролётам (снаружи колонн)
    for i in range(NX - 1):
        for y0, y1, s in ((-0.45, -0.25, "А"), (YS[-1] + 0.25, YS[-1] + 0.45, "Е")):
            late.append(("box", f"Стена {s}{i + 1}-{i + 2} э{e}", XS[i] + GAP, XS[i + 1] - GAP, y0, y1, z0 + GAP, top - GAP))
    for j in range(NY - 1):
        for x0, x1, s in ((-0.45, -0.25, "1"), (XS[-1] + 0.25, XS[-1] + 0.45, str(NX))):
            late.append(("box", f"Стена {s}{LET[j]}-{LET[j + 1]} э{e}", x0, x1, YS[j] + GAP, YS[j + 1] - GAP, z0 + GAP, top - GAP))

for f in range(FLOORS + 1):
    late.append(("box", f"Плита э{f + 1}" if f < FLOORS else "Плита покрытия",
                 -0.5, XS[-1] + 0.5, -0.5, YS[-1] + 0.5, f * H, f * H + SLAB))

for item in late:
    box(*item[1:])

with open(OUT, "w", encoding="utf-8", newline="\n") as fo:
    fo.write(f"# Учебная BIM-модель: {FLOORS} этажей, сетка осей {NX}x{NY}, шаг {STEP} м\n")
    fo.write("\n".join(out) + "\n")
print(OUT, "объектов:", sum(1 for s in out if s.startswith("o ")))
