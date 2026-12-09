#include "Scene.h"
#include <random>
#include <cmath>
#include <algorithm>

void SceneObject::UpdateAABB()
{
    // у простых фигур одна сетка; у моделей OBJ их может быть несколько
    worldBox = ComputeAABB(model.meshes[0].vertices, model.meshes[0].vertexCount, position, scale);
    for (int k = 1; k < model.meshCount; k++)
        worldBox = AABB::Merge(worldBox,
            ComputeAABB(model.meshes[k].vertices, model.meshes[k].vertexCount, position, scale));
}

int Scene::AddModel(const std::string& name, Model model, Vector3 center, Color c)
{
    SceneObject o;
    o.id = (int)objects.size();
    o.name = name;
    o.model = model;
    o.position = center;
    o.color = c;
    o.UpdateAABB();
    objects.push_back(o);
    return o.id;
}

int Scene::AddBox(const std::string& name, Vector3 center, Vector3 size, Color c)
{
    // сетка с центром в нуле
    Model m = LoadModelFromMesh(GenMeshCube(size.x, size.y, size.z));
    return AddModel(name, m, center, c);
}

int Scene::AddSphere(const std::string& name, Vector3 center, float radius, Color c)
{
    Model m = LoadModelFromMesh(GenMeshSphere(radius, 16, 16));
    return AddModel(name, m, center, c);
}

void Scene::Clear()
{
    for (auto& o : objects) UnloadModel(o.model);
    objects.clear();
}

void Scene::LoadTestScene()
{
    Clear();
    struct Item { const char* n; float x0, x1, y0, y1; Color c; };
    const Item items[] = {
        { "A", 1, 3, 1, 3, { 47, 109, 181, 255 } },
        { "B", 2, 4, 2, 4, { 47, 109, 181, 255 } },
        { "C", 6, 7, 1, 2, { 140, 146, 155, 255 } },
        { "D", 6, 8, 4, 6, { 217, 130, 43, 255 } },
        { "E", 7, 9, 5, 7, { 217, 130, 43, 255 } },
        { "F", 1, 2, 6, 7, { 140, 146, 155, 255 } },
    };
    for (const auto& it : items)
        AddBox(it.n, { (it.x0 + it.x1) / 2, (it.y0 + it.y1) / 2, 0.5f },
                     { it.x1 - it.x0, it.y1 - it.y0, 1.0f }, it.c);
}

void Scene::GenerateRandom(const RandomSceneParams& p)
{
    Clear();
    std::mt19937 rng(p.seed);
    const int count = p.count;

    // размеры: основная группа объектов и небольшая доля противоположного размера
    const float smallMin = 0.5f, smallMax = 2.0f;   // мелкие объекты
    const float largeMin = 3.0f, largeMax = 8.0f;   // крупные объекты
    const float mainShare = 0.9f;                   // доля объектов основного размера
    std::uniform_real_distribution<float> smallSize(smallMin, smallMax), largeSize(largeMin, largeMax);
    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    auto randomSize = [&]() {
        bool large = (unit(rng) < mainShare) == p.largeObjects;   // основной размер или «примесь»
        return large ? largeSize(rng) : smallSize(rng);
    };

    // размер области: плотность не зависит от числа объектов
    const float avgSmall = (smallMin + smallMax) / 2, avgLarge = (largeMin + largeMax) / 2;
    const float avgSize = p.largeObjects ? mainShare * avgLarge + (1 - mainShare) * avgSmall
                                         : mainShare * avgSmall + (1 - mainShare) * avgLarge;
    const float spacing = 3.2f;   // во сколько раз шаг между объектами больше их среднего размера
    float side = spacing * avgSize * std::sqrt((float)count);
    if (p.sparse) side *= 2.5f;                       // реже: плотность ниже в 6,25 раза

    // форма области: квадрат или полоса вдоль Y той же площади (неудобный случай для Sweep and Prune,
    // который упорядочивает объекты по X: в узкой полосе их проекции на X почти все перекрываются)
    const float sideX = p.stretchedY ? side / 3 : side;
    const float sideY = p.stretchedY ? side * 3 : side;

    // положение: равномерно по области или вокруг нескольких центров скоплений
    std::uniform_real_distribution<float> posX(0, sideX), posY(0, sideY), lift(0, 3);
    std::vector<Vector2> clusters;
    std::normal_distribution<float> spread(0.0f, side * 0.06f);   // «радиус» скопления
    if (p.clustered) {
        int k = std::max(3, count / 100);                         // число скоплений
        std::uniform_real_distribution<float> cx(sideX * 0.15f, sideX * 0.85f), cy(sideY * 0.15f, sideY * 0.85f);
        for (int i = 0; i < k; i++) clusters.push_back({ cx(rng), cy(rng) });
    }
    std::uniform_int_distribution<int> pickCluster(0, std::max(0, (int)clusters.size() - 1));
    std::uniform_int_distribution<int> kind(0, 3);

    for (int i = 0; i < count; i++)
    {
        Vector2 xy;
        if (p.clustered) {
            Vector2 c = clusters[pickCluster(rng)];
            xy = { c.x + spread(rng), c.y + spread(rng) };
        } else {
            xy = { posX(rng), posY(rng) };
        }
        Color col = { (unsigned char)(80 + rng() % 120), (unsigned char)(110 + rng() % 100), (unsigned char)(150 + rng() % 90), 255 };
        std::string name = "#" + std::to_string(i);
        if (kind(rng) == 0) {
            float r = randomSize() * 0.5f;
            AddSphere(name, { xy.x, xy.y, r + lift(rng) }, r, col);            // стоит на полу или чуть выше
        } else {
            Vector3 s = { randomSize(), randomSize(), randomSize() };
            AddBox(name, { xy.x, xy.y, s.z / 2 + lift(rng) }, s, col);
        }
    }
}

std::vector<AABB> Scene::CollectBoxes() const
{
    std::vector<AABB> boxes;
    boxes.reserve(objects.size());
    for (const auto& o : objects) boxes.push_back(o.worldBox);
    return boxes;
}

AABB Scene::Bounds() const
{
    if (objects.empty()) return { {0, 0, 0}, {10, 10, 1} };
    AABB b = objects[0].worldBox;
    for (const auto& o : objects) b = AABB::Merge(b, o.worldBox);
    return b;
}
