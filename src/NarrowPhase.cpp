#include "NarrowPhase.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include "Scene.h"
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#include "raymath.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace {

inline float Coord(const Vector3& v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : v.z); }

AABB TriBox(Vector3 a, Vector3 b, Vector3 c)
{
    return { Vector3Min(a, Vector3Min(b, c)), Vector3Max(a, Vector3Max(b, c)) };
}

// тест Мёллера 

// Отрезок, по которому треугольник пересекает линию пересечения двух плоскостей
// VV — проекции вершин на эту линию, D — расстояния вершин до плоскости другого треугольника
// Возвращает false, если треугольники лежат в одной плоскости.
bool Interval(float VV0, float VV1, float VV2, float D0, float D1, float D2, float& a, float& b)
{
    // вершина, лежащая по другую сторону плоскости, — первая в ISECT
    auto isect = [&](float V0, float V1, float V2, float d0, float d1, float d2) {
        a = V0 + (V1 - V0) * d0 / (d0 - d1);
        b = V0 + (V2 - V0) * d0 / (d0 - d2);
    };
    if (D0 * D1 > 0)              isect(VV2, VV0, VV1, D2, D0, D1);
    else if (D0 * D2 > 0)         isect(VV1, VV0, VV2, D1, D0, D2);
    else if (D1 * D2 > 0 || D0 != 0) isect(VV0, VV1, VV2, D0, D1, D2);
    else if (D1 != 0)             isect(VV1, VV0, VV2, D1, D0, D2);
    else if (D2 != 0)             isect(VV2, VV0, VV1, D2, D0, D1);
    else return false;
    return true;
}

// треугольники в одной плоскости: проверка в проекции на координатную плоскость
float Cross2(float ax, float ay, float bx, float by, float cx, float cy)
{
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

bool SegmentsCross2(const float* p, const float* q, const float* r, const float* s)
{
    float d1 = Cross2(r[0], r[1], s[0], s[1], p[0], p[1]), d2 = Cross2(r[0], r[1], s[0], s[1], q[0], q[1]);
    float d3 = Cross2(p[0], p[1], q[0], q[1], r[0], r[1]), d4 = Cross2(p[0], p[1], q[0], q[1], s[0], s[1]);
    return ((d1 >= 0 && d2 <= 0) || (d1 <= 0 && d2 >= 0)) && ((d3 >= 0 && d4 <= 0) || (d3 <= 0 && d4 >= 0));
}

bool PointInTri2(const float* p, const float* a, const float* b, const float* c)
{
    float s1 = Cross2(a[0], a[1], b[0], b[1], p[0], p[1]);
    float s2 = Cross2(b[0], b[1], c[0], c[1], p[0], p[1]);
    float s3 = Cross2(c[0], c[1], a[0], a[1], p[0], p[1]);
    return (s1 >= 0 && s2 >= 0 && s3 >= 0) || (s1 <= 0 && s2 <= 0 && s3 <= 0);
}

bool CoplanarTriTri(Vector3 N, const Vector3 V[3], const Vector3 U[3])
{
    // выбрасываем координату, по которой нормаль больше всего: проекция получается крупнее
    float ax = fabsf(N.x), ay = fabsf(N.y), az = fabsf(N.z);
    int i0, i1;
    if (ax >= ay && ax >= az) { i0 = 1; i1 = 2; }
    else if (ay >= az)        { i0 = 0; i1 = 2; }
    else                      { i0 = 0; i1 = 1; }
    float v[3][2], u[3][2];
    for (int k = 0; k < 3; k++) {
        v[k][0] = Coord(V[k], i0); v[k][1] = Coord(V[k], i1);
        u[k][0] = Coord(U[k], i0); u[k][1] = Coord(U[k], i1);
    }
    for (int i = 0; i < 3; i++)               // рёбра пересекаются
        for (int j = 0; j < 3; j++)
            if (SegmentsCross2(v[i], v[(i + 1) % 3], u[j], u[(j + 1) % 3])) return true;
    return PointInTri2(v[0], u[0], u[1], u[2]) || PointInTri2(u[0], v[0], v[1], v[2]);   // один внутри другого
}

// обход иерархий 

bool Leaf(const TriMesh::Node& n) { return n.left < 0; }

float Volume(const AABB& b)
{
    return (b.max.x - b.min.x) * (b.max.y - b.min.y) * (b.max.z - b.min.z);
}

bool PairNodes(const TriMesh& A, int ia, const TriMesh& B, int ib, long long& tests)
{
    const TriMesh::Node& na = A.nodes[ia];
    const TriMesh::Node& nb = B.nodes[ib];
    if (!na.box.Intersects(nb.box)) return false;          // коробки не пересеклись — всё внутри пропускаем
    if (Leaf(na) && Leaf(nb)) {
        for (int i = na.first; i < na.first + na.count; i++)
            for (int j = nb.first; j < nb.first + nb.count; j++) {
                int ta = A.order[i], tb = B.order[j];
                if (!A.triBox[ta].Intersects(B.triBox[tb])) continue;
                tests++;
                const Vector3* p = &A.v[3 * ta];
                const Vector3* q = &B.v[3 * tb];
                if (TriTriIntersect(p[0], p[1], p[2], q[0], q[1], q[2])) return true;
            }
        return false;
    }
    // спускаемся в больший из двух узлов (как в псевдокоде раздела 2.9)
    if (!Leaf(na) && (Leaf(nb) || Volume(na.box) >= Volume(nb.box)))
        return PairNodes(A, na.left, B, ib, tests) || PairNodes(A, na.right, B, ib, tests);
    return PairNodes(A, ia, B, nb.left, tests) || PairNodes(A, ia, B, nb.right, tests);
}

// луч из точки: сколько раз он пересекает поверхность (тест Мёллера — Трумбора)
bool RayHitsBox(Vector3 o, Vector3 inv, const AABB& b)
{
    float t0 = 0, t1 = 1e30f;
    for (int i = 0; i < 3; i++) {
        float a = (Coord(b.min, i) - Coord(o, i)) * Coord(inv, i);
        float c = (Coord(b.max, i) - Coord(o, i)) * Coord(inv, i);
        if (a > c) std::swap(a, c);
        t0 = std::max(t0, a);
        t1 = std::min(t1, c);
        if (t0 > t1) return false;
    }
    return true;
}

int CountHits(const TriMesh& m, int node, Vector3 o, Vector3 d, Vector3 inv)
{
    const TriMesh::Node& n = m.nodes[node];
    if (!RayHitsBox(o, inv, n.box)) return 0;
    if (!Leaf(n))
        return CountHits(m, n.left, o, d, inv) + CountHits(m, n.right, o, d, inv);
    int hits = 0;
    for (int i = n.first; i < n.first + n.count; i++) {
        const Vector3* p = &m.v[3 * m.order[i]];
        Vector3 e1 = Vector3Subtract(p[1], p[0]), e2 = Vector3Subtract(p[2], p[0]);
        Vector3 h = Vector3CrossProduct(d, e2);
        float det = Vector3DotProduct(e1, h);
        if (fabsf(det) < 1e-12f) continue;               // луч параллелен треугольнику
        float f = 1.0f / det;
        Vector3 s = Vector3Subtract(o, p[0]);
        float u = f * Vector3DotProduct(s, h);
        if (u < 0 || u > 1) continue;
        Vector3 q = Vector3CrossProduct(s, e1);
        float v = f * Vector3DotProduct(d, q);
        if (v < 0 || u + v > 1) continue;
        if (f * Vector3DotProduct(e2, q) > 1e-6f) hits++;
    }
    return hits;
}

// ближайшее пересечение луча с треугольниками; узлы дальше уже найденного попадания пропускаются
bool RayEnter(Vector3 o, Vector3 inv, const AABB& b, float& tEnter)
{
    float t0 = 0, t1 = 1e30f;
    for (int i = 0; i < 3; i++) {
        float a = (Coord(b.min, i) - Coord(o, i)) * Coord(inv, i);
        float c = (Coord(b.max, i) - Coord(o, i)) * Coord(inv, i);
        if (a > c) std::swap(a, c);
        t0 = std::max(t0, a);
        t1 = std::min(t1, c);
        if (t0 > t1) return false;
    }
    tEnter = t0;
    return true;
}

void ClosestHit(const TriMesh& m, int node, Vector3 o, Vector3 d, Vector3 inv, float& best)
{
    const TriMesh::Node& n = m.nodes[node];
    float tEnter;
    if (!RayEnter(o, inv, n.box, tEnter) || tEnter > best) return;
    if (!Leaf(n)) {
        ClosestHit(m, n.left, o, d, inv, best);
        ClosestHit(m, n.right, o, d, inv, best);
        return;
    }
    for (int i = n.first; i < n.first + n.count; i++) {
        const Vector3* p = &m.v[3 * m.order[i]];
        Vector3 e1 = Vector3Subtract(p[1], p[0]), e2 = Vector3Subtract(p[2], p[0]);
        Vector3 h = Vector3CrossProduct(d, e2);
        float det = Vector3DotProduct(e1, h);
        if (fabsf(det) < 1e-12f) continue;
        float f = 1.0f / det;
        Vector3 s = Vector3Subtract(o, p[0]);
        float u = f * Vector3DotProduct(s, h);
        if (u < 0 || u > 1) continue;
        Vector3 q = Vector3CrossProduct(s, e1);
        float v = f * Vector3DotProduct(d, q);
        if (v < 0 || u + v > 1) continue;
        float t = f * Vector3DotProduct(e2, q);
        if (t > 1e-6f && t < best) best = t;
    }
}

bool PointInside(const TriMesh& m, Vector3 p)
{
    const AABB& b = m.nodes[0].box;
    if (p.x < b.min.x || p.x > b.max.x || p.y < b.min.y || p.y > b.max.y || p.z < b.min.z || p.z > b.max.z)
        return false;
    // «неровное» направление, чтобы луч не попадал точно в рёбра и вершины
    Vector3 d = Vector3Normalize({ 0.5773f, 0.5791f, 0.5755f });
    Vector3 inv = { 1.0f / d.x, 1.0f / d.y, 1.0f / d.z };
    return CountHits(m, 0, p, d, inv) % 2 == 1;           // нечётное число пересечений — точка внутри
}

}

//  открытые функции 

bool TriTriIntersect(Vector3 v0, Vector3 v1, Vector3 v2, Vector3 u0, Vector3 u1, Vector3 u2)
{
    const Vector3 V[3] = { v0, v1, v2 }, U[3] = { u0, u1, u2 };
    // допуск растёт с удалением от начала координат (точность float)
    float scale = 1.0f;
    for (const Vector3& p : V) scale = std::max({ scale, fabsf(p.x), fabsf(p.y), fabsf(p.z) });
    for (const Vector3& p : U) scale = std::max({ scale, fabsf(p.x), fabsf(p.y), fabsf(p.z) });
    const float eps = 1e-5f * scale;

    // 1) плоскость первого треугольника: если вершины второго по одну сторону — не пересекаются
    Vector3 N1 = Vector3CrossProduct(Vector3Subtract(v1, v0), Vector3Subtract(v2, v0));
    float len1 = Vector3Length(N1);
    if (len1 < 1e-12f) return false;                      // вырожденный треугольник
    N1 = Vector3Scale(N1, 1.0f / len1);
    float d1 = -Vector3DotProduct(N1, v0);
    float du0 = Vector3DotProduct(N1, u0) + d1, du1 = Vector3DotProduct(N1, u1) + d1, du2 = Vector3DotProduct(N1, u2) + d1;
    if (fabsf(du0) < eps) du0 = 0;
    if (fabsf(du1) < eps) du1 = 0;
    if (fabsf(du2) < eps) du2 = 0;
    if (du0 * du1 > 0 && du0 * du2 > 0) return false;

    // 2) то же для плоскости второго треугольника
    Vector3 N2 = Vector3CrossProduct(Vector3Subtract(u1, u0), Vector3Subtract(u2, u0));
    float len2 = Vector3Length(N2);
    if (len2 < 1e-12f) return false;
    N2 = Vector3Scale(N2, 1.0f / len2);
    float d2 = -Vector3DotProduct(N2, u0);
    float dv0 = Vector3DotProduct(N2, v0) + d2, dv1 = Vector3DotProduct(N2, v1) + d2, dv2 = Vector3DotProduct(N2, v2) + d2;
    if (fabsf(dv0) < eps) dv0 = 0;
    if (fabsf(dv1) < eps) dv1 = 0;
    if (fabsf(dv2) < eps) dv2 = 0;
    if (dv0 * dv1 > 0 && dv0 * dv2 > 0) return false;

    // 3) оба треугольника пересекают линию пересечения плоскостей; сравниваем их отрезки на ней.
    //    Вместо проекции на саму линию берём координату, по которой линия меняется сильнее всего.
    Vector3 D = Vector3CrossProduct(N1, N2);
    float ax = fabsf(D.x), ay = fabsf(D.y), az = fabsf(D.z);
    int idx = (ax >= ay && ax >= az) ? 0 : (ay >= az ? 1 : 2);
    float a1, b1, a2, b2;
    if (!Interval(Coord(v0, idx), Coord(v1, idx), Coord(v2, idx), dv0, dv1, dv2, a1, b1) ||
        !Interval(Coord(u0, idx), Coord(u1, idx), Coord(u2, idx), du0, du1, du2, a2, b2))
        return CoplanarTriTri(N1, V, U);                  // треугольники в одной плоскости
    if (a1 > b1) std::swap(a1, b1);
    if (a2 > b2) std::swap(a2, b2);
    return !(b1 < a2 || b2 < a1);                         // отрезки перекрываются — треугольники пересекаются
}

void TriMesh::Build()
{
    const int n = Triangles();
    triBox.resize(n);
    order.resize(n);
    std::vector<Vector3> center(n);
    for (int i = 0; i < n; i++) {
        triBox[i] = TriBox(v[3 * i], v[3 * i + 1], v[3 * i + 2]);
        center[i] = triBox[i].Center();
        order[i] = i;
    }
    nodes.clear();
    if (n == 0) return;
    nodes.reserve(2 * n);
    // рекурсивное деление: по самой длинной стороне разброса центров, пополам по медиане
    struct Builder {
        TriMesh& m;
        const std::vector<Vector3>& c;
        int Make(int first, int count)
        {
            int id = (int)m.nodes.size();
            m.nodes.push_back({});
            AABB box = m.triBox[m.order[first]];
            AABB cb = { c[m.order[first]], c[m.order[first]] };
            for (int i = first; i < first + count; i++) {
                box = AABB::Merge(box, m.triBox[m.order[i]]);
                cb = AABB::Merge(cb, { c[m.order[i]], c[m.order[i]] });
            }
            m.nodes[id].box = box;
            if (count <= 4) { m.nodes[id].first = first; m.nodes[id].count = count; return id; }
            Vector3 ext = Vector3Subtract(cb.max, cb.min);
            int axis = (ext.x >= ext.y && ext.x >= ext.z) ? 0 : (ext.y >= ext.z ? 1 : 2);
            int half = count / 2;
            std::nth_element(m.order.begin() + first, m.order.begin() + first + half, m.order.begin() + first + count,
                             [&](int a, int b) { return Coord(c[a], axis) < Coord(c[b], axis); });
            int l = Make(first, half);
            int r = Make(first + half, count - half);
            m.nodes[id].left = l;
            m.nodes[id].right = r;
            return id;
        }
    } builder{ *this, center };
    builder.Make(0, n);
}

bool MeshesIntersect(const TriMesh& a, const TriMesh& b, long long& triTests)
{
    if (a.nodes.empty() || b.nodes.empty()) return false;
    if (PairNodes(a, 0, b, 0, triTests)) return true;    // поверхности пересекаются
    // поверхности не пересеклись: либо объекты порознь, либо один целиком внутри другого
    return PointInside(b, a.v[0]) || PointInside(a, b.v[0]);
}

bool NarrowPhase::RayHit(const Scene& scene, int obj, Ray ray, float& distance)
{
    const TriMesh& m = MeshOf(scene, obj);
    if (m.nodes.empty()) return false;
    Vector3 d = Vector3Normalize(ray.direction);
    auto invOf = [](float x) { return fabsf(x) < 1e-12f ? 1e30f : 1.0f / x; };
    Vector3 inv = { invOf(d.x), invOf(d.y), invOf(d.z) };
    float best = 1e30f;
    ClosestHit(m, 0, ray.position, d, inv, best);
    if (best >= 1e30f) return false;
    distance = best;
    return true;
}

const TriMesh& NarrowPhase::MeshOf(const Scene& scene, int obj)
{
    if (cache.size() != scene.objects.size()) cache.assign(scene.objects.size(), Entry{});
    const SceneObject& o = scene.objects[obj];
    Entry& e = cache[obj];
    const float* source = o.model.meshCount > 0 ? o.model.meshes[0].vertices : nullptr;
    bool same = e.valid && e.source == source &&
                memcmp(&e.position, &o.position, sizeof(Vector3)) == 0 &&
                memcmp(&e.scale, &o.scale, sizeof(Vector3)) == 0 &&
                memcmp(&e.transform, &o.model.transform, sizeof(Matrix)) == 0;
    if (same) return e.mesh;

    // мировые координаты вершины — так же, как при отрисовке DrawModelEx:
    // сначала поворот модели (model.transform), потом масштаб и перенос в position
    e.mesh.v.clear();
    for (int k = 0; k < o.model.meshCount; k++) {
        const Mesh& mesh = o.model.meshes[k];
        auto vertex = [&](int i) {
            Vector3 p = { mesh.vertices[3 * i], mesh.vertices[3 * i + 1], mesh.vertices[3 * i + 2] };
            p = Vector3Transform(p, o.model.transform);
            return Vector3Add(Vector3Multiply(p, o.scale), o.position);
        };
        if (mesh.indices)
            for (int t = 0; t < mesh.triangleCount * 3; t++) e.mesh.v.push_back(vertex(mesh.indices[t]));
        else
            for (int t = 0; t < mesh.vertexCount - mesh.vertexCount % 3; t++) e.mesh.v.push_back(vertex(t));
    }
    e.mesh.Build();
    e.valid = true;
    e.version = ++versionCounter;
    e.source = source;
    e.position = o.position;
    e.scale = o.scale;
    e.transform = o.model.transform;
    return e.mesh;
}

std::vector<CollisionPair> NarrowPhase::Filter(const Scene& scene, const std::vector<CollisionPair>& pairs,
                                               NarrowMetrics& m)
{
    auto t0 = std::chrono::steady_clock::now();
    std::vector<CollisionPair> exact;
    if (cache.size() != scene.objects.size()) { cache.assign(scene.objects.size(), Entry{}); pairCache.clear(); }
    if (pairCache.size() > 200000) pairCache.clear();   // в долгой игре пар накапливается много — начинаем заново
    m.pairsIn = (int)pairs.size();
    m.pairsReused = 0;
    for (const CollisionPair& p : pairs) {
        const TriMesh& a = MeshOf(scene, p.a);
        const TriMesh& b = MeshOf(scene, p.b);
        unsigned long long key = ((unsigned long long)(unsigned)p.a << 32) | (unsigned)p.b;
        auto it = pairCache.find(key);
        bool hit;
        if (it != pairCache.end() && it->second.verA == cache[p.a].version && it->second.verB == cache[p.b].version) {
            hit = it->second.hit;                         // никто не двигался — ответ тот же
            m.pairsReused++;
        } else {
            hit = MeshesIntersect(a, b, m.triTests);
            pairCache[key] = { cache[p.a].version, cache[p.b].version, hit };
        }
        if (hit) exact.push_back(p);
    }
    m.pairsOut = (int)exact.size();
    m.timeMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return exact;
}
