#pragma once
#include "CollisionDetector.h"

// Octree (раздел 2.5).
// Корневая область по умолчанию — куб вокруг всех объектов сцены.
// Для тестов её можно задать вручную (SetRootRegion), например [0;10]³ как в трассировке.
//
// filterAncestors = false — базовый вариант, точно по псевдокоду DetectOctree:
//   объекты предков сравниваются со всеми объектами каждого нижележащего узла.
// filterAncestors = true  — улучшенный вариант: при спуске в дочерний узел
//   из списка предков убираются объекты, не пересекающие область этого узла
//   (они не могут пересечься ни с одним объектом внутри него).
class OctreeDetector : public CollisionDetector {
public:
    explicit OctreeDetector(int maxObjects = 4, int maxDepth = 8, bool filterAncestors = false)
        : maxObjects(maxObjects), maxDepth(maxDepth), filterAncestors(filterAncestors) {}
    const char* Name() const override { return filterAncestors ? "Octree + отсечение предков" : "Octree"; }
    std::vector<CollisionPair> Detect(const std::vector<AABB>& boxes,
                                      AlgorithmMetrics& m) override;

    void SetRootRegion(const AABB& r) { fixedRoot = true; rootRegion = r; }
    void ClearRootRegion() { fixedRoot = false; }

    int maxObjects;   // MAX_OBJECTS: узел с таким числом объектов или меньше не делится
    int maxDepth;     // MAX_DEPTH: максимальная глубина дерева
    bool filterAncestors;   // отсекать предков, не задевающих область дочернего узла
    int lastNodeCount = 0;   // сколько узлов построено при последнем запуске

private:
    struct Node {
        AABB region;
        std::vector<int> objects;   // объекты, оставшиеся в этом узле
        int child[8];               // индексы дочерних узлов в nodes, -1 — нет
    };
    std::vector<Node> nodes;
    bool fixedRoot = false;
    AABB rootRegion;

    int  Build(const AABB& region, std::vector<int>& objects, int depth, const std::vector<AABB>& boxes);
    void DetectNode(int node, std::vector<int>& ancestors, const std::vector<AABB>& boxes,
                    std::vector<CollisionPair>& collisions, AlgorithmMetrics& m);
};
