# -*- coding: utf-8 -*-
"""Генератор игровой сцены («уровень» из игры) в формате OBJ для Sketchpad 3D.

Противоположность BIM-модели здания: здесь все объекты примерно одного
размера (0,5–4 м) и разбросаны по площадке равномерно — ящики, бочки,
деревья, камни, секции забора, фонари и персонажи. Пустоты под землю нет:
в играх земля обычно обрабатывается отдельно (карта высот), а не как объект.

Объекты стоят на сетке клеток со случайным сдвигом, поэтому почти не
касаются друг друга. Несколько «багов» добавлено специально — персонажи,
которые застряли в ящиках, деревьях и заборах (как в отладке физики игры).

Запуск: python make_game_scene.py [сторона_площадки_м] [путь_к_obj]
"""
import math
import random
import sys

SIZE = float(sys.argv[1]) if len(sys.argv) > 1 else 170.0
OUT = sys.argv[2] if len(sys.argv) > 2 else "game_level.obj"
CELL = 3.0              # шаг сетки расстановки, м
FILL = 0.95             # доля занятых клеток
STUCK = 40              # сколько персонажей «застряло» в других объектах

random.seed(7)
out = []
vcount = 0


def box(name, x0, x1, y0, y1, z0, z1, new_object=True):
    """Параллелепипед. Координаты Z-вверх, в файл пишется Y-вверх."""
    global vcount
    if new_object:
        out.append(f"o {name}")
    for z in (z0, z1):
        for y in (y0, y1):
            for x in (x0, x1):
                out.append(f"v {x:.4f} {z:.4f} {-y:.4f}")
    b = vcount
    for f in [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]:
        out.append("f " + " ".join(str(b + i + 1) for i in f))
    vcount += 8


def prism(name, cx, cy, z0, z1, r, sides=8, new_object=True):
    """Вертикальная многоугольная призма (бочка, ствол, столб)."""
    global vcount
    if new_object:
        out.append(f"o {name}")
    ring = [(cx + r * math.cos(2 * math.pi * k / sides), cy + r * math.sin(2 * math.pi * k / sides)) for k in range(sides)]
    for z in (z0, z1):
        for x, y in ring:
            out.append(f"v {x:.4f} {z:.4f} {-y:.4f}")
    b = vcount + 1
    for k in range(sides):
        k2 = (k + 1) % sides
        out.append(f"f {b + k} {b + k2} {b + sides + k2} {b + sides + k}")
    out.append("f " + " ".join(str(b + k) for k in reversed(range(sides))))
    out.append("f " + " ".join(str(b + sides + k) for k in range(sides)))
    vcount += 2 * sides


counts = {}


def nm(kind):
    counts[kind] = counts.get(kind, 0) + 1
    return f"{kind} {counts[kind]}"


def crate(x, y):
    s = random.uniform(0.8, 1.3) / 2
    box(nm("Ящик"), x - s, x + s, y - s, y + s, 0, 2 * s)


def barrel(x, y):
    prism(nm("Бочка"), x, y, 0, 0.95, 0.32)


def tree(x, y):
    h = random.uniform(3.0, 4.5)
    name = nm("Дерево")
    prism(name, x, y, 0, h * 0.55, 0.2)                       # ствол
    c = random.uniform(0.9, 1.3)
    box(name, x - c, x + c, y - c, y + c, h * 0.45, h, new_object=False)   # крона


def rock(x, y):
    a, b, h = random.uniform(0.6, 1.4), random.uniform(0.6, 1.4), random.uniform(0.5, 1.2)
    box(nm("Камень"), x - a / 2, x + a / 2, y - b / 2, y + b / 2, 0, h)


def fence(x, y):
    name = nm("Забор")
    if random.random() < 0.5:
        box(name, x - 1.2, x + 1.2, y - 0.06, y + 0.06, 0, 1.1)
    else:
        box(name, x - 0.06, x + 0.06, y - 1.2, y + 1.2, 0, 1.1)


def lamp(x, y):
    prism(nm("Фонарь"), x, y, 0, 3.5, 0.08, sides=6)


def npc(x, y, kind="Персонаж"):
    name = nm(kind)
    box(name, x - 0.22, x + 0.22, y - 0.15, y + 0.15, 0.9, 1.75)   # туловище и голова
    box(name, x - 0.2, x + 0.2, y - 0.12, y + 0.12, 0, 0.9, new_object=False)  # ноги


KINDS = [(crate, 26), (barrel, 16), (tree, 18), (rock, 14), (fence, 10), (lamp, 4), (npc, 12)]
TOTAL_W = sum(w for _, w in KINDS)


def pick():
    r = random.uniform(0, TOTAL_W)
    for f, w in KINDS:
        r -= w
        if r <= 0:
            return f
    return KINDS[-1][0]


n = int(SIZE / CELL)
placed = []   # (функция, x, y) — для «застрявших» персонажей
for i in range(n):
    for j in range(n):
        if random.random() > FILL:
            continue
        # центр клетки со сдвигом не больше 0,15 м — соседи не касаются
        x = (i + 0.5) * CELL + random.uniform(-0.15, 0.15)
        y = (j + 0.5) * CELL + random.uniform(-0.15, 0.15)
        f = pick()
        f(x, y)
        placed.append((f.__name__, x, y))

# «Баги»: персонажи, застрявшие внутри ящиков, деревьев и заборов
targets = [p for p in placed if p[0] in ("crate", "tree", "fence")]
for name, x, y in random.sample(targets, min(STUCK, len(targets))):
    npc(x + random.uniform(-0.2, 0.2), y + random.uniform(-0.2, 0.2), "Застрявший персонаж")

with open(OUT, "w", encoding="utf-8") as fh:
    fh.write("# Sketchpad 3D — игровая сцена: объекты одного масштаба, равномерно по площадке\n")
    fh.write("\n".join(out) + "\n")

objs = sum(counts.values())
print(f"{OUT}: {objs} объектов, площадка {SIZE:.0f}x{SIZE:.0f} м")
print(", ".join(f"{k}: {v}" for k, v in counts.items()))
