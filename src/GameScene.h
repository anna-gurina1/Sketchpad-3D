#pragma once
#include <string>
#include <vector>
#include "raylib.h"
#include "Scene.h"
#include "CollisionDetector.h"

// Игровая сцена с движением — маленькая «арена-шутер».
// Игрок бегает по кругу, собирает монеты и стреляет по врагам; враги патрулируют
// и отстреливаются; турели в углах поливают арену очередями; попадания дают искры.
//
// Каждый кадр:
//   1) Update        — двигает персонажей, пули, искры, монеты;
//   2) выбранный алгоритм ищет пересечения AABB (как и для остальных сцен);
//   3) OnCollisions  — превращает найденные пары в игровые события:
//                      пуля попала в ящик/врага, игрок подобрал монету.
// Сама игра столкновений не ищет: без выбранного алгоритма пули летят сквозь всё.
class GameScene {
public:
    void Build(Scene& scene, int sectors = 2);        // заменить сцену ареной из sectors×sectors секторов
    void Update(Scene& scene, float dt);              // шаг анимации
    void OnCollisions(Scene& scene, const std::vector<CollisionPair>& pairs);
    void DrawFloor() const;                           // пол арены (между BeginMode3D/EndMode3D)
    std::string Hud() const;                          // строка счёта для экрана

    int StaticCount() const { return staticCount; }
    int DynamicCount() const { return (int)meta.size() - staticCount; }

private:
    enum class Kind : unsigned char { Static, Player, Enemy, Turret, Bullet, Coin, Spark };

    struct Meta {                 // данные игры для каждого объекта сцены (по его номеру)
        Kind kind = Kind::Static;
        float flash = 0;          // сколько ещё подсвечивать после попадания, с
        Vector3 localMin{}, localMax{};   // границы сетки — для AABB после поворота
    };
    struct Bullet {
        int obj = -1, owner = -1;
        bool flying = false;
        Vector3 vel{};
        float life = 0;
    };
    struct Spark {
        int obj = -1;
        bool alive = false;
        Vector3 vel{};
        float life = 0;
    };
    struct Enemy {
        int obj = -1;
        Vector3 a{}, b{};         // концы маршрута патруля
        float t = 0, dir = 1;     // положение на маршруте 0..1 и направление
        float yaw = 0, cooldown = 0;
        int hp = 3;
        float deadTime = 0;       // >0 — сбит: уходит под пол и возвращается
    };
    struct Turret {
        int obj = -1;
        float baseYaw = 0, phase = 0, yaw = 0, cooldown = 0;
    };

    std::vector<Meta> meta;
    std::vector<Bullet> bullets;
    std::vector<int> bulletOf;    // номер объекта -> номер пули (или -1)
    std::vector<Spark> sparks;
    std::vector<Enemy> enemies;
    std::vector<int> enemyOf;     // номер объекта -> номер врага (или -1)
    std::vector<Turret> turrets;
    struct Runner {               // игрок: бежит по замкнутому маршруту своего сектора
        int obj = -1;
        Vector3 offset{};         // угол сектора
        float s = 0, yaw = 0, cooldown = 0;
    };
    struct Coin { int obj = -1, sector = 0; };
    std::vector<Runner> players;  // по игроку на сектор
    std::vector<Coin> coins;
    std::vector<Vector3> path;    // маршрут игрока внутри сектора (без сдвига)
    int sectors = 1;
    float arena = 56;             // сторона всей арены, м
    float time = 0;
    int staticCount = 0;
    unsigned rng = 1;

    int coinsCollected = 0, enemiesDown = 0, hitsOnPlayer = 0, shotsFired = 0;

    float Rand(float a, float b);
    Vector3 PathPoint(float s, Vector3 offset) const;
    float PathLength() const;
    void Place(Scene& scene, int obj, Vector3 pos, float yaw);
    void Park(Scene& scene, int obj, int slot, float z);
    bool Fire(Scene& scene, int owner, Vector3 from, float yaw, float speed, float life, float spread);
    void SpawnSparks(Scene& scene, Vector3 at, Vector3 back, int n);
    void Flash(Scene& scene, int obj);
};
