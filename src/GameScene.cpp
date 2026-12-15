#include "GameScene.h"
#include <algorithm>
#include <cmath>
#include <cstring>
// raymath.h даёт много предупреждений -Wextra о пустых инициализаторах — это не наш код
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#include "raymath.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace {

constexpr float W = 56.0f;                  // сторона одного сектора арены, м
constexpr float kPi = 3.14159265f;

// Цвета материалов (сетки раскрашены по вершинам, объект рисуется белым)
const Color WOOD = { 186, 138, 84, 255 }, WOOD_DARK = { 140, 100, 60, 255 };
const Color CONCRETE = { 150, 154, 162, 255 }, WALL = { 112, 118, 130, 255 };
const Color BARREL = { 178, 70, 56, 255 }, SAND = { 196, 176, 124, 255 };
const Color TRUNK = { 112, 78, 52, 255 }, LEAVES = { 72, 156, 88, 255 };
const Color METAL = { 70, 76, 88, 255 }, LAMP = { 255, 222, 120, 255 };
const Color SKIN = { 236, 196, 160, 255 }, GUN = { 40, 44, 52, 255 };
const Color PLAYER = { 70, 140, 240, 255 }, PLAYER_LEGS = { 40, 70, 130, 255 };
const Color ENEMY = { 230, 110, 50, 255 }, ENEMY_LEGS = { 110, 60, 40, 255 };
const Color COIN_GOLD = { 255, 204, 64, 255 };
const Color SHOT_PLAYER = { 110, 230, 255, 255 }, SHOT_ENEMY = { 255, 140, 60, 255 };
const Color SHOT_TURRET = { 255, 235, 90, 255 }, SPARK = { 255, 196, 80, 255 };

// Сборщик сетки из коробок и призм. Грани ориентируются наружу автоматически
// (raylib отбрасывает грани, повёрнутые к камере изнанкой).
struct MeshBuilder {
    std::vector<float> v, n;
    std::vector<unsigned char> c;

    void Tri(Vector3 a, Vector3 b, Vector3 d, Color col, Vector3 inside)
    {
        Vector3 nn = Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(d, a));
        Vector3 fc = Vector3Scale(Vector3Add(Vector3Add(a, b), d), 1.0f / 3.0f);
        if (Vector3DotProduct(nn, Vector3Subtract(fc, inside)) < 0) { std::swap(b, d); nn = Vector3Negate(nn); }
        nn = Vector3Normalize(nn);
        for (Vector3 p : { a, b, d }) {
            v.insert(v.end(), { p.x, p.y, p.z });
            n.insert(n.end(), { nn.x, nn.y, nn.z });
            c.insert(c.end(), { col.r, col.g, col.b, col.a });
        }
    }
    void Quad(Vector3 a, Vector3 b, Vector3 d, Vector3 e, Color col, Vector3 inside)
    {
        Tri(a, b, d, col, inside);
        Tri(a, d, e, col, inside);
    }
    void Box(Vector3 mn, Vector3 mx, Color col)
    {
        Vector3 ctr = Vector3Scale(Vector3Add(mn, mx), 0.5f);
        auto P = [&](int i) { return Vector3{ i & 1 ? mx.x : mn.x, i & 2 ? mx.y : mn.y, i & 4 ? mx.z : mn.z }; };
        const int f[6][4] = { {0,1,3,2}, {4,5,7,6}, {0,1,5,4}, {2,3,7,6}, {0,2,6,4}, {1,3,7,5} };
        for (auto& q : f) Quad(P(q[0]), P(q[1]), P(q[2]), P(q[3]), col, ctr);
    }
    // призма: axis 2 — вертикальная (u,w = x,y), axis 1 — вдоль Y (u,w = x,z)
    void Prism(int axis, float cu, float cw, float a0, float a1, float r, int sides, Color col)
    {
        auto P = [&](float u, float w, float a) {
            return axis == 2 ? Vector3{ u, w, a } : Vector3{ u, a, w };
        };
        Vector3 ctr = P(cu, cw, (a0 + a1) / 2);
        for (int k = 0; k < sides; k++) {
            float t0 = 2 * kPi * k / sides, t1 = 2 * kPi * (k + 1) / sides;
            float u0 = cu + r * cosf(t0), w0 = cw + r * sinf(t0);
            float u1 = cu + r * cosf(t1), w1 = cw + r * sinf(t1);
            Quad(P(u0, w0, a0), P(u1, w1, a0), P(u1, w1, a1), P(u0, w0, a1), col, ctr);
            Tri(P(cu, cw, a0), P(u0, w0, a0), P(u1, w1, a0), col, ctr);
            Tri(P(cu, cw, a1), P(u0, w0, a1), P(u1, w1, a1), col, ctr);
        }
    }
    Model Build(Vector3& mn, Vector3& mx) const
    {
        Mesh m{};
        m.vertexCount = (int)v.size() / 3;
        m.triangleCount = m.vertexCount / 3;
        m.vertices = (float*)MemAlloc((unsigned)(v.size() * sizeof(float)));
        m.normals = (float*)MemAlloc((unsigned)(n.size() * sizeof(float)));
        m.colors = (unsigned char*)MemAlloc((unsigned)c.size());
        memcpy(m.vertices, v.data(), v.size() * sizeof(float));
        memcpy(m.normals, n.data(), n.size() * sizeof(float));
        memcpy(m.colors, c.data(), c.size());
        UploadMesh(&m, false);
        mn = { 1e9f, 1e9f, 1e9f };
        mx = { -1e9f, -1e9f, -1e9f };
        for (size_t i = 0; i < v.size(); i += 3) {
            mn = Vector3Min(mn, { v[i], v[i + 1], v[i + 2] });
            mx = Vector3Max(mx, { v[i], v[i + 1], v[i + 2] });
        }
        return LoadModelFromMesh(m);
    }
};

// человечек, смотрит вдоль +X, ноги на z = 0
MeshBuilder Character(Color body, Color legs)
{
    MeshBuilder b;
    b.Box({ -0.15f, -0.20f, 0.00f }, { 0.15f, 0.20f, 0.85f }, legs);
    b.Box({ -0.18f, -0.28f, 0.85f }, { 0.18f, 0.28f, 1.45f }, body);
    b.Box({ -0.13f, -0.13f, 1.47f }, { 0.13f, 0.13f, 1.75f }, SKIN);
    b.Box({  0.05f, -0.34f, 1.15f }, { 0.65f, -0.22f, 1.27f }, GUN);   // оружие в правой руке
    return b;
}

float AngleTo(float from, float to)
{
    float d = to - from;
    while (d > kPi) d -= 2 * kPi;
    while (d < -kPi) d += 2 * kPi;
    return d;
}

Vector3 Rotate(Vector3 p, float yaw)
{
    float c = cosf(yaw), s = sinf(yaw);
    return { p.x * c - p.y * s, p.x * s + p.y * c, p.z };
}

float SegDist(Vector2 p, Vector2 a, Vector2 b)
{
    Vector2 ab = Vector2Subtract(b, a);
    float t = Clamp(Vector2DotProduct(Vector2Subtract(p, a), ab) / Vector2DotProduct(ab, ab), 0, 1);
    return Vector2Distance(p, Vector2Add(a, Vector2Scale(ab, t)));
}

} // namespace

float GameScene::Rand(float a, float b)
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return a + (b - a) * (float)(rng % 100000) / 100000.0f;
}

float GameScene::PathLength() const
{
    float L = 0;
    for (size_t i = 0; i < path.size(); i++) L += Vector3Distance(path[i], path[(i + 1) % path.size()]);
    return L;
}

Vector3 GameScene::PathPoint(float s, Vector3 offset) const
{
    float L = PathLength();
    s = fmodf(s, L);
    if (s < 0) s += L;
    for (size_t i = 0; i < path.size(); i++) {
        Vector3 a = path[i], b = path[(i + 1) % path.size()];
        float d = Vector3Distance(a, b);
        if (s <= d) return Vector3Add(Vector3Lerp(a, b, s / d), offset);
        s -= d;
    }
    return Vector3Add(path[0], offset);
}

// поставить объект в точку с поворотом вокруг Z и пересчитать его AABB
void GameScene::Place(Scene& scene, int obj, Vector3 pos, float yaw)
{
    SceneObject& o = scene.objects[obj];
    const Meta& m = meta[obj];
    o.position = pos;
    o.model.transform = MatrixRotateZ(yaw);
    Vector3 c = Rotate(Vector3Scale(Vector3Add(m.localMin, m.localMax), 0.5f), yaw);
    float hx = (m.localMax.x - m.localMin.x) / 2, hy = (m.localMax.y - m.localMin.y) / 2;
    float cs = fabsf(cosf(yaw)), sn = fabsf(sinf(yaw));
    float ex = cs * hx + sn * hy, ey = sn * hx + cs * hy;
    o.worldBox.min = { pos.x + c.x - ex, pos.y + c.y - ey, pos.z + m.localMin.z };
    o.worldBox.max = { pos.x + c.x + ex, pos.y + c.y + ey, pos.z + m.localMax.z };
}

// убрать неиспользуемую пулю или искру «на склад» под полом: у каждой своё место
void GameScene::Park(Scene& scene, int obj, int slot, float z)
{
    Place(scene, obj, { 1.0f + (slot % 50) * 1.1f, 1.0f + (slot / 50) * 1.1f, z }, 0);
}

void GameScene::Flash(Scene& scene, int obj)
{
    // вспыхивают только персонажи; в ящики и стены попадания видны по искрам
    if (meta[obj].kind != Kind::Player && meta[obj].kind != Kind::Enemy) return;
    meta[obj].flash = 0.12f;
    scene.objects[obj].color = { 255, 235, 140, 255 };
}

bool GameScene::Fire(Scene& scene, int owner, Vector3 from, float yaw, float speed, float life, float spread)
{
    for (Bullet& b : bullets) {
        if (b.owner != owner || b.flying) continue;
        float y = yaw + Rand(-spread, spread);
        b.vel = { cosf(y) * speed, sinf(y) * speed, 0 };
        b.life = life;
        b.flying = true;
        Place(scene, b.obj, from, y);
        shotsFired++;
        return true;
    }
    return false;   // все пули этого стрелка ещё в полёте
}

void GameScene::SpawnSparks(Scene& scene, Vector3 at, Vector3 back, int count)
{
    // искры отлетают назад, навстречу стрелку, — от поверхности, в которую попала пуля
    at = Vector3Add(at, Vector3Scale(back, 0.4f));
    for (Spark& s : sparks) {
        if (count == 0) break;
        if (s.alive) continue;
        float a = Rand(0, 2 * kPi), h = Rand(0.5f, 2.0f);
        Vector3 v = Vector3Scale(back, Rand(2.0f, 4.5f));
        s.vel = { v.x + cosf(a) * h, v.y + sinf(a) * h, Rand(1.5f, 4.5f) };
        s.life = Rand(0.3f, 0.6f);
        s.alive = true;
        Place(scene, s.obj, at, 0);
        count--;
    }
}

void GameScene::Build(Scene& scene, int sectorCount)
{
    scene.Clear();
    *this = GameScene();
    rng = 20261208u;
    sectors = std::clamp(sectorCount, 1, 4);
    arena = W * sectors;   // арена — квадрат из sectors×sectors одинаковых по устройству секторов

    auto add = [&](const std::string& name, const MeshBuilder& mb, Vector3 pos, Kind kind) {
        Meta m;
        m.kind = kind;
        Model model = mb.Build(m.localMin, m.localMax);
        int id = scene.AddModel(name, model, pos, WHITE);
        meta.push_back(m);
        return id;
    };
    int nCrate = 0, nBarrel = 0, nBlock = 0, nBags = 0, nPillar = 0, nLamp = 0, nTree = 0, nWall = 0;

    // --- маршруты: вдоль них препятствия не ставим ---
    path = { {7, 7, 0}, {49, 7, 0}, {49, 49, 0}, {28, 49, 0}, {28, 28, 0}, {7, 28, 0} };
    const Vector2 patrol[8][2] = {
        { {13, 13}, {23, 13} }, { {33, 13}, {43, 13} }, { {13, 21}, {23, 21} }, { {35, 20}, {35, 40} },
        { {42, 20}, {42, 38} }, { {13, 36}, {22, 36} }, { {13, 44}, {22, 44} }, { {33, 44}, {43, 44} } };
    const Vector2 turretAt[4] = { {2.5f, 2.5f}, {W - 2.5f, 2.5f}, {W - 2.5f, W - 2.5f}, {2.5f, W - 2.5f} };
    auto clear = [&](float x, float y, float half) {
        Vector2 p = { x, y };
        for (size_t i = 0; i < path.size(); i++) {
            Vector3 a = path[i], b = path[(i + 1) % path.size()];
            if (SegDist(p, { a.x, a.y }, { b.x, b.y }) < half + 1.7f) return false;
        }
        for (auto& s : patrol) if (SegDist(p, s[0], s[1]) < half + 1.7f) return false;
        for (auto& t : turretAt) if (Vector2Distance(p, t) < half + 2.5f) return false;
        return true;
    };

    // --- стены арены: секции по 4 м с зазором ---
    for (int k = 0; k < 14 * sectors; k++) {
        float a = 4.0f * k + 2.0f;
        const Vector3 at[4] = { {a, -0.3f, 0}, {a, arena + 0.3f, 0}, {-0.3f, a, 0}, {arena + 0.3f, a, 0} };
        for (int s = 0; s < 4; s++) {
            MeshBuilder b;
            if (s < 2) b.Box({ -1.98f, -0.3f, 0 }, { 1.98f, 0.3f, 2.4f }, WALL);
            else       b.Box({ -0.3f, -1.98f, 0 }, { 0.3f, 1.98f, 2.4f }, WALL);
            add("Стена " + std::to_string(++nWall), b, at[s], Kind::Static);
        }
    }

    // --- деревья вокруг арены ---
    for (float x = -11; x < arena + 11; x += 3.3f)
        for (float y = -11; y < arena + 11; y += 3.3f) {
            if (x > -2.2f && x < arena + 2.2f && y > -2.2f && y < arena + 2.2f) continue;
            if (Rand(0, 1) > 0.75f) continue;
            float h = Rand(3.2f, 4.6f), r = Rand(0.9f, 1.25f);
            MeshBuilder b;
            b.Prism(2, 0, 0, 0, h * 0.5f, 0.2f, 6, TRUNK);
            b.Box({ -r, -r, h * 0.42f }, { r, r, h * 0.8f }, LEAVES);
            b.Box({ -r * 0.6f, -r * 0.6f, h * 0.8f }, { r * 0.6f, r * 0.6f, h }, LEAVES);
            add("Дерево " + std::to_string(++nTree), b, { x + Rand(-0.15f, 0.15f), y + Rand(-0.15f, 0.15f), 0 }, Kind::Static);
        }

    // --- укрытия и ящики внутри каждого сектора ---
    for (int sec = 0; sec < sectors * sectors; sec++)
    for (float lx = 3.5f; lx < W - 3; lx += 3.6f)
        for (float ly = 3.5f; ly < W - 3; ly += 3.6f) {
            if (!clear(lx, ly, 1.3f) || Rand(0, 1) > 0.85f) continue;
            const float x = lx + W * (sec % sectors), y = ly + W * (sec / sectors);
            float r = Rand(0, 1);
            if (r < 0.30f) {                                  // штабель ящиков 2×2, сверху 0–4 ящика
                for (int layer = 0; layer < 2; layer++)
                    for (int i = 0; i < 4; i++) {
                        if (layer == 1 && Rand(0, 1) < 0.5f) continue;
                        MeshBuilder b;
                        b.Box({ -0.49f, -0.49f, 0 }, { 0.49f, 0.49f, 0.98f }, layer ? WOOD_DARK : WOOD);
                        float dx = (i & 1) ? 0.51f : -0.51f, dy = (i & 2) ? 0.51f : -0.51f;
                        add("Ящик " + std::to_string(++nCrate), b, { x + dx, y + dy, layer * 1.0f }, Kind::Static);
                    }
            } else if (r < 0.48f) {                           // три бочки
                for (int i = 0; i < 3; i++) {
                    MeshBuilder b;
                    b.Prism(2, 0, 0, 0, 0.95f, 0.32f, 10, BARREL);
                    float a = 2 * kPi * i / 3;
                    add("Бочка " + std::to_string(++nBarrel), b, { x + 0.5f * cosf(a), y + 0.5f * sinf(a), 0 }, Kind::Static);
                }
            } else if (r < 0.63f) {                           // бетонный блок
                MeshBuilder b;
                if (Rand(0, 1) < 0.5f) b.Box({ -1.2f, -0.3f, 0 }, { 1.2f, 0.3f, 1.0f }, CONCRETE);
                else                   b.Box({ -0.3f, -1.2f, 0 }, { 0.3f, 1.2f, 1.0f }, CONCRETE);
                add("Блок " + std::to_string(++nBlock), b, { x, y, 0 }, Kind::Static);
            } else if (r < 0.73f) {                           // мешки с песком
                MeshBuilder b;
                b.Box({ -1.0f, -0.4f, 0 }, { 1.0f, 0.4f, 0.35f }, SAND);
                b.Box({ -0.8f, -0.32f, 0.35f }, { 0.8f, 0.32f, 0.7f }, SAND);
                add("Мешки " + std::to_string(++nBags), b, { x, y, 0 }, Kind::Static);
            } else if (r < 0.83f) {                           // колонна
                MeshBuilder b;
                b.Box({ -0.45f, -0.45f, 0 }, { 0.45f, 0.45f, 3.5f }, CONCRETE);
                add("Колонна " + std::to_string(++nPillar), b, { x, y, 0 }, Kind::Static);
            } else if (r < 0.90f) {                           // фонарь
                MeshBuilder b;
                b.Prism(2, 0, 0, 0, 3.4f, 0.08f, 6, METAL);
                b.Box({ -0.2f, -0.2f, 3.4f }, { 0.2f, 0.2f, 3.7f }, LAMP);
                add("Фонарь " + std::to_string(++nLamp), b, { x, y, 0 }, Kind::Static);
            } else {                                          // большой ящик
                MeshBuilder b;
                b.Box({ -0.8f, -0.8f, 0 }, { 0.8f, 0.8f, 1.6f }, WOOD);
                add("Ящик " + std::to_string(++nCrate), b, { x, y, 0 }, Kind::Static);
            }
        }
    staticCount = (int)meta.size();

    // --- в каждом секторе: игрок, 8 врагов, 4 турели, 20 монет и запас пуль ---
    // Сначала все персонажи и турели, потом пули и искры (номера объектов идут подряд по типам).
    struct SectorShooters { int player; std::vector<int> enemies, turrets; };
    std::vector<SectorShooters> shooters;
    for (int sec = 0; sec < sectors * sectors; sec++) {
        const Vector3 off = { W * (sec % sectors), W * (sec / sectors), 0 };
        SectorShooters sh;
        Runner pl;
        pl.offset = off;
        pl.s = Rand(0, PathLength());
        pl.obj = add("Игрок " + std::to_string(sec + 1), Character(PLAYER, PLAYER_LEGS), PathPoint(pl.s, off), Kind::Player);
        players.push_back(pl);
        sh.player = pl.obj;
        for (int i = 0; i < 8; i++) {
            Enemy e;
            e.a = { off.x + patrol[i][0].x, off.y + patrol[i][0].y, 0 };
            e.b = { off.x + patrol[i][1].x, off.y + patrol[i][1].y, 0 };
            e.t = Rand(0, 1);
            e.dir = Rand(0, 1) < 0.5f ? 1.0f : -1.0f;
            e.cooldown = Rand(0, 1);
            e.obj = add("Враг " + std::to_string(enemies.size() + 1), Character(ENEMY, ENEMY_LEGS), e.a, Kind::Enemy);
            enemies.push_back(e);
            sh.enemies.push_back(e.obj);
        }
        for (int i = 0; i < 4; i++) {
            MeshBuilder b;
            b.Box({ -0.6f, -0.6f, 0 }, { 0.6f, 0.6f, 0.9f }, METAL);
            b.Box({ -0.4f, -0.4f, 0.9f }, { 0.4f, 0.4f, 1.4f }, CONCRETE);
            b.Box({ 0.3f, -0.08f, 1.12f }, { 1.1f, 0.08f, 1.28f }, GUN);
            Turret t;
            t.baseYaw = atan2f(W / 2 - turretAt[i].y, W / 2 - turretAt[i].x);   // смотрит в центр сектора
            t.phase = (float)turrets.size() * 1.7f;
            t.cooldown = Rand(0, 0.1f);
            t.obj = add("Турель " + std::to_string(turrets.size() + 1), b,
                        { off.x + turretAt[i].x, off.y + turretAt[i].y, 0 }, Kind::Turret);
            turrets.push_back(t);
            sh.turrets.push_back(t.obj);
        }
        for (int i = 0; i < 20; i++) {
            MeshBuilder b;
            b.Prism(1, 0, 0, -0.04f, 0.04f, 0.32f, 10, COIN_GOLD);    // монета стоит на ребре
            Coin c;
            c.sector = sec;
            c.obj = add("Монета " + std::to_string(coins.size() + 1), b, PathPoint(8.0f + i * PathLength() / 20, off), Kind::Coin);
            coins.push_back(c);
        }
        shooters.push_back(sh);
    }

    // --- пули: у каждого стрелка свой запас, неиспользуемые лежат под полом ---
    int slot = 0;
    auto addBullets = [&](int owner, int count, Color col, const std::string& name) {
        for (int i = 0; i < count; i++) {
            MeshBuilder b;
            b.Box({ -0.25f, -0.05f, -0.05f }, { 0.25f, 0.05f, 0.05f }, col);
            Bullet bl;
            bl.owner = owner;
            bl.obj = add(name + "." + std::to_string(i + 1), b, { 0, 0, -4 }, Kind::Bullet);
            Park(scene, bl.obj, slot++, -4.0f);
            bullets.push_back(bl);
        }
    };
    for (const SectorShooters& sh : shooters) {
        addBullets(sh.player, 14, SHOT_PLAYER, "Пуля " + scene.objects[sh.player].name);
        for (int e : sh.enemies) addBullets(e, 4, SHOT_ENEMY, "Пуля " + scene.objects[e].name);
        for (int t : sh.turrets) addBullets(t, 36, SHOT_TURRET, "Пуля " + scene.objects[t].name);
    }

    for (int i = 0; i < 160 * sectors * sectors; i++) {
        MeshBuilder b;
        b.Box({ -0.06f, -0.06f, -0.06f }, { 0.06f, 0.06f, 0.06f }, SPARK);
        Spark sp;
        sp.obj = add("Искра " + std::to_string(i + 1), b, { 0, 0, -5.5f }, Kind::Spark);
        Park(scene, sp.obj, i, -5.5f);
        sparks.push_back(sp);
    }

    bulletOf.assign(meta.size(), -1);
    for (size_t i = 0; i < bullets.size(); i++) bulletOf[bullets[i].obj] = (int)i;
    enemyOf.assign(meta.size(), -1);
    for (size_t i = 0; i < enemies.size(); i++) enemyOf[enemies[i].obj] = (int)i;

    Update(scene, 0);   // расставить подвижные объекты
}

void GameScene::Update(Scene& scene, float dt)
{
    dt = std::min(dt, 0.05f);
    time += dt;

    // подсветка после попадания гаснет
    for (size_t i = 0; i < meta.size(); i++)
        if (meta[i].flash > 0 && (meta[i].flash -= dt) <= 0) scene.objects[i].color = WHITE;

    // игроки бегут по маршрутам своих секторов и стреляют в ближайшего врага
    for (Runner& pl : players) {
        pl.s += 4.5f * dt;
        Vector3 pp = PathPoint(pl.s, pl.offset);
        Vector3 ahead = Vector3Subtract(PathPoint(pl.s + 0.5f, pl.offset), pp);
        float wantYaw = atan2f(ahead.y, ahead.x);
        int target = -1;
        float best = 24.0f;
        for (size_t i = 0; i < enemies.size(); i++) {
            if (enemies[i].deadTime > 0) continue;
            float d = Vector3Distance(pp, scene.objects[enemies[i].obj].position);
            if (d < best) { best = d; target = (int)i; }
        }
        if (target >= 0) {
            Vector3 to = Vector3Subtract(scene.objects[enemies[target].obj].position, pp);
            wantYaw = atan2f(to.y, to.x);
        }
        pl.yaw += AngleTo(pl.yaw, wantYaw) * std::min(1.0f, 10.0f * dt);
        Place(scene, pl.obj, pp, pl.yaw);
        pl.cooldown -= dt;
        if (target >= 0 && pl.cooldown <= 0 && fabsf(AngleTo(pl.yaw, wantYaw)) < 0.25f) {
            Vector3 muzzle = Vector3Add(pp, Rotate({ 0.75f, -0.28f, 1.21f }, pl.yaw));
            if (Fire(scene, pl.obj, muzzle, pl.yaw, 26.0f, 1.4f, 0.04f)) pl.cooldown = 0.13f;
        }
    }

    // враги: патруль туда-обратно, стреляют, если игрок рядом; сбитые уходят под пол
    for (Enemy& e : enemies) {
        Vector3 pos;
        if (e.deadTime > 0) {
            e.deadTime -= dt;
            float t = e.deadTime;   // 4 → 0: 1 с уходит, 2 с нет, 1 с поднимается
            float depth = t > 3 ? (4 - t) : (t > 1 ? 1.0f : t);
            pos = Vector3Lerp(e.a, e.b, e.t);
            pos.z = -2.2f * depth;
            if (e.deadTime <= 0) e.hp = 3;
            Place(scene, e.obj, pos, e.yaw);
            continue;
        }
        float len = Vector3Distance(e.a, e.b);
        e.t += e.dir * 2.2f * dt / len;
        if (e.t > 1) { e.t = 1; e.dir = -1; }
        if (e.t < 0) { e.t = 0; e.dir = 1; }
        pos = Vector3Lerp(e.a, e.b, e.t);
        Vector3 to = { 1e9f, 0, 0 };                     // к ближайшему игроку
        for (const Runner& pl : players) {
            Vector3 d = Vector3Subtract(scene.objects[pl.obj].position, pos);
            if (Vector3Length(d) < Vector3Length(to)) to = d;
        }
        bool seesPlayer = Vector3Length(to) < 20.0f;
        Vector3 mv = Vector3Scale(Vector3Subtract(e.b, e.a), e.dir);
        float want = seesPlayer ? atan2f(to.y, to.x) : atan2f(mv.y, mv.x);
        e.yaw += AngleTo(e.yaw, want) * std::min(1.0f, 6.0f * dt);
        Place(scene, e.obj, pos, e.yaw);
        e.cooldown -= dt;
        if (seesPlayer && e.cooldown <= 0 && fabsf(AngleTo(e.yaw, want)) < 0.3f) {
            Vector3 muzzle = Vector3Add(pos, Rotate({ 0.75f, -0.28f, 1.21f }, e.yaw));
            if (Fire(scene, e.obj, muzzle, e.yaw, 20.0f, 2.0f, 0.06f)) e.cooldown = 0.7f + Rand(0, 0.4f);
        }
    }

    // турели поворачиваются туда-обратно и стреляют очередями
    for (Turret& t : turrets) {
        t.yaw = t.baseYaw + 0.75f * sinf(time * 0.7f + t.phase);
        Vector3 pos = scene.objects[t.obj].position;
        Place(scene, t.obj, pos, t.yaw);
        t.cooldown -= dt;
        if (t.cooldown <= 0) {
            Vector3 muzzle = Vector3Add(pos, Rotate({ 1.4f, 0, 1.2f }, t.yaw));
            Fire(scene, t.obj, muzzle, t.yaw, 18.0f, 3.2f, 0.03f);
            t.cooldown = 0.085f;
        }
    }

    // монеты покачиваются и вращаются
    for (size_t i = 0; i < coins.size(); i++) {
        Vector3 p = scene.objects[coins[i].obj].position;
        p.z = 0.9f + 0.15f * sinf(time * 3.0f + i);
        Place(scene, coins[i].obj, p, time * 2.5f + i);
    }

    // пули летят по прямой, пока не попадут или не кончится дальность
    int slot = 0;
    for (Bullet& b : bullets) {
        if (b.flying) {
            b.life -= dt;
            if (b.life <= 0) { b.flying = false; Park(scene, b.obj, slot, -4.0f); }
            else Place(scene, b.obj, Vector3Add(scene.objects[b.obj].position, Vector3Scale(b.vel, dt)),
                       atan2f(b.vel.y, b.vel.x));
        }
        slot++;
    }

    // искры разлетаются и падают
    for (size_t i = 0; i < sparks.size(); i++) {
        Spark& s = sparks[i];
        if (!s.alive) continue;
        s.life -= dt;
        if (s.life <= 0) { s.alive = false; Park(scene, s.obj, (int)i, -5.5f); continue; }
        s.vel.z -= 14.0f * dt;
        Vector3 p = Vector3Add(scene.objects[s.obj].position, Vector3Scale(s.vel, dt));
        if (p.z < 0.07f) { p.z = 0.07f; s.vel = { s.vel.x * 0.5f, s.vel.y * 0.5f, -s.vel.z * 0.3f }; }
        Place(scene, s.obj, p, 0);
    }
}

void GameScene::OnCollisions(Scene& scene, const std::vector<CollisionPair>& pairs)
{
    auto parkBullet = [&](int bi) {
        bullets[bi].flying = false;
        Park(scene, bullets[bi].obj, bi, -4.0f);
    };
    for (const CollisionPair& p : pairs) {
        int a = p.a, b = p.b;
        Kind ka = meta[a].kind, kb = meta[b].kind;

        // игрок подобрал монету — она появляется дальше на маршруте
        if ((ka == Kind::Player && kb == Kind::Coin) || (kb == Kind::Player && ka == Kind::Coin)) {
            int obj = ka == Kind::Coin ? a : b;
            for (const Coin& c : coins) {
                if (c.obj != obj) continue;
                const Runner& pl = players[c.sector];
                Place(scene, obj, PathPoint(pl.s + Rand(15.0f, PathLength() - 15.0f), pl.offset), 0);
            }
            coinsCollected++;
            continue;
        }

        // пуля во что-то попала
        if (kb == Kind::Bullet && ka != Kind::Bullet) { std::swap(a, b); std::swap(ka, kb); }
        if (ka != Kind::Bullet) continue;
        int bi = bulletOf[a];
        if (bi < 0 || !bullets[bi].flying) continue;
        if (kb == Kind::Bullet || kb == Kind::Spark || kb == Kind::Coin) continue;
        if (b == bullets[bi].owner) continue;
        int ei = enemyOf[b];
        if (ei >= 0 && enemies[ei].deadTime > 0) continue;                       // сбитый уже уходит
        if (kb == Kind::Enemy && meta[bullets[bi].owner].kind == Kind::Enemy) continue;   // свои

        SpawnSparks(scene, scene.objects[a].position, Vector3Negate(Vector3Normalize(bullets[bi].vel)), 6);
        Flash(scene, b);
        if (ei >= 0 && --enemies[ei].hp <= 0) { enemies[ei].deadTime = 4.0f; enemiesDown++; }
        if (kb == Kind::Player) hitsOnPlayer++;
        parkBullet(bi);
    }
}

void GameScene::DrawFloor() const
{
    // пол арены и полосы травы вокруг на одной высоте, не перекрываясь (иначе вдали мерцают)
    const Color grass = { 176, 204, 164, 255 }, floor = { 214, 218, 224, 255 };
    const float m = 0.6f, g = 13.0f, h = 0.1f, z = -0.06f;
    DrawCube({ arena / 2, arena / 2, z }, arena + 2 * m, arena + 2 * m, h, floor);
    DrawCube({ arena / 2, -m - g / 2, z }, arena + 2 * (m + g), g, h, grass);
    DrawCube({ arena / 2, arena + m + g / 2, z }, arena + 2 * (m + g), g, h, grass);
    DrawCube({ -m - g / 2, arena / 2, z }, g, arena + 2 * m, h, grass);
    DrawCube({ arena + m + g / 2, arena / 2, z }, g, arena + 2 * m, h, grass);
}

std::string GameScene::Hud() const
{
    int flying = 0;
    for (const Bullet& b : bullets) flying += b.flying;
    return "Монет: " + std::to_string(coinsCollected) + "    Сбито врагов: " + std::to_string(enemiesDown) +
           "    Попаданий в игроков: " + std::to_string(hitsOnPlayer) + "    Пуль в полёте: " + std::to_string(flying);
}
