#pragma once
#include "CollisionDetector.h"

// Sweep and Prune (Sort and Sweep), раздел 2.8.
// Объекты упорядочиваются по minX, затем «подметаются» слева направо: каждый новый объект
// сравнивается только с объектами, чьи интервалы по X ещё не закончились (множество active).
//
// Динамика: порядок объектов запоминается между вызовами. Если объекты сдвинулись мало,
// список почти уже отсортирован, и сортировка вставками досортировывает его почти за O(n)
// вместо O(n log n) полной сортировки.
class SweepAndPruneDetector : public CollisionDetector {
public:
    const char* Name() const override { return "Sweep and Prune"; }
    std::vector<CollisionPair> Detect(const std::vector<AABB>& boxes,
                                      AlgorithmMetrics& m) override;

    bool useCoherence = true;   // false — каждый раз сортировать заново (как в псевдокоде)
    long long lastShifts = 0;   // сколько сдвигов сделала сортировка вставками в последнем вызове
    bool lastFullSort = false;  // в последнем вызове список сортировался полностью

private:
    std::vector<int> order;     // номера объектов, упорядоченные по minX (с прошлого вызова)
};
