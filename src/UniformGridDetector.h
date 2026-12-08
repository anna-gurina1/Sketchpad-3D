#pragma once
#include "CollisionDetector.h"

// Равномерная сетка (раздел 2.4).
// cellSize > 0 — размер ячейки задан вручную;
// cellSize <= 0 — подбирается автоматически: вдвое больше среднего размера объекта.
class UniformGridDetector : public CollisionDetector {
public:
    explicit UniformGridDetector(float cellSize = 0.0f) : cellSize(cellSize) {}
    const char* Name() const override { return "Uniform Grid"; }
    std::vector<CollisionPair> Detect(const std::vector<AABB>& boxes,
                                      AlgorithmMetrics& m) override;

    float cellSize;
    float lastCellSize = 0.0f;   // размер ячейки при последнем запуске (для панели/отчёта)
};
