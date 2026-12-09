#include "Tests.h"
#include <iostream>
#include <vector>
#include <algorithm>
#include <random>
#include "AABB.h"
#include "BruteForceDetector.h"
#include "UniformGridDetector.h"
#include "OctreeDetector.h"
#include "BVHDetector.h"
#include "SweepAndPruneDetector.h"
#include "NarrowPhase.h"

static int failed = 0;

static void Check(const char* what, bool ok)
{
    std::cout << (ok ? "[ OK ]  " : "[FAIL]  ") << what << "\n";
    if (!ok) failed++;
}

// тестовая сцена A–F из главы 2 (z = [0; 1] у всех объектов)
static std::vector<AABB> TestBoxes()
{
    return {
        { {1, 1, 0}, {3, 3, 1} },   // A
        { {2, 2, 0}, {4, 4, 1} },   // B
        { {6, 1, 0}, {7, 2, 1} },   // C
        { {6, 4, 0}, {8, 6, 1} },   // D
        { {7, 5, 0}, {9, 7, 1} },   // E
        { {1, 6, 0}, {2, 7, 1} },   // F
    };
}

static void TestAABB()
{
    auto b = TestBoxes();
    const AABB &A = b[0], &B = b[1], &C = b[2], &E = b[4];

    Check("A и B пересекаются",                  A.Intersects(B));
    Check("B и A пересекаются (наоборот)",       B.Intersects(A));
    Check("A и C не пересекаются",               !A.Intersects(C));
    Check("C и E не пересекаются (по Y далеко)", !C.Intersects(E));

    AABB p{ {0, 0, 0}, {1, 1, 1} }, q{ {1, 0, 0}, {2, 1, 1} };
    Check("касание гранью считается пересечением", p.Intersects(q));

    Vector3 c = A.Center();
    Check("центр A = (2; 2; 0,5)", c.x == 2 && c.y == 2 && c.z == 0.5f);

    float v[] = { 0,0,0,   2,0,0,   2,3,0,   0,3,1 };
    AABB box = ComputeAABB(v, 4, { 5, 0, 0 }, { 1, 1, 1 });
    Check("ComputeAABB: min = (5; 0; 0)", box.min.x == 5 && box.min.y == 0 && box.min.z == 0);
    Check("ComputeAABB: max = (7; 3; 1)", box.max.x == 7 && box.max.y == 3 && box.max.z == 1);
    AABB big = ComputeAABB(v, 4, { 0, 0, 0 }, { 2, 2, 2 });
    Check("ComputeAABB, масштаб 2: max = (4; 6; 2)", big.max.x == 4 && big.max.y == 6 && big.max.z == 2);

    AABB m = AABB::Merge(A, B);
    Check("Merge(A, B) = [1;4]×[1;4]×[0;1]", m.min.x == 1 && m.min.y == 1 && m.max.x == 4 && m.max.y == 4);
}

static void TestBruteForce()
{
    BruteForceDetector bf;
    AlgorithmMetrics m;
    auto pairs = bf.Detect(TestBoxes(), m);

    bool ok = pairs.size() == 2
           && pairs[0].a == 0 && pairs[0].b == 1      // (A, B)
           && pairs[1].a == 3 && pairs[1].b == 4;     // (D, E)
    Check("Brute Force нашёл {(A,B), (D,E)}", ok);
    Check("Brute Force: 15 тестов AABB (6·5/2)", m.aabbTests == 15);
}

// пары в одном порядке: результаты разных алгоритмов можно сравнивать напрямую
static std::vector<std::pair<int, int>> Sorted(const std::vector<CollisionPair>& v)
{
    std::vector<std::pair<int, int>> r;
    for (const auto& p : v) r.push_back({ std::min(p.a, p.b), std::max(p.a, p.b) });
    std::sort(r.begin(), r.end());
    return r;
}

static bool FoundABandDE(const std::vector<CollisionPair>& pairs)
{
    std::vector<std::pair<int, int>> expected = { { 0, 1 }, { 3, 4 } };   // (A, B), (D, E)
    return Sorted(pairs) == expected;
}

// те же числа, что в трассировках главы 2
static void TestTraceCounts()
{
    {
        UniformGridDetector grid(5.0f);   // cellSize = 5, как в трассировке
        AlgorithmMetrics m;
        auto pairs = grid.Detect(TestBoxes(), m);
        Check("Uniform Grid нашёл {(A,B), (D,E)}", FoundABandDE(pairs));
        Check("Uniform Grid (cellSize = 5): 3 теста AABB", m.aabbTests == 3);
    }
    {
        OctreeDetector oct(2, 3);         // MAX_OBJECTS = 2, MAX_DEPTH = 3
        oct.SetRootRegion({ { 0, 0, 0 }, { 10, 10, 10 } });   // корень [0;10]³
        AlgorithmMetrics m;
        auto pairs = oct.Detect(TestBoxes(), m);
        Check("Octree нашёл {(A,B), (D,E)}", FoundABandDE(pairs));
        Check("Octree: 6 тестов AABB", m.aabbTests == 6);
        Check("Octree: 5 узлов (ROOT, O0–O3)", oct.lastNodeCount == 5);
    }
    {
        // с отсечением предков: + 4 проверки D с областями O0–O3, − пары D–A, D–B, D–F
        OctreeDetector oct(2, 3, true);
        oct.SetRootRegion({ { 0, 0, 0 }, { 10, 10, 10 } });
        AlgorithmMetrics m;
        auto pairs = oct.Detect(TestBoxes(), m);
        Check("Octree + отсечение нашёл {(A,B), (D,E)}", FoundABandDE(pairs));
        Check("Octree + отсечение: 7 тестов AABB", m.aabbTests == 7);
    }
    {
        BVHDetector bvh;
        AlgorithmMetrics m;
        auto pairs = bvh.Detect(TestBoxes(), m);
        Check("BVH нашёл {(A,B), (D,E)}", FoundABandDE(pairs));
        Check("BVH: 5 тестов AABB", m.aabbTests == 5);
        Check("BVH: 11 узлов (2·6 − 1)", bvh.lastNodeCount == 11);
    }
    {
        SweepAndPruneDetector sap;
        AlgorithmMetrics m;
        auto pairs = sap.Detect(TestBoxes(), m);
        Check("Sweep and Prune нашёл {(A,B), (D,E)}", FoundABandDE(pairs));
        Check("Sweep and Prune: 6 тестов AABB", m.aabbTests == 6);
    }
}

// случайные сцены: каждый алгоритм должен найти ровно те же пары, что и Brute Force
static void TestRandomAgainstBruteForce()
{
    std::mt19937 rng(12345);
    std::uniform_real_distribution<float> pos(-30, 30), size(0.2f, 4.0f), big(10, 40);
    bool okGrid = true, okOct = true, okOctF = true, okBvh = true, okSap = true;

    for (int round = 0; round < 20; round++) {
        std::vector<AABB> boxes;
        int n = 50 + round * 25;
        for (int i = 0; i < n; i++) {
            Vector3 c = { pos(rng), pos(rng), pos(rng) };
            // каждый 40-й объект — очень большой: проверка «застревания» в Octree и многих ячеек сетки
            Vector3 s = (i % 40 == 0) ? Vector3{ big(rng), big(rng), big(rng) } : Vector3{ size(rng), size(rng), size(rng) };
            boxes.push_back({ { c.x - s.x / 2, c.y - s.y / 2, c.z - s.z / 2 }, { c.x + s.x / 2, c.y + s.y / 2, c.z + s.z / 2 } });
        }
        AlgorithmMetrics m;
        auto expected = Sorted(BruteForceDetector().Detect(boxes, m));
        okGrid &= Sorted(UniformGridDetector().Detect(boxes, m)) == expected;
        okOct  &= Sorted(OctreeDetector().Detect(boxes, m)) == expected;
        okOctF &= Sorted(OctreeDetector(4, 8, true).Detect(boxes, m)) == expected;
        okBvh  &= Sorted(BVHDetector().Detect(boxes, m)) == expected;
        okSap  &= Sorted(SweepAndPruneDetector().Detect(boxes, m)) == expected;
    }
    Check("Uniform Grid = Brute Force на 20 случайных сценах", okGrid);
    Check("Octree = Brute Force на 20 случайных сценах", okOct);
    Check("Octree + отсечение = Brute Force на 20 случайных сценах", okOctF);
    Check("BVH = Brute Force на 20 случайных сценах", okBvh);
    Check("Sweep and Prune = Brute Force на 20 случайных сценах", okSap);
}

// Sweep and Prune в движении: объекты понемногу сдвигаются от кадра к кадру,
// порядок досортировывается вставками, а результат всё равно совпадает с Brute Force
static void TestSweepAndPruneDynamic()
{
    std::mt19937 rng(777);
    std::uniform_real_distribution<float> pos(-30, 30), size(0.5f, 3.0f), step(-0.3f, 0.3f);
    std::vector<AABB> boxes;
    for (int i = 0; i < 500; i++) {
        Vector3 c = { pos(rng), pos(rng), pos(rng) };
        float s = size(rng);
        boxes.push_back({ { c.x - s, c.y - s, c.z - s }, { c.x + s, c.y + s, c.z + s } });
    }
    SweepAndPruneDetector sap;
    bool same = true, coherent = true;
    long long maxShifts = 0;
    for (int frame = 0; frame < 30; frame++) {
        if (frame > 0)
            for (auto& b : boxes) {   // небольшое смещение каждого объекта
                float dx = step(rng), dy = step(rng);
                b.min.x += dx; b.max.x += dx; b.min.y += dy; b.max.y += dy;
            }
        AlgorithmMetrics m;
        same &= Sorted(sap.Detect(boxes, m)) == Sorted(BruteForceDetector().Detect(boxes, m));
        if (frame > 0) {
            coherent &= !sap.lastFullSort;
            maxShifts = std::max(maxShifts, sap.lastShifts);
        }
    }
    Check("Sweep and Prune в движении = Brute Force (30 кадров)", same);
    Check("Sweep and Prune в движении: без полной пересортировки", coherent);
    // полная перестановка 500 объектов вставками — до 124 750 сдвигов; при малых смещениях их в разы меньше
    Check("Sweep and Prune в движении: мало сдвигов при досортировке", maxShifts < 10000);
}

// --- точная проверка (Narrow Phase) ---

// коробка из 12 треугольников
static TriMesh BoxMesh(Vector3 a, Vector3 b)
{
    TriMesh m;
    auto P = [&](int i) { return Vector3{ i & 1 ? b.x : a.x, i & 2 ? b.y : a.y, i & 4 ? b.z : a.z }; };
    const int f[6][4] = { {0,1,3,2}, {4,5,7,6}, {0,1,5,4}, {2,3,7,6}, {0,2,6,4}, {1,3,7,5} };
    for (auto& q : f) {
        m.v.insert(m.v.end(), { P(q[0]), P(q[1]), P(q[2]) });
        m.v.insert(m.v.end(), { P(q[0]), P(q[2]), P(q[3]) });
    }
    m.Build();
    return m;
}

// октаэдр |x| + |y| + |z| <= r: коробка вокруг него намного больше самой фигуры
static TriMesh Octahedron(Vector3 c, float r)
{
    TriMesh m;
    const Vector3 px = { c.x + r, c.y, c.z }, nx = { c.x - r, c.y, c.z }, py = { c.x, c.y + r, c.z },
                  ny = { c.x, c.y - r, c.z }, pz = { c.x, c.y, c.z + r }, nz = { c.x, c.y, c.z - r };
    const Vector3 ring[4] = { px, py, nx, ny };
    for (int k = 0; k < 4; k++) {
        m.v.insert(m.v.end(), { ring[k], ring[(k + 1) % 4], pz });
        m.v.insert(m.v.end(), { ring[k], ring[(k + 1) % 4], nz });
    }
    m.Build();
    return m;
}

static void TestNarrowPhase()
{
    const Vector3 a = { 0, 0, 0 }, b = { 2, 0, 0 }, c = { 0, 2, 0 };
    Check("треугольники: второй протыкает первый", TriTriIntersect(a, b, c, { 0.5f, 0.5f, -1 }, { 0.5f, 0.5f, 1 }, { 1.0f, 0.4f, 0 }));
    Check("треугольники: параллельны, не пересекаются", !TriTriIntersect(a, b, c, { 0, 0, 1 }, { 2, 0, 1 }, { 0, 2, 1 }));
    Check("треугольники: плоскость пересекают, а сами — нет", !TriTriIntersect(a, b, c, { 3, 3, -1 }, { 3, 3, 1 }, { 4, 3, 0 }));
    Check("треугольники в одной плоскости, перекрываются", TriTriIntersect(a, b, c, { 0.5f, 0.5f, 0 }, { 3, 0.5f, 0 }, { 0.5f, 3, 0 }));
    Check("треугольники в одной плоскости, порознь", !TriTriIntersect(a, b, c, { 5, 5, 0 }, { 6, 5, 0 }, { 5, 6, 0 }));

    long long tests = 0;
    Check("кубы частично перекрываются", MeshesIntersect(BoxMesh({ 0, 0, 0 }, { 2, 2, 2 }), BoxMesh({ 1, 1, 1 }, { 3, 3, 3 }), tests));
    Check("кубы порознь", !MeshesIntersect(BoxMesh({ 0, 0, 0 }, { 1, 1, 1 }), BoxMesh({ 2, 0, 0 }, { 3, 1, 1 }), tests));
    Check("малый куб целиком внутри большого", MeshesIntersect(BoxMesh({ 0, 0, 0 }, { 10, 10, 10 }), BoxMesh({ 4, 4, 4 }, { 5, 5, 5 }), tests));
    // коробки октаэдров перекрываются углами, а сами октаэдры — нет: ложную пару отсекает только точная проверка
    TriMesh o1 = Octahedron({ 0, 0, 0 }, 1), o2 = Octahedron({ 1.6f, 1.6f, 0 }, 1);
    Check("октаэдры: коробки пересекаются", o1.nodes[0].box.Intersects(o2.nodes[0].box));
    Check("октаэдры: сами фигуры не пересекаются", !MeshesIntersect(o1, o2, tests));
    Check("октаэдры, сдвинутые ближе, пересекаются", MeshesIntersect(o1, Octahedron({ 0.8f, 0.8f, 0 }, 1), tests));

    // для кубов, стоящих вдоль осей, точная проверка должна совпадать с тестом AABB
    std::mt19937 rng(99);
    std::uniform_real_distribution<float> pos(0, 6), size(0.5f, 2.5f);
    bool same = true;
    for (int i = 0; i < 300; i++) {
        Vector3 p = { pos(rng), pos(rng), pos(rng) }, q = { pos(rng), pos(rng), pos(rng) };
        Vector3 s = { size(rng), size(rng), size(rng) }, t = { size(rng), size(rng), size(rng) };
        AABB A = { p, Vector3{ p.x + s.x, p.y + s.y, p.z + s.z } }, B = { q, Vector3{ q.x + t.x, q.y + t.y, q.z + t.z } };
        same &= MeshesIntersect(BoxMesh(A.min, A.max), BoxMesh(B.min, B.max), tests) == A.Intersects(B);
    }
    Check("кубы вдоль осей: точная проверка = тест AABB (300 пар)", same);
}

void RunAllTests()
{
    std::cout << "=== Самопроверка ===\n";
    failed = 0;
    TestAABB();
    TestBruteForce();
    TestTraceCounts();
    TestRandomAgainstBruteForce();
    TestSweepAndPruneDynamic();
    TestNarrowPhase();
    std::cout << (failed == 0 ? "Все тесты пройдены\n\n" : "ЕСТЬ ОШИБКИ!\n\n");
}
