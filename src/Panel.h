#pragma once
#include <string>
#include <vector>
#include "raylib.h"
#include "Renderer.h"
#include "Scene.h"
#include "CollisionDetector.h"
#include "Theme.h"

// Что показать на панели справа
struct PanelState
{
    std::vector<std::string> algorithms; // названия алгоритмов
    int activeAlgorithm = -1;
    bool hasMeasurement = false; // замер есть только после нажатия кнопки
    AlgorithmMetrics measured;   // результаты последнего замера
    int objectCount = 0;
    std::vector<CollisionPair> liveCollisions; // текущие коллизии (каждый кадр)
    const Scene *scene = nullptr;
    int selected = -1;
    bool showAABB = true;
    std::string sceneInfo;          // что загружено из OBJ (или текст ошибки)
    std::string saveInfo;           // что сохранено последним (или текст ошибки)
    std::string saveDir;            // в какую папку
    double frameMs = 0;             // сколько занимает поиск коллизий в каждом кадре (сглажено)
    double narrowMs = 0;            // сколько занимает точная проверка по треугольникам (сглажено)
    int boxPairs = 0;               // сколько пар отобрано по AABB до точной проверки
    bool gameActive = false;        // открыта игровая сцена с движением
    bool gamePaused = false;
    int gameSize = 2;               // арена gameSize×gameSize секторов
    int focusA = -1, focusB = -1; // пара, к которой подлетела камера (подсвечивается в списке)
};

// Что нажали на панели в этом кадре
struct PanelActions
{
    int algorithmClicked = -1;
    bool loadTestScene = false;
    bool loadBuilding = false;     // нажали «Здание (OBJ)»
    bool loadGame = false;         // нажали «Игровая сцена (движение)»
    bool togglePause = false;      // пауза / продолжить игровую сцену
    bool saveObj = false;          // сохранить модель в OBJ
    bool saveReport = false;       // сохранить отчёт о коллизиях в CSV
    int gameSize = 0;              // выбран размер арены (1–3), 0 — не меняли
    bool generateScene = false;    // нажали «Создать сцену»
    RandomSceneParams sceneParams; // с какими параметрами создать
    bool toggleAABB = false;
    int focusPair = -1; // щёлкнули по строке списка — номер пары в liveCollisions
};

class Panel
{
public:
    float width = theme.panelWidth;
    Rectangle Area() const; // прямоугольник панели на экране
    PanelActions Draw(const Renderer &r, const PanelState &s);

private:
    bool Button(const Renderer &r, Rectangle rc, const std::string &label, bool active) const;
    bool Checkbox(const Renderer &r, float x, float y, float w, const std::string &label, bool checked) const;

    // настройки генератора случайной сцены (запоминаются между кадрами)
    static constexpr int MAX_OBJECTS_INPUT = 20000;    // больше — полный перебор будет идти секундами
    std::string genCountText = "1000";                 // количество объектов, как его ввели в поле
    bool countEditing = false;                         // в поле сейчас вводят число
    bool NumberField(const Renderer &r, Rectangle rc); // возвращает true, если нажали Enter
    bool genClustered = false;                         // скоплениями
    bool genLarge = false;                             // преимущественно крупные
    bool genSparse = false;                            // раскиданы реже
    bool genStretched = false;                         // область вытянута вдоль Y

    // раскрывающийся список коллизий с прокруткой; возвращает y под списком
    // строки списка — ссылки: щелчок по паре отправляет к ней камеру (PanelActions::focusPair)
    float DrawCollisionList(const Renderer &r, const PanelState &s, PanelActions &a, float x, float y, float w);
    int pressedRow = -1; // строка, на которой нажали кнопку мыши
    bool linkHover = false;
    bool textHover = false;
    int currentCursor = MOUSE_CURSOR_DEFAULT;
    float panelScroll = 0.0f;
    bool wheelOverList = false;
    bool listOpen = false;
    float listScroll = 0.0f;
    bool draggingThumb = false;
    float dragStartMouseY = 0.0f;
    float dragStartScroll = 0.0f;
};
