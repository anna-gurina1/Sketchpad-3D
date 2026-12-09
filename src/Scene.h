#pragma once
#include <string>
#include <vector>
#include "raylib.h"
#include "AABB.h"

// Один объект сцены: куб, шар или модель из OBJ(позже)
class SceneObject {
public:
    int id = 0;
    std::string name;
    Model model{};
    Vector3 position{0, 0, 0};   //центр объекта
    Vector3 scale{1, 1, 1};
    Color color = GRAY;
    AABB worldBox;

    void UpdateAABB();           // пересчитать AABB после перемещения
};

// Параметры генератора случайной сцены
struct RandomSceneParams {
    int  count = 1000;            // количество объектов
    bool clustered = false;       // false — равномерно по всей области, true — скоплениями (кластерами)
    bool largeObjects = false;    // false — преимущественно мелкие объекты, true — преимущественно крупные
    bool sparse = false;          // true — объекты раскиданы реже: область в 2,5 раза шире по X и Y
    bool stretchedY = false;      // true — область вытянута вдоль Y: втрое уже по X и втрое длиннее по Y
    unsigned seed = 1;            // зерно генератора: одинаковое зерно — одинаковая сцена
};

// Набор объектов
class Scene {
public:
    std::vector<SceneObject> objects;

    int  AddBox(const std::string& name, Vector3 center, Vector3 size, Color c);
    int  AddSphere(const std::string& name, Vector3 center, float radius, Color c);
    int  AddModel(const std::string& name, Model model, Vector3 center, Color c);   // готовая модель (например, из OBJ)
    void Clear();
    void LoadTestScene();                 
    void GenerateRandom(const RandomSceneParams& p);

    std::vector<AABB> CollectBoxes() const;     
    AABB Bounds() const;                         
};
