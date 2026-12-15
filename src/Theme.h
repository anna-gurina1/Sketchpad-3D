#pragma once
#include "raylib.h"

// Внешний вид приложения: все цвета и размеры интерфейса.
// Светлая тема — скриншоты программы хорошо смотрятся в печатном отчёте.
struct Theme {
    //3D-сцена
    Color backgroundTop    = { 246, 247, 249, 255 };   // фон сверху (градиент)
    Color backgroundBottom = { 224, 228, 235, 255 };   // фон снизу
    Color grid             = { 200, 206, 215, 255 };   // клетки на полу
    Color objectEdges      = {   0,   0,   0,  80 };   // рёбра треугольников на объектах
    Color aabb             = { 105, 113, 126, 170 };   // каркас AABB
    Color aabbHit          = { 214,  58,  52, 255 };   // каркас AABB при коллизии
    Color collision        = { 229,  72,  68, 255 };   // подсветка объектов в коллизии
    Color selection        = { 226, 148,  16, 255 };   // рамка выбранного объекта
    Color label            = {  30,  34,  42, 255 };   // подписи A, B, C над объектами
    Color axisX = { 215,  60,  60, 255 };
    Color axisY = {  46, 158,  78, 255 };
    Color axisZ = {  48, 108, 220, 255 };

    //заголовок окна Windows (полоса сверху)
    Color titleBar         = { 243, 244, 246, 255 };   // фон полосы (точный цвет — только Windows 11)
    Color titleText        = {  30,  34,  42, 255 };   // текст названия окна

    // панель
    Color panel            = { 250, 250, 251, 255 };   // фон панели
    Color panelBorder      = { 218, 222, 228, 255 };   // линия слева от панели
    Color text             = {  28,  32,  40, 255 };   // основной текст
    Color textMuted        = { 102, 110, 122, 255 };   // заголовки разделов, подсказки
    Color textOnAccent     = { 255, 255, 255, 255 };   // текст на активной кнопке
    Color accent           = {  47, 111, 235, 255 };   // активная кнопка
    Color button           = { 238, 240, 243, 255 };
    Color buttonHover      = { 226, 230, 236, 255 };
    Color buttonBorder     = { 204, 209, 216, 255 };
    Color danger           = { 206,  44,  38, 255 };   // текст «Коллизий: N» и список пар
    Color listBackground   = { 243, 244, 246, 255 };   // фон раскрывающегося списка коллизий
    Color listFocus        = { 255, 236, 204, 255 };   // строка пары, к которой подлетела камера
    Color focusBox         = { 226, 148,  16, 255 };   // рамка вокруг этой пары в 3D-сцене
    Color scrollbar        = { 226, 230, 236, 255 };   // дорожка полосы прокрутки
    Color scrollbarThumb   = { 168, 175, 186, 255 };   // ползунок полосы прокрутки

    //размеры
    float panelWidth   = 360.0f;
    float padding      = 18.0f;    // отступ от края панели
    float buttonHeight = 38.0f;    // кнопки алгоритмов
    float smallButtonHeight = 36.0f;  // кнопки сцены
    float buttonGap    = 8.0f;     // расстояние между кнопками
    float roundness    = 0.25f;    // скругление кнопок
    float listRowHeight   = 24.0f; // высота строки в списке коллизий
    int   listVisibleRows = 8;     // сколько строк списка видно без прокрутки
    float checkboxSize    = 20.0f; // размер квадратика флажка

    // шрифт
    float titleSize   = 28.0f;     // «Sketchpad 3D»
    float sectionSize = 19.0f;     // заголовки разделов
    float textSize    = 20.0f;     // обычный текст
    float hintSize    = 17.0f;     // подсказки внизу
    float labelSize   = 22.0f;     // подписи над объектами
};

inline Theme theme; 