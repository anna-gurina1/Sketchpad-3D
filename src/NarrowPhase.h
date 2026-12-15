#pragma once
#include <unordered_map>
#include <vector>
#include "raylib.h"
#include "AABB.h"
#include "CollisionDetector.h"

class Scene;

// Точная проверка (Narrow Phase) по алгоритму раздела 2.9:
// для каждой пары, отобранной по AABB, проверяются сами треугольники моделей.
//  1) Треугольники каждого объекта собираются в иерархию (BVH по треугольникам).
//  2) Иерархии двух объектов обходятся совместно: непересекающиеся узлы отсекаются целиком,
//     а в листьях пары треугольников проверяются тестом Мёллера (перекрытие интервалов).
//  3) Если поверхности нигде не пересеклись, объект может целиком лежать внутри другого —
//     это проверяется лучом из вершины: нечётное число пересечений с поверхностью — точка внутри.

// Сетка из треугольников в мировых координатах и иерархия коробок над ними
struct TriMesh {
    struct Node {
        AABB box;
        int left = -1, right = -1;   // дети; у листа -1
        int first = 0, count = 0;    // треугольники листа: order[first .. first+count)
    };
    std::vector<Vector3> v;          // по 3 вершины на треугольник
    std::vector<AABB> triBox;        // коробка каждого треугольника
    std::vector<int> order;          // порядок треугольников после деления
    std::vector<Node> nodes;         // nodes[0] — корень

    int Triangles() const { return (int)v.size() / 3; }
    void Build();                    // построить иерархию по массиву v
};

// Тест Мёллера (1997): пересекаются ли треугольники (v0, v1, v2) и (u0, u1, u2)
bool TriTriIntersect(Vector3 v0, Vector3 v1, Vector3 v2, Vector3 u0, Vector3 u1, Vector3 u2);

// Пересекаются ли две сетки (поверхности или одна внутри другой); triTests — счётчик тестов треугольников
bool MeshesIntersect(const TriMesh& a, const TriMesh& b, long long& triTests);

struct NarrowMetrics {
    int pairsIn = 0;                 // пар пришло от Broad Phase (пересеклись коробки)
    int pairsOut = 0;                // из них пересекаются на самом деле
    int pairsReused = 0;             // результат взят с прошлого кадра (оба объекта не двигались)
    long long triTests = 0;          // проверено пар треугольников
    double timeMs = 0;
};

class NarrowPhase {
public:
    // оставить из пар, найденных по AABB, только те, у которых пересекаются сами модели
    std::vector<CollisionPair> Filter(const Scene& scene, const std::vector<CollisionPair>& pairs, NarrowMetrics& m);
    void Clear() { cache.clear(); pairCache.clear(); }  // при смене сцены

    // луч и треугольники объекта (выбор объекта мышью): ближайшее пересечение в distance
    bool RayHit(const Scene& scene, int obj, Ray ray, float& distance);

private:
    // сетка объекта в мировых координатах; пересчитывается, только если объект сдвинулся или повернулся
    struct Entry {
        bool valid = false;
        unsigned version = 0;                // меняется при каждом пересчёте сетки
        const float* source = nullptr;       // вершины модели, по которым построена сетка
        Vector3 position{}, scale{};
        Matrix transform{};
        TriMesh mesh;
    };
    std::vector<Entry> cache;
    unsigned versionCounter = 0;
    // результат для пары запоминается: если оба объекта с тех пор не менялись, тест не повторяется
    struct PairResult { unsigned verA, verB; bool hit; };
    std::unordered_map<unsigned long long, PairResult> pairCache;
    const TriMesh& MeshOf(const Scene& scene, int obj);
};
