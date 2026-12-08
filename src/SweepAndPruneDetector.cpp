#include "SweepAndPruneDetector.h"
#include <algorithm>
#include <numeric>

std::vector<CollisionPair> SweepAndPruneDetector::Detect(const std::vector<AABB>& boxes,
                                                         AlgorithmMetrics& m)
{
    const int n = (int)boxes.size();
    auto minX = [&](int i) { return boxes[i].min.x; };

    // 1  list <- objects sorted by AABB.minX
    lastShifts = 0;
    lastFullSort = !useCoherence || (int)order.size() != n;
    if (!lastFullSort)
    {
        // объекты те же, только сдвинулись: досортировываем прошлый порядок вставками.
        // Почти отсортированный список досортировывается почти за O(n)
        const long long limit = 8LL * n + 64;   
        for (int i = 1; i < n && !lastFullSort; i++)
        {
            int obj = order[i];
            int j = i - 1;
            while (j >= 0 && minX(order[j]) > minX(obj))
            {
                order[j + 1] = order[j];
                j--;
                if (++lastShifts > limit) { lastFullSort = true; break; }
            }
            order[j + 1] = obj;
        }
    }
    if (lastFullSort)
    {
        // первый вызов, другое число объектов или новая сцена: обычная сортировка, O(n log n);
        // stable — объекты с одинаковым minX сохраняют исходный порядок, как в трассировке
        order.resize(n);
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return minX(a) < minX(b); });
    }

    std::vector<int> active;                              // 2  active <- empty set
    std::vector<CollisionPair> collisions;                // 3  collisions <- empty list
    for (int obj : order)                                 // 4  FOR EACH obj IN list
    {
        // 5  REMOVE FROM active all a: a.AABB.maxX < obj.AABB.minX
        active.erase(std::remove_if(active.begin(), active.end(),
                                    [&](int a) { return boxes[a].max.x < boxes[obj].min.x; }),
                     active.end());

        for (int a : active)                              // 6  FOR EACH a IN active
        {
            m.candidatePairs++;
            m.aabbTests++;
            if (boxes[a].Intersects(boxes[obj]))          // 7  IF IntersectsAABB(a, obj)
                collisions.push_back({ std::min(a, obj), std::max(a, obj) });   // 8  ADD (a, obj)
        }
        active.push_back(obj);                            // 9  ADD obj TO active
    }
    return collisions;                                    // 10 RETURN collisions
}
