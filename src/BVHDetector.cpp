#include "BVHDetector.h"
#include <algorithm>

static float Axis(const Vector3& v, int axis) { return axis == 0 ? v.x : (axis == 1 ? v.y : v.z); }

// BuildBVH для объектов objs[begin..end)
int BVHDetector::Build(std::vector<int>& objs, int begin, int end, const std::vector<AABB>& boxes)
{
    int id = (int)nodes.size();                                       // 1  node <- new BVHNode
    nodes.push_back(Node{});

    AABB box = boxes[objs[begin]];                                    // 2  node.AABB <- BoundingBox(objects)
    for (int i = begin + 1; i < end; i++) box = AABB::Merge(box, boxes[objs[i]]);
    nodes[id].box = box;

    if (end - begin == 1) {                                           // 3  IF objects.count = 1
        nodes[id].object = objs[begin];                               // 4
        return id;                                                    // 5
    }

    // 6  axis <- AxisOfLargestSpread: ось с наибольшим разбросом центров (при равенстве — первая)
    Vector3 lo = centers[objs[begin]], hi = lo;
    for (int i = begin + 1; i < end; i++) {
        const Vector3& c = centers[objs[i]];
        lo.x = std::min(lo.x, c.x); lo.y = std::min(lo.y, c.y); lo.z = std::min(lo.z, c.z);
        hi.x = std::max(hi.x, c.x); hi.y = std::max(hi.y, c.y); hi.z = std::max(hi.z, c.z);
    }
    int axis = 0;
    float spread = hi.x - lo.x;
    if (hi.y - lo.y > spread) { axis = 1; spread = hi.y - lo.y; }
    if (hi.z - lo.z > spread) { axis = 2; }

    double sum = 0;                                                   // 7  split <- Mean(center[axis])
    for (int i = begin; i < end; i++) sum += Axis(centers[objs[i]], axis);
    float split = (float)(sum / (end - begin));

    // 8–9  left: center < split, right: center ≥ split (порядок внутри групп сохраняется)
    auto it = std::stable_partition(objs.begin() + begin, objs.begin() + end,
        [&](int o) { return Axis(centers[o], axis) < split; });
    int mid = (int)(it - objs.begin());

    if (mid == begin || mid == end) {                                 // 10 IF left = ∅ OR right = ∅
        std::sort(objs.begin() + begin, objs.begin() + end,           // 11 halves of sorted objects
            [&](int a, int b) { return Axis(centers[a], axis) < Axis(centers[b], axis); });
        mid = begin + (end - begin) / 2;
    }

    int l = Build(objs, begin, mid, boxes);                           // 12 node.left <- BuildBVH(left)
    int r = Build(objs, mid, end, boxes);                             // 13 node.right <- BuildBVH(right)
    nodes[id].left = l;                                               // nodes мог перераспределиться —
    nodes[id].right = r;                                              // пишем по индексу, а не по ссылке
    return id;                                                        // 14
}

// TraverseBVH(a, b): пары между двумя непересекающимися поддеревьями
void BVHDetector::Traverse(int a, int b, const std::vector<AABB>& boxes,
                           std::vector<CollisionPair>& collisions, AlgorithmMetrics& m)
{
    const Node& A = nodes[a];
    const Node& B = nodes[b];
    m.aabbTests++;
    if (!A.box.Intersects(B.box)) return;                            // 1–2
    if (A.IsLeaf() && B.IsLeaf()) {                                   // 3
        m.candidatePairs++;
        collisions.push_back({ std::min(A.object, B.object), std::max(A.object, B.object) });   // 4
        return;                                                       // 5
    }
    if (A.IsLeaf()) {                                                 // 6
        Traverse(a, B.left, boxes, collisions, m);                    // 7
        Traverse(a, B.right, boxes, collisions, m);                   // 8
    } else if (B.IsLeaf()) {                                          // 9
        Traverse(A.left, b, boxes, collisions, m);                    // 10
        Traverse(A.right, b, boxes, collisions, m);                   // 11
    } else {                                                          // 12
        Traverse(A.left,  B.left,  boxes, collisions, m);             // 13
        Traverse(A.left,  B.right, boxes, collisions, m);             // 14
        Traverse(A.right, B.left,  boxes, collisions, m);             // 15
        Traverse(A.right, B.right, boxes, collisions, m);             // 16
    }
}

// SelfCollide(node): пары внутри поддерева
void BVHDetector::SelfCollide(int node, const std::vector<AABB>& boxes,
                              std::vector<CollisionPair>& collisions, AlgorithmMetrics& m)
{
    if (nodes[node].IsLeaf()) return;                                 // 1–2
    int l = nodes[node].left, r = nodes[node].right;
    SelfCollide(l, boxes, collisions, m);                             // 3
    SelfCollide(r, boxes, collisions, m);                             // 4
    Traverse(l, r, boxes, collisions, m);                             // 5
}

std::vector<CollisionPair> BVHDetector::Detect(const std::vector<AABB>& boxes, AlgorithmMetrics& m)
{
    std::vector<CollisionPair> collisions;
    nodes.clear();
    if (boxes.size() < 2) { lastNodeCount = (int)boxes.size(); return collisions; }

    centers.resize(boxes.size());
    std::vector<int> objs(boxes.size());
    for (size_t i = 0; i < boxes.size(); i++) { centers[i] = boxes[i].Center(); objs[i] = (int)i; }

    nodes.reserve(2 * boxes.size());   // у BVH из n листьев ровно 2n − 1 узлов
    int root = Build(objs, 0, (int)objs.size(), boxes);
    lastNodeCount = (int)nodes.size();

    SelfCollide(root, boxes, collisions, m);   // поиск: SelfCollide(root)
    return collisions;
}
