#include "Panel.h"
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstdlib>

// Обрезает строку до ширины maxW, добавляя «...» (по целым символам UTF-8)
static std::string Fit(const Renderer &r, const std::string &s, float size, float maxW)
{
    if (r.TextWidth(s, size) <= maxW)
        return s;
    std::string t = s;
    while (!t.empty() && r.TextWidth(t + "...", size) > maxW)
    {
        while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) // хвостовые байты символа
            t.pop_back();
        if (!t.empty())
            t.pop_back(); // первый байт символа
    }
    return t + "...";
}

Rectangle Panel::Area() const
{
    return {GetScreenWidth() - width, 0, width, (float)GetScreenHeight()};
}

bool Panel::Button(const Renderer &r, Rectangle rc, const std::string &label, bool active) const
{
    bool hover = CheckCollisionPointRec(GetMousePosition(), rc);
    Color bg = active ? theme.accent : (hover ? theme.buttonHover : theme.button);
    DrawRectangleRounded(rc, theme.roundness, 6, bg);
    DrawRectangleRoundedLinesEx(rc, theme.roundness, 6, 1.0f, active ? theme.accent : theme.buttonBorder);
    float tw = r.TextWidth(label, theme.textSize);
    r.Text(label, rc.x + (rc.width - tw) / 2, rc.y + (rc.height - theme.textSize) / 2, theme.textSize, active ? theme.textOnAccent : theme.text);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

// Флажок: квадратик с галочкой и подпись справа. Возвращает true, если по нему щёлкнули.
bool Panel::Checkbox(const Renderer &r, float x, float y, float w, const std::string &label, bool checked) const
{
    const float s = theme.checkboxSize;
    Rectangle row = {x, y, w, s + 4}; // кликабельна вся строка, не только квадратик
    bool hover = CheckCollisionPointRec(GetMousePosition(), row);
    Rectangle box = {x, y + 2, s, s};

    DrawRectangleRounded(box, 0.3f, 6, checked ? theme.accent : (hover ? theme.buttonHover : theme.button));
    DrawRectangleRoundedLinesEx(box, 0.3f, 6, 1.0f, checked ? theme.accent : theme.buttonBorder);
    if (checked)
    { // галочка из двух отрезков
        DrawLineEx({box.x + s * 0.22f, box.y + s * 0.52f}, {box.x + s * 0.42f, box.y + s * 0.72f}, 2.5f, theme.textOnAccent);
        DrawLineEx({box.x + s * 0.42f, box.y + s * 0.72f}, {box.x + s * 0.78f, box.y + s * 0.30f}, 2.5f, theme.textOnAccent);
    }
    r.Text(label, x + s + 10, y + 2 + (s - theme.textSize) / 2, theme.textSize, hover ? theme.text : theme.textMuted);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

// Поле ввода количества объектов: щелчок — начать ввод, цифры и Backspace — изменить,
// Enter — создать сцену (возвращает true). Щелчок мимо поля заканчивает ввод.
bool Panel::NumberField(const Renderer &r, Rectangle rc)
{
    const float T = theme.textSize;
    Vector2 m = GetMousePosition();
    bool hover = CheckCollisionPointRec(m, rc);
    if (hover)
        textHover = true;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        countEditing = hover;

    bool enter = false;
    if (countEditing)
    {
        int ch = GetCharPressed();
        while (ch > 0)
        {
            if (ch >= '0' && ch <= '9' && genCountText.size() < 5)
            {
                if (genCountText == "0")
                    genCountText.clear(); // без ведущего нуля
                genCountText.push_back((char)ch);
            }
            ch = GetCharPressed();
        }
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !genCountText.empty())
            genCountText.pop_back();
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
            enter = true;
    }

    DrawRectangleRounded(rc, theme.roundness, 6, countEditing ? theme.listBackground : (hover ? theme.buttonHover : theme.button));
    DrawRectangleRoundedLinesEx(rc, theme.roundness, 6, countEditing ? 2.0f : 1.0f,
                                countEditing ? theme.accent : theme.buttonBorder);
    float ty = rc.y + (rc.height - T) / 2 - 1;
    r.Text(genCountText, rc.x + 12, ty, T, theme.text);
    if (countEditing && fmod(GetTime(), 1.0) < 0.5) // мигающий курсор
    {
        float cx = rc.x + 12 + r.TextWidth(genCountText, T) + 2;
        DrawLineEx({cx, ty + 2}, {cx, ty + T}, 2.0f, theme.text);
    }
    return enter;
}

float Panel::DrawCollisionList(const Renderer &r, const PanelState &s, PanelActions &a, float x, float y, float w)
{
    const float rowH = theme.listRowHeight;
    const float T = theme.textSize - 1;
    const int n = (int)s.liveCollisions.size();
    const int visible = std::min(n, theme.listVisibleRows);

    Rectangle box = {x, y, w, visible * rowH + 8}; // окно списка
    const float viewH = box.height - 8;            // видимая высота строк
    const float maxScroll = std::max(0.0f, n * rowH - viewH);

    // полоса прокрутки справа: дорожка и ползунок
    const float track = viewH;
    const float thumbH = maxScroll > 0 ? std::max(24.0f, track * viewH / (n * rowH)) : track;
    Rectangle trackRc = {box.x + box.width - 10, box.y + 4, 6, track};

    // ввод: колесо мыши над списком и перетаскивание ползунка
    Vector2 m = GetMousePosition();
    if (CheckCollisionPointRec(m, box))
    {
        listScroll -= GetMouseWheelMove() * rowH * 3;
        wheelOverList = true; // колесо крутит список, а не всю панель
    }

    float thumbY = trackRc.y + (maxScroll > 0 ? (track - thumbH) * (listScroll / maxScroll) : 0);
    Rectangle thumbHit = {trackRc.x - 4, thumbY, trackRc.width + 8, thumbH}; // чуть шире, чтобы легче попасть
    if (maxScroll > 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(m, thumbHit))
    {
        draggingThumb = true;
        dragStartMouseY = m.y;
        dragStartScroll = listScroll;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT))
        draggingThumb = false;
    if (draggingThumb && track > thumbH)
        listScroll = dragStartScroll + (m.y - dragStartMouseY) * maxScroll / (track - thumbH);

    listScroll = std::clamp(listScroll, 0.0f, maxScroll); // список мог стать короче
    thumbY = trackRc.y + (maxScroll > 0 ? (track - thumbH) * (listScroll / maxScroll) : 0);

    // отрисовка: фон, затем только видимые строки
    DrawRectangleRounded(box, 0.06f, 6, theme.listBackground);
    BeginScissorMode((int)box.x, (int)(box.y + 4), (int)box.width, (int)viewH);
    int first = (int)(listScroll / rowH);
    for (int i = first; i < n && i <= first + visible; i++)
    {
        float ry = box.y + 4 + i * rowH - listScroll;
        const CollisionPair &p = s.liveCollisions[i];

        // строка — ссылка: подсветка при наведении, щелчок отправляет камеру к паре
        Rectangle row = {box.x + 4, ry, box.width - 20, rowH};   // без полосы прокрутки
        bool inView = m.y >= box.y + 4 && m.y < box.y + 4 + viewH;
        bool hover = inView && !draggingThumb && CheckCollisionPointRec(m, row);
        bool focused = (p.a == s.focusA && p.b == s.focusB);
        if (focused || hover)
            DrawRectangleRounded(row, 0.3f, 6, focused ? theme.listFocus : theme.buttonHover);
        if (hover)
        {
            linkHover = true;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                pressedRow = i;
            if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && pressedRow == i)
                a.focusPair = i;
        }

        std::string pairName = Fit(r, s.scene->objects[p.a].name + " – " + s.scene->objects[p.b].name,
                                   T, box.width - 56 - 24); // длинные имена (модели OBJ) обрезаются
        r.Text(std::to_string(i + 1) + ".", x + 10, ry + 2, T, theme.textMuted);
        r.Text(pairName, x + 56, ry + 2, T, theme.danger);
        if (hover) // подчёркивание, как у ссылки
        {
            float tw = r.TextWidth(pairName, T);
            DrawLineEx({x + 56, ry + T + 3}, {x + 56 + tw, ry + T + 3}, 1.5f, theme.danger);
        }
    }
    EndScissorMode();
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        pressedRow = -1;

    if (maxScroll > 0)
    {
        DrawRectangleRounded(trackRc, 1.0f, 4, theme.scrollbar);
        DrawRectangleRounded({trackRc.x, thumbY, trackRc.width, thumbH}, 1.0f, 4,
                             draggingThumb ? theme.textMuted : theme.scrollbarThumb);
    }
    return box.y + box.height + 6;
}

static std::string Fmt(const char *f, double v)
{
    char b[64];
    snprintf(b, sizeof b, f, v);
    return b;
}
static std::string FmtLL(long long v) { return std::to_string(v); }

PanelActions Panel::Draw(const Renderer &r, const PanelState &s)
{
    PanelActions a;
    linkHover = false;
    textHover = false;
    wheelOverList = false;
    Rectangle area = Area();
    DrawRectangleRec(area, theme.panel);
    DrawLine((int)area.x, 0, (int)area.x, (int)area.height, theme.panelBorder);

    const Color ink = theme.text, muted = theme.textMuted;
    const float S = theme.sectionSize, T = theme.textSize, H = theme.hintSize;
    const float bh = theme.buttonHeight, sbh = theme.smallButtonHeight, gap = theme.buttonGap;
    // если содержимое не помещается по высоте, панель прокручивается колесом мыши
    float x = area.x + theme.padding, y = 16 - panelScroll, w = width - 2 * theme.padding;

    r.Text("Sketchpad 3D", x, y, theme.titleSize, ink);
    y += 40;

    // алгоритмы
    r.Text("Алгоритм поиска коллизий", x, y, S, muted);
    y += 28;
    for (int i = 0; i < (int)s.algorithms.size(); i++)
    {
        if (Button(r, {x, y, w, bh}, s.algorithms[i], i == s.activeAlgorithm))
            a.algorithmClicked = i;
        y += bh + gap;
    }

    // результаты замера
    y += 6;
    r.Text("Последний замер", x, y, S, muted);
    y += 28;
    if (!s.hasMeasurement)
    {
        r.Text("Нажмите на алгоритм,", x, y, S, ink);
        y += 24;
        r.Text("чтобы выполнить проверку", x, y, S, ink);
        y += 34;
    }
    else
    {
        r.Text("Время:  " + Fmt("%.4f", s.measured.timeMs) + " мс", x, y, T, ink);
        y += 26;
        r.Text("Тестов AABB:  " + FmtLL(s.measured.aabbTests), x, y, T, ink);
        y += 26;
        r.Text("Пар-кандидатов:  " + FmtLL(s.measured.candidatePairs), x, y, T, ink);
        y += 34;
    }

    // текущее состояние (обновляется каждый кадр)
    r.Text("Сейчас", x, y, S, muted);
    y += 28;
    r.Text("Объектов:  " + std::to_string(s.objectCount), x, y, T, ink);
    y += 26;
    if (s.frameMs > 0)
    {
        // время выбранного алгоритма в каждом кадре — видно, как он справляется с движением
        r.Text(TextFormat("Поиск за кадр:  %.2f мс", s.frameMs), x, y, T, ink);
        y += 26;
        // точная проверка: из пар с пересекающимися коробками остаются только настоящие пересечения
        r.Text(TextFormat("Точная проверка:  %.2f мс", s.narrowMs), x, y, T, ink);
        y += 24;
        r.Text(TextFormat("пар с пересечением AABB: %d", s.boxPairs), x, y, H, muted);
        y += 24;
    }
    Color hitColor = s.liveCollisions.empty() ? ink : theme.danger;
    r.Text("Коллизий:  " + std::to_string(s.liveCollisions.size()), x, y, T, hitColor);
    if (!s.liveCollisions.empty())
    {
        // кнопка справа от счётчика раскрывает и скрывает список
        const float bw = 110;
        if (Button(r, {x + w - bw, y - 4, bw, 28}, listOpen ? "Скрыть" : "Список", listOpen))
            listOpen = !listOpen;
    }
    y += 32;
    if (listOpen && !s.liveCollisions.empty() && s.scene)
        y = DrawCollisionList(r, s, a, x, y, w);
    y += 10;

    // сцена
    r.Text("Сцена", x, y, S, muted);
    y += 28;
    if (Button(r, {x, y, w, sbh}, "Тестовая сцена A–F", false))
        a.loadTestScene = true;
    y += sbh + gap;
    if (Button(r, {x, y, w, sbh}, "Здание из OBJ (BIM-модель)", false))
        a.loadBuilding = true;
    y += sbh + gap;
    if (Button(r, {x, y, w, sbh}, "Игровая сцена (движение)", s.gameActive))
        a.loadGame = true;
    y += sbh + gap;
    {
        // размер арены: 1x1 — около 800 объектов, 2x2 — около 2 500, 3x3 — около 5 300
        r.Text("Арена:", x, y + (sbh - T) / 2 - 1, T, ink);
        const float lw = 80, bw3 = (w - lw - 2 * gap) / 3;
        for (int k = 1; k <= 3; k++)
        {
            std::string label = std::to_string(k) + "x" + std::to_string(k);
            if (Button(r, {x + lw + (k - 1) * (bw3 + gap), y, bw3, sbh}, label, s.gameActive && s.gameSize == k))
            {
                a.loadGame = true;
                a.gameSize = k;
            }
        }
        y += sbh + gap;
    }
    if (s.gameActive)
    {
        if (Button(r, {x, y, w, sbh}, s.gamePaused ? "Продолжить (пробел)" : "Пауза (пробел)", s.gamePaused))
            a.togglePause = true;
        y += sbh + gap;
    }
    y += 4 - gap;
    r.Text("или перетащите файл .obj в окно", x, y, H, muted);
    y += 22;
    if (!s.sceneInfo.empty())
    {
        r.Text(Fit(r, s.sceneInfo, H, w), x, y, H, ink);
        y += 22;
    }
    y += 6;

    // сохранение: модель после перемещения деталей и отчёт о коллизиях
    {
        const float half = (w - gap) / 2;
        if (Button(r, {x, y, half, sbh}, "Сохранить OBJ", false))
            a.saveObj = true;
        if (Button(r, {x + half + gap, y, half, sbh}, "Отчёт CSV", false))
            a.saveReport = true;
        y += sbh + 4;
        if (!s.saveInfo.empty())
        {
            r.Text(Fit(r, s.saveInfo, H, w), x, y, H, ink);
            y += 20;
            if (!s.saveDir.empty())
            {
                r.Text(Fit(r, s.saveDir, H, w), x, y, H, muted);
                y += 20;
            }
        }
        y += 8;
    }

    // случайная сцена: количество (вводится вручную), флажки и кнопка «Создать»
    r.Text("Случайная сцена", x, y, S, muted);
    y += 26;
    r.Text("Объектов:", x, y + (sbh - T) / 2 - 1, T, ink);
    const float fieldX = x + 110, fieldW = 120;
    bool enterPressed = NumberField(r, {fieldX, y, fieldW, sbh});
    r.Text("1 – " + std::to_string(MAX_OBJECTS_INPUT), fieldX + fieldW + 12, y + (sbh - H) / 2, H, muted);
    y += sbh + gap + 2;
    if (Checkbox(r, x, y, w, "Скоплениями (неравномерно)", genClustered))
        genClustered = !genClustered;
    y += theme.checkboxSize + 12;
    if (Checkbox(r, x, y, w, "Преимущественно крупные", genLarge))
        genLarge = !genLarge;
    y += theme.checkboxSize + 12;
    if (Checkbox(r, x, y, w, "Раскиданы (реже в 2,5 раза)", genSparse))
        genSparse = !genSparse;
    y += theme.checkboxSize + 12;
    if (Checkbox(r, x, y, w, "Вытянуто вдоль Y (узко по X)", genStretched))
        genStretched = !genStretched;
    y += theme.checkboxSize + 14;
    if (Button(r, {x, y, w, sbh}, "Создать сцену", false) || enterPressed)
    {
        // пустое поле, 0 или слишком большое число приводим к допустимому диапазону
        int count = genCountText.empty() ? 1 : std::atoi(genCountText.c_str());
        count = std::clamp(count, 1, MAX_OBJECTS_INPUT);
        genCountText = std::to_string(count);
        countEditing = false;
        a.generateScene = true;
        a.sceneParams.count = count;
        a.sceneParams.clustered = genClustered;
        a.sceneParams.largeObjects = genLarge;
        a.sceneParams.sparse = genSparse;
        a.sceneParams.stretchedY = genStretched;
    }
    y += sbh + gap + 10;

    // отображение
    if (Checkbox(r, x, y, w, "Показывать AABB", s.showAABB))
        a.toggleAABB = true;
    y += theme.checkboxSize + 24;

    // выбранный объект
    if (s.scene && s.selected >= 0)
    {
        const SceneObject &o = s.scene->objects[s.selected];
        r.Text("Выбран: " + o.name, x, y, T, ink);
        y += 26;
        r.Text("(" + Fmt("%.1f", o.position.x) + "; " + Fmt("%.1f", o.position.y) + "; " + Fmt("%.1f", o.position.z) + ")", x, y, S, muted);
        y += 32;
    }

    // подсказка внизу
    float hy = area.height - 118;
    if (hy < y + 6)
        hy = y + 6; // на маленьком окне не наезжать на текст
    r.Text("ЛКМ — выбрать и перетащить объект", x, hy, H, muted);
    r.Text("Q / E — поднять / опустить объект", x, hy + 22, H, muted);
    r.Text("ПКМ — вращать камеру, колесо — зум", x, hy + 44, H, muted);
    r.Text("Средняя кнопка — сдвиг камеры", x, hy + 66, H, muted);
    float fy = area.height - 28;
    if (fy < hy + 90)
        fy = hy + 90; // FPS не наезжает на подсказки
    r.Text(std::to_string(GetFPS()) + " FPS", x, fy, H, muted);

    // прокрутка панели: высота содержимого считается без учёта сдвига
    const float contentH = fy + 28 + panelScroll;
    const float maxScroll = std::max(0.0f, contentH - area.height);
    if (!wheelOverList && CheckCollisionPointRec(GetMousePosition(), area))
        panelScroll -= GetMouseWheelMove() * 40.0f;
    panelScroll = std::clamp(panelScroll, 0.0f, maxScroll);
    if (maxScroll > 0)
    {
        // тонкая полоса у правого края показывает, что панель можно прокрутить
        const float thumbH = std::max(40.0f, area.height * area.height / contentH);
        const float thumbY = (area.height - thumbH) * (panelScroll / maxScroll);
        DrawRectangleRounded({area.x + width - 6, 0, 4, area.height}, 1.0f, 4, theme.scrollbar);
        DrawRectangleRounded({area.x + width - 6, thumbY, 4, thumbH}, 1.0f, 4, theme.scrollbarThumb);
    }

    // курсор: «рука» над строкой-ссылкой, «I» над полем ввода, иначе обычная стрелка
    int wantCursor = linkHover ? MOUSE_CURSOR_POINTING_HAND : (textHover ? MOUSE_CURSOR_IBEAM : MOUSE_CURSOR_DEFAULT);
    if (wantCursor != currentCursor)
    {
        SetMouseCursor(wantCursor);
        currentCursor = wantCursor;
    }
    return a;
}
