#include "UniformGridDetector.h"
#include <cmath>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

// Номер ячейки (x, y, z), упакованный в одно 64-битное число — ключ хеш-таблицы.
// Сетка хранится в хеш-таблице, поэтому она не ограничена по размеру:
// ячейки создаются только там, где есть объекты.
static long long CellKey(int x, int y, int z)
{
    const long long B = 1 << 20;   // смещение, чтобы отрицательные индексы стали положительными
    return ((long long)(x + B) << 42) | ((long long)(y + B) << 21) | (long long)(z + B);
}

static int CellOf(float v, float cellSize)   // CellOf: ⌊v / cellSize⌋
{
    return (int)std::floor(v / cellSize);
}

std::vector<CollisionPair> UniformGridDetector::Detect(const std::vector<AABB>& boxes,
                                                       AlgorithmMetrics& m)
{
    const int n = (int)boxes.size();
    std::vector<CollisionPair> collisions;                       // 3  collisions <- empty list
    if (n < 2) return collisions;

    // размер ячейки: заданный или автоматический
    float cs = cellSize;
    if (cs <= 0.0f) {
        double sum = 0;
        for (const AABB& b : boxes)
            sum += std::max({ b.max.x - b.min.x, b.max.y - b.min.y, b.max.z - b.min.z });
        cs = (float)(2.0 * sum / n);
        if (cs <= 0.0f) cs = 1.0f;
    }
    lastCellSize = cs;

    std::unordered_map<long long, std::vector<int>> grid;       // 1  grid <- empty grid
    std::unordered_set<long long> testedPairs;                   // 2  testedPairs <- empty set

    for (int i = 0; i < n; i++)                                  // 4  FOR EACH object IN objects
    {
        const AABB& b = boxes[i];
        int x0 = CellOf(b.min.x, cs), y0 = CellOf(b.min.y, cs), z0 = CellOf(b.min.z, cs);   // 5  minCell
        int x1 = CellOf(b.max.x, cs), y1 = CellOf(b.max.y, cs), z1 = CellOf(b.max.z, cs);   // 6  maxCell
        for (int x = x0; x <= x1; x++)                           // 7
            for (int y = y0; y <= y1; y++)                       // 8
                for (int z = z0; z <= z1; z++)                   // 9
                    grid[CellKey(x, y, z)].push_back(i);         // 10 ADD object TO grid[x, y, z]
    }

    for (const auto& cell : grid)                                // 11 FOR EACH occupied cell IN grid
    {
        const std::vector<int>& objs = cell.second;
        for (size_t a = 0; a < objs.size(); a++)                 // 12 FOR EACH unique pair (P, Q)
            for (size_t c = a + 1; c < objs.size(); c++)
            {
                int p = std::min(objs[a], objs[c]), q = std::max(objs[a], objs[c]);
                long long key = (long long)p * n + q;
                if (!testedPairs.insert(key).second) continue;   // 13–14 IF (P, Q) NOT IN testedPairs: ADD
                m.candidatePairs++;
                m.aabbTests++;
                if (boxes[p].Intersects(boxes[q]))               // 15 IF IntersectsAABB(P, Q)
                    collisions.push_back({ p, q });              // 16 ADD (P, Q) TO collisions
            }
    }
    return collisions;                                           // 17 RETURN collisions
}
