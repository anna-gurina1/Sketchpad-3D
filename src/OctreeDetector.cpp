#include "OctreeDetector.h"
#include <algorithm>

// FindOctantContaining: номер октанта k = bx + 2·by + 4·bz или -1 (NONE).
// По каждой оси объект в нижней половине, если max < mid, в верхней — если min ≥ mid;
// если интервал пересекает плоскость деления, объект остаётся в родительском узле.
static int FindOctant(const AABB& b, const Vector3& mid)
{
    int k = 0;
    if      (b.max.x < mid.x) {}
    else if (b.min.x >= mid.x) k |= 1;
    else return -1;
    if      (b.max.y < mid.y) {}
    else if (b.min.y >= mid.y) k |= 2;
    else return -1;
    if      (b.max.z < mid.z) {}
    else if (b.min.z >= mid.z) k |= 4;
    else return -1;
    return k;
}

// SplitInto8: область октанта k
static AABB OctantRegion(const AABB& r, int k)
{
    Vector3 mid = r.Center();
    AABB o;
    o.min.x = (k & 1) ? mid.x : r.min.x;  o.max.x = (k & 1) ? r.max.x : mid.x;
    o.min.y = (k & 2) ? mid.y : r.min.y;  o.max.y = (k & 2) ? r.max.y : mid.y;
    o.min.z = (k & 4) ? mid.z : r.min.z;  o.max.z = (k & 4) ? r.max.z : mid.z;
    return o;
}

int OctreeDetector::Build(const AABB& region, std::vector<int>& objects, int depth,
                          const std::vector<AABB>& boxes)
{
    int id = (int)nodes.size();                                       // 1  node <- new OctreeNode(region)
    nodes.push_back(Node{ region, {}, { -1, -1, -1, -1, -1, -1, -1, -1 } });

    if ((int)objects.size() <= maxObjects || depth == maxDepth) {    // 2
        nodes[id].objects = objects;                                  // 3
        return id;                                                    // 4
    }

    Vector3 mid = region.Center();                                    // 5  octants <- SplitInto8(region)
    std::vector<int> childObjects[8];
    std::vector<int> stay;
    for (int obj : objects) {                                         // 6  FOR EACH object
        int k = FindOctant(boxes[obj], mid);                          // 7
        if (k >= 0) childObjects[k].push_back(obj);                   // 8–9
        else        stay.push_back(obj);                              // 10–11
    }
    nodes[id].objects = std::move(stay);

    for (int k = 0; k < 8; k++)                                       // 12 FOR k <- 0 TO 7
        if (!childObjects[k].empty()) {                               // 13
            int c = Build(OctantRegion(region, k), childObjects[k], depth + 1, boxes);   // 14
            nodes[id].child[k] = c;    // nodes мог перераспределиться — пишем по индексу
        }
    return id;                                                        // 15
}

void OctreeDetector::DetectNode(int node, std::vector<int>& ancestors, const std::vector<AABB>& boxes,
                                std::vector<CollisionPair>& collisions, AlgorithmMetrics& m)
{
    const std::vector<int>& objs = nodes[node].objects;

    for (size_t a = 0; a < objs.size(); a++)                          // 1  FOR EACH unique pair (P, Q) IN node
        for (size_t c = a + 1; c < objs.size(); c++) {
            m.candidatePairs++; m.aabbTests++;
            if (boxes[objs[a]].Intersects(boxes[objs[c]]))            // 2
                collisions.push_back({ std::min(objs[a], objs[c]), std::max(objs[a], objs[c]) });   // 3
        }

    for (int p : ancestors)                                           // 4  FOR EACH P IN ancestors
        for (int q : objs) {                                          // 5  FOR EACH Q IN node.objects
            m.candidatePairs++; m.aabbTests++;
            if (boxes[p].Intersects(boxes[q]))                        // 6
                collisions.push_back({ std::min(p, q), std::max(p, q) });   // 7
        }

    size_t before = ancestors.size();                                 // 8  newAncestors <- ancestors ∪ node.objects
    ancestors.insert(ancestors.end(), objs.begin(), objs.end());
    for (int k = 0; k < 8; k++)                                       // 9  FOR EACH child
    {
        int child = nodes[node].child[k];
        if (child < 0) continue;
        if (!filterAncestors) {
            DetectNode(child, ancestors, boxes, collisions, m);       // 10 DetectOctree(child, newAncestors)
        } else {
            // улучшение: в дочерний узел передаются только предки, задевающие его область
            const AABB region = nodes[child].region;
            std::vector<int> filtered;
            for (int a : ancestors) {
                m.aabbTests++;                                        // проверка «объект — область узла» тоже тест AABB
                if (boxes[a].Intersects(region)) filtered.push_back(a);
            }
            DetectNode(child, filtered, boxes, collisions, m);
        }
    }
    ancestors.resize(before);                                         // вернуть список предков как был
}

std::vector<CollisionPair> OctreeDetector::Detect(const std::vector<AABB>& boxes, AlgorithmMetrics& m)
{
    std::vector<CollisionPair> collisions;
    nodes.clear();
    if (boxes.empty()) { lastNodeCount = 0; return collisions; }

    // корневая область: заданная вручную или куб вокруг всех объектов.
    // Куб прижат к минимальному углу сцены, а не центрирован: в «плоской» сцене
    // (объекты на полу, высота мала) центрированный куб резал бы плоскостью z
    // ровно через слой объектов, и почти все они остались бы в корне.
    AABB root = rootRegion;
    if (!fixedRoot) {
        AABB all = boxes[0];
        for (const AABB& b : boxes) all = AABB::Merge(all, b);
        float side = std::max({ all.max.x - all.min.x, all.max.y - all.min.y, all.max.z - all.min.z }) + 0.001f;
        root = { all.min, { all.min.x + side, all.min.y + side, all.min.z + side } };
    }

    std::vector<int> all(boxes.size());
    for (size_t i = 0; i < all.size(); i++) all[i] = (int)i;
    int rootId = Build(root, all, 0, boxes);
    lastNodeCount = (int)nodes.size();

    std::vector<int> ancestors;
    DetectNode(rootId, ancestors, boxes, collisions, m);   // DetectOctree(root, ∅)
    return collisions;
}
