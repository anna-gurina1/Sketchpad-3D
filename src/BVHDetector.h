#pragma once
#include "CollisionDetector.h"

// Иерархия ограничивающих объёмов (раздел 2.6).
// Деление по среднему значению центров (object mean) вдоль оси наибольшего разброса.
class BVHDetector : public CollisionDetector {
public:
    const char* Name() const override { return "BVH"; }
    std::vector<CollisionPair> Detect(const std::vector<AABB>& boxes,
                                      AlgorithmMetrics& m) override;

    int lastNodeCount = 0;   // сколько узлов построено при последнем запуске

private:
    struct Node {
        AABB box;
        int left = -1, right = -1;   // дочерние узлы (-1 у листа)
        int object = -1;             // номер объекта у листа
        bool IsLeaf() const { return object >= 0; }
    };
    std::vector<Node> nodes;
    std::vector<Vector3> centers;

    int  Build(std::vector<int>& objs, int begin, int end, const std::vector<AABB>& boxes);
    void SelfCollide(int node, const std::vector<AABB>& boxes,
                     std::vector<CollisionPair>& collisions, AlgorithmMetrics& m);
    void Traverse(int a, int b, const std::vector<AABB>& boxes,
                  std::vector<CollisionPair>& collisions, AlgorithmMetrics& m);
};
