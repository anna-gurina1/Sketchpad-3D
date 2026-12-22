#include <algorithm>
#include <chrono>
#include <iostream>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <vector>
#include "raylib.h"
#include "Scene.h"
#include "Renderer.h"
#include "Panel.h"
#include "OrbitCamera.h"
#include "Tests.h"
#include "Theme.h"
#include "WindowStyle.h"
#include "BruteForceDetector.h"
#include "UniformGridDetector.h"
#include "OctreeDetector.h"
#include "BVHDetector.h"
#include "SweepAndPruneDetector.h"
#include "ObjImporter.h"
#include "GameScene.h"
#include "NarrowPhase.h"
#include <string>

int main()
{
#ifdef _WIN32
    std::system("chcp 65001 > nul");   // русские буквы в консоли 
#endif
    RunAllTests();

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "Sketchpad 3D");
    ApplyTitleBarStyle(theme.titleBar, theme.titleText);   // полоса заголовка в цвет темы
    MaximizeWindow();
    SetTargetFPS(60);

    Renderer renderer;
    renderer.Init();
    Panel panel;
    OrbitCamera orbit;

    Scene scene;
    scene.LoadTestScene();
    AABB b = scene.Bounds();
    orbit.Frame(b.min, b.max);

    //алгоритмы
    std::vector<std::unique_ptr<CollisionDetector>> detectors;
    detectors.push_back(std::make_unique<BruteForceDetector>());
    detectors.push_back(std::make_unique<UniformGridDetector>());   // размер ячейки подбирается автоматически
    detectors.push_back(std::make_unique<OctreeDetector>());        // MAX_OBJECTS = 4, MAX_DEPTH = 8
    detectors.push_back(std::make_unique<OctreeDetector>(4, 8, true)); // то же + отсечение предков
    detectors.push_back(std::make_unique<BVHDetector>());
    detectors.push_back(std::make_unique<SweepAndPruneDetector>()); // порядок по X запоминается между кадрами

    int activeAlgorithm = -1;            // пока ни один не выбран — коллизии не ищем
    bool hasMeasurement = false;
    AlgorithmMetrics measured;           // замер - только по нажатию кнопки
    std::vector<CollisionPair> live;     // текущие коллизии - каждый кадр

    int selected = -1;                   // выбранный объект
    bool dragging = false;
    float dragZ = 0;                     // высота плоскости, по которой тащим
    Vector3 grabOffset{};

    int focusA = -1, focusB = -1;        // пара из списка коллизий, к которой подлетела камера
    std::string sceneInfo;               // что загружено из OBJ — показывается на панели
    std::string modelPath;               // откуда загружена модель (рядом сохраняются результаты)
    std::string saveInfo, saveDir;       // что и куда сохранено последним

    GameScene game;                      // игровая сцена с движением
    bool gameActive = false, gamePaused = false;
    int gameSize = 2;                    // арена gameSize×gameSize секторов
    double frameMs = 0;                  // время поиска коллизий в кадре (сглаженное)

    NarrowPhase narrow;                  // точная проверка по треугольникам для пар, отобранных по AABB
    NarrowMetrics narrowM;
    double narrowMs = 0;                 // её время в кадре (сглаженное)

    // после смены сцены: сбросить выбор и замер, навести камеру на всю сцену
    auto onSceneChanged = [&]() {
        selected = -1; dragging = false; hasMeasurement = false;
        focusA = focusB = -1;
        gameActive = false;              // любая другая сцена выключает игру
        frameMs = 0;
        narrow.Clear();                  // сетки старой сцены больше не нужны
        modelPath.clear();
        saveInfo.clear();
        saveDir.clear();
        narrowMs = 0;
        AABB bb = scene.Bounds();
        orbit.Frame(bb.min, bb.max);
    };
    // загрузка OBJ: каждая группа файла становится объектом сцены
    auto loadObj = [&](const std::string& path) {
        ObjImportResult r = ImportObj(path, scene);
        if (r.ok)
            sceneInfo = std::string(GetFileName(path.c_str())) + ": " + std::to_string(r.objects) +
                        " объектов, " + std::to_string(r.triangles) + " треуг.";
        else
            sceneInfo = "Не удалось загрузить: " + r.error;
        if (scene.objects.empty()) scene.LoadTestScene();   // файл оказался пустым
        onSceneChanged();
        if (r.ok) modelPath = path;
    };

    // выбор объекта щелчком. Коробки, которые задевает луч, перебираются по возрастанию расстояния,
    // и для них проверяются сами треугольники: иначе большая коробка плиты перекрытия «закрывает»
    // все детали внутри здания. Полупрозрачные объекты (плиты, стены) выбираются, только если
    // за ними луч не задел ни одного непрозрачного.
    auto pickObject = [&](Ray ray) {
        std::vector<std::pair<float, int>> candidates;
        for (int i = 0; i < (int)scene.objects.size(); i++) {
            RayCollision rc = GetRayCollisionBox(ray, scene.objects[i].worldBox.ToBoundingBox());
            if (rc.hit) candidates.push_back({ std::max(rc.distance, 0.0f), i });
        }
        std::sort(candidates.begin(), candidates.end());
        int solid = -1, glass = -1;
        float solidDist = 1e30f, glassDist = 1e30f;
        for (const auto& c : candidates) {
            if (c.first > solidDist) break;            // все дальше — ближе уже не попадём
            float t;
            if (!narrow.RayHit(scene, c.second, ray, t)) continue;
            if (scene.objects[c.second].color.a < 255) {
                if (t < glassDist) { glassDist = t; glass = c.second; }
            } else if (t < solidDist) { solidDist = t; solid = c.second; }
        }
        return solid >= 0 ? solid : glass;
    };

    // результаты сохраняются рядом с загруженной моделью, а для остальных сцен — в папку exports у программы
    auto outputBase = [&]() {
        if (!modelPath.empty()) {
            std::string p = modelPath;
            size_t dot = p.find_last_of('.'), slash = p.find_last_of("/\\");
            if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) p = p.substr(0, dot);
            return p;
        }
        std::string dir = std::string(GetApplicationDirectory()) + "exports";
        std::error_code ec;
        std::filesystem::create_directories(Utf8Path(dir), ec);
        return dir + "/" + (gameActive ? "game" : "scene");
    };
    auto reportSaved = [&](bool ok, const std::string& path, const std::string& error) {
        if (ok) {
            saveInfo = std::string("Сохранено: ") + GetFileName(path.c_str());
            saveDir = GetDirectoryPath(path.c_str());
            std::cout << "Сохранено: " << path << "\n";
        } else {
            saveInfo = "Не удалось сохранить: " + error;
            saveDir.clear();
        }
    };

    while (!WindowShouldClose())
    {
        Rectangle panelArea = panel.Area();
        renderer.viewWidth = panelArea.x;   // 3D-сцена занимает окно слева от панели
        Vector2 mouse = GetMousePosition();
        bool mouseInView = mouse.x < panelArea.x;

        orbit.Update(mouseInView);
        Camera3D cam = orbit.Get();

        // выбор и перетаскивание объекта мышью
        if (mouseInView && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Ray ray = renderer.MouseRay(mouse, cam);
            selected = pickObject(ray);
            if (selected >= 0) {
                SceneObject& o = scene.objects[selected];
                dragging = true;
                dragZ = o.position.z;
                float t = (dragZ - ray.position.z) / ray.direction.z;
                Vector3 p = { ray.position.x + ray.direction.x * t, ray.position.y + ray.direction.y * t, dragZ };
                grabOffset = { o.position.x - p.x, o.position.y - p.y, 0 };
            }
        }
        if (dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT) && selected >= 0) {
            Ray ray = renderer.MouseRay(mouse, cam);
            if (fabsf(ray.direction.z) > 1e-5f) {
                float t = (dragZ - ray.position.z) / ray.direction.z;   // пересечение луча с плоскостью z = dragZ
                if (t > 0) {
                    SceneObject& o = scene.objects[selected];
                    o.position.x = ray.position.x + ray.direction.x * t + grabOffset.x;
                    o.position.y = ray.position.y + ray.direction.y * t + grabOffset.y;
                    o.UpdateAABB();
                }
            }
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) dragging = false;

        if (selected >= 0) {
            float dz = (IsKeyDown(KEY_E) ? 1.0f : 0.0f) - (IsKeyDown(KEY_Q) ? 1.0f : 0.0f);
            if (dz != 0) {
                scene.objects[selected].position.z += dz * 3.0f * GetFrameTime();
                scene.objects[selected].UpdateAABB();
            }
        }

        // игровая сцена: сначала всё сдвигается, потом ищем коллизии
        if (gameActive && IsKeyPressed(KEY_SPACE)) gamePaused = !gamePaused;
        bool gameRunning = gameActive && !gamePaused;
        if (gameRunning) game.Update(scene, GetFrameTime());

        //постоянная проверка коллизий
        if (activeAlgorithm >= 0) {
            AlgorithmMetrics tmp;
            std::vector<AABB> boxes = scene.CollectBoxes();
            auto t0 = std::chrono::steady_clock::now();
            live = detectors[activeAlgorithm]->Detect(boxes, tmp);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            frameMs = frameMs > 0 ? frameMs * 0.95 + ms * 0.05 : ms;   // сглаживание, чтобы цифра не прыгала

            // Narrow Phase: из пар, у которых пересеклись коробки, остаются только настоящие пересечения
            live = narrow.Filter(scene, live, narrowM);
            narrowMs = narrowMs > 0 ? narrowMs * 0.95 + narrowM.timeMs * 0.05 : narrowM.timeMs;
        } else {
            live.clear();
        }
        // найденные пары становятся игровыми событиями: попадания пуль, сбор монет
        if (gameRunning) game.OnCollisions(scene, live);
        std::vector<bool> colliding(scene.objects.size(), false);
        for (const auto& p : live) { colliding[p.a] = true; colliding[p.b] = true; }

        // выбранная пара больше не пересекается (объект сдвинули) — снимаем выделение
        if (focusA >= 0) {
            bool stillThere = false;
            for (const auto& p : live)
                if (p.a == focusA && p.b == focusB) { stillThere = true; break; }
            if (!stillThere) focusA = focusB = -1;
        }

        BeginDrawing();
        ClearBackground(theme.backgroundBottom);
        renderer.DrawScene(scene, colliding, selected, cam);
        if (gameActive) {
            renderer.BeginView(cam);
            game.DrawFloor();            // пол закрывает «склад» неиспользуемых пуль под ареной
            renderer.EndView();
            renderer.Text(game.Hud(), 20, 16, 20, theme.text);
            if (activeAlgorithm < 0)
                renderer.Text("Выберите алгоритм — без поиска коллизий пули летят сквозь всё", 20, 44,
                              18, theme.danger);
        }

        // мерцающая рамка вокруг пары, выбранной в списке коллизий
        if (focusA >= 0) {
            const AABB& ba = scene.objects[focusA].worldBox;
            const AABB& bb = scene.objects[focusB].worldBox;
            const float pad = 0.15f;
            BoundingBox both = {
                { fminf(ba.min.x, bb.min.x) - pad, fminf(ba.min.y, bb.min.y) - pad, fminf(ba.min.z, bb.min.z) - pad },
                { fmaxf(ba.max.x, bb.max.x) + pad, fmaxf(ba.max.y, bb.max.y) + pad, fmaxf(ba.max.z, bb.max.z) + pad } };
            float pulse = 0.6f + 0.4f * sinf((float)GetTime() * 5.0f);
            renderer.BeginView(cam);
            DrawBoundingBox(both, Fade(theme.focusBox, pulse));
            renderer.EndView();
        }

        PanelState ps;
        for (auto& d : detectors) ps.algorithms.push_back(d->Name());
        ps.activeAlgorithm = activeAlgorithm;
        ps.hasMeasurement = hasMeasurement;
        ps.measured = measured;
        ps.objectCount = (int)scene.objects.size();
        ps.liveCollisions = live;
        ps.scene = &scene;
        ps.selected = selected;
        ps.showAABB = renderer.showAABB;
        ps.focusA = focusA;
        ps.sceneInfo = sceneInfo;
        ps.saveInfo = saveInfo;
        ps.saveDir = saveDir;
        ps.frameMs = activeAlgorithm >= 0 ? frameMs : 0;
        ps.narrowMs = narrowMs;
        ps.boxPairs = narrowM.pairsIn;
        ps.gameActive = gameActive;
        ps.gamePaused = gamePaused;
        ps.gameSize = gameSize;
        ps.focusB = focusB;
        PanelActions act = panel.Draw(renderer, ps);
        EndDrawing();

        //реакция на кнопки
        if (act.focusPair >= 0 && act.focusPair < (int)live.size()) {
            // щелчок по паре в списке: камера плавно подлетает к обоим объектам
            const CollisionPair& p = live[act.focusPair];
            focusA = p.a;
            focusB = p.b;
            const AABB& ba = scene.objects[p.a].worldBox;
            const AABB& bb = scene.objects[p.b].worldBox;
            orbit.FlyTo({ fminf(ba.min.x, bb.min.x), fminf(ba.min.y, bb.min.y), fminf(ba.min.z, bb.min.z) },
                        { fmaxf(ba.max.x, bb.max.x), fmaxf(ba.max.y, bb.max.y), fmaxf(ba.max.z, bb.max.z) });
        }
        if (act.algorithmClicked >= 0) {
            if (act.algorithmClicked != activeAlgorithm) frameMs = 0;   // новое среднее для другого алгоритма
            activeAlgorithm = act.algorithmClicked;
            std::vector<AABB> boxes = scene.CollectBoxes();   // сбор коробок не входит в замер
            measured.Reset();
            auto t0 = std::chrono::steady_clock::now();
            live = detectors[activeAlgorithm]->Detect(boxes, measured);
            auto t1 = std::chrono::steady_clock::now();
            measured.timeMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
            hasMeasurement = true;
            live = narrow.Filter(scene, live, narrowM);           // точная проверка в замер Broad Phase не входит
        }
        if (act.loadTestScene || act.generateScene) {
            if (act.loadTestScene) scene.LoadTestScene();
            else {
                RandomSceneParams p = act.sceneParams;
                p.seed = (unsigned)GetRandomValue(1, 1000000);   // каждый раз новая сцена
                scene.GenerateRandom(p);
            }
            sceneInfo.clear();
            onSceneChanged();
        }
        if (act.loadBuilding) {
            // модель здания лежит рядом с программой (CMake копирует папку assets в build)
            std::string path = std::string(GetApplicationDirectory()) + "assets/models/building.obj";
            if (!FileExists(path.c_str())) path = "assets/models/building.obj";
            loadObj(path);
        }
        if (act.loadGame) {
            if (act.gameSize > 0) gameSize = act.gameSize;
            game.Build(scene, gameSize);
            onSceneChanged();
            gameActive = true;
            gamePaused = false;
            sceneInfo = "Игра: " + std::to_string(game.StaticCount()) + " неподвижных, " +
                        std::to_string(game.DynamicCount()) + " движутся";
            if (activeAlgorithm < 0) activeAlgorithm = (int)detectors.size() - 1;   // Sweep and Prune
        }
        if (act.togglePause) gamePaused = !gamePaused;
        if (act.saveObj) {
            // модель в текущем виде: с перемещёнными деталями
            std::string path = outputBase() + "_edited.obj", error;
            bool ok = ExportObj(scene, path, error);
            reportSaved(ok, path, error);
        }
        if (act.saveReport) {
            // список текущих коллизий (после точной проверки) для Excel
            std::string path = outputBase() + "_collisions.csv", error;
            std::string algorithm = activeAlgorithm >= 0 ? detectors[activeAlgorithm]->Name() : "не выбран";
            bool ok = ExportCollisionsCsv(scene, live, algorithm, path, error);
            reportSaved(ok, path, error);
        }
        if (IsFileDropped()) {
            // OBJ-файл, перетащенный в окно
            FilePathList dropped = LoadDroppedFiles();
            for (unsigned i = 0; i < dropped.count; i++)
                if (IsFileExtension(dropped.paths[i], ".obj")) { loadObj(dropped.paths[i]); break; }
            UnloadDroppedFiles(dropped);
        }
        if (act.toggleAABB) renderer.showAABB = !renderer.showAABB;
    }

    scene.Clear();
    renderer.Shutdown();
    CloseWindow();
    return 0;
}
