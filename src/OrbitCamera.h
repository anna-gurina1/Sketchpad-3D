#pragma once
#include <cmath>
#include "raylib.h"

// Камера, которая вращается вокруг точки target
// Правая кнопка мыши - вращение, колесо - приближение, средняя кнопка - сдвиг
struct OrbitCamera {
    Vector3 target{5, 4, 0};
    float distance = 18.0f;
    float yaw = -2.2f;     // поворот вокруг вертикали, радианы
    float pitch = 0.75f;   // наклон над горизонтом, радианы

    // плавный перелёт к выбранной паре объектов (FlyTo)
    bool flying = false;
    Vector3 goalTarget{0, 0, 0};
    float goalDistance = 18.0f;

    Camera3D Get() const {
        Camera3D cam{};
        cam.target = target;
        cam.position = { target.x + distance * cosf(pitch) * cosf(yaw),
                         target.y + distance * cosf(pitch) * sinf(yaw),
                         target.z + distance * sinf(pitch) };
        cam.up = { 0, 0, 1 };
        cam.fovy = 45.0f;
        cam.projection = CAMERA_PERSPECTIVE;
        return cam;
    }

    void Update(bool mouseInViewport) {
        Vector2 d = GetMouseDelta();

        // пользователь сам сдвигает или приближает камеру — перелёт прерывается
        if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) || (mouseInViewport && GetMouseWheelMove() != 0))
            flying = false;
        if (flying) {
            // за каждый кадр проходим часть оставшегося пути: быстро в начале, мягко в конце
            float k = 1.0f - expf(-8.0f * GetFrameTime());
            target.x += (goalTarget.x - target.x) * k;
            target.y += (goalTarget.y - target.y) * k;
            target.z += (goalTarget.z - target.z) * k;
            distance += (goalDistance - distance) * k;
            float dx = goalTarget.x - target.x, dy = goalTarget.y - target.y, dz = goalTarget.z - target.z;
            if (dx * dx + dy * dy + dz * dz < 1e-4f && fabsf(goalDistance - distance) < 0.01f) {
                target = goalTarget;
                distance = goalDistance;
                flying = false;
            }
        }
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            yaw   -= d.x * 0.006f;
            pitch += d.y * 0.006f;
            if (pitch > 1.5f)  pitch = 1.5f;
            if (pitch < 0.05f) pitch = 0.05f;
        }
        if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
            // сдвиг цели в плоскости земли вдоль направлений камеры
            float k = distance * 0.0015f;
            target.x += ( sinf(yaw) * d.x + cosf(yaw) * d.y) * k;
            target.y += (-cosf(yaw) * d.x + sinf(yaw) * d.y) * k;
        }
        if (mouseInViewport) {
            distance *= (1.0f - GetMouseWheelMove() * 0.1f);
            if (distance < 2.0f)   distance = 2.0f;
            if (distance > 500.0f) distance = 500.0f;
        }
    }

    //навести камеру на всю сцену
    void Frame(Vector3 min, Vector3 max) {
        target = { (min.x + max.x) / 2, (min.y + max.y) / 2, (min.z + max.z) / 2 };
        float dx = max.x - min.x, dy = max.y - min.y, dz = max.z - min.z;
        distance = sqrtf(dx * dx + dy * dy + dz * dz) * 1.3f + 4.0f;
        flying = false;
    }

    // плавно подлететь к области [min; max] (например, к паре объектов из списка коллизий)
    void FlyTo(Vector3 min, Vector3 max) {
        goalTarget = { (min.x + max.x) / 2, (min.y + max.y) / 2, (min.z + max.z) / 2 };
        float dx = max.x - min.x, dy = max.y - min.y, dz = max.z - min.z;
        goalDistance = sqrtf(dx * dx + dy * dy + dz * dz) * 1.6f + 3.0f;
        if (goalDistance < 2.0f) goalDistance = 2.0f;
        flying = true;
    }
};
