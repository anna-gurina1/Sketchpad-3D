#pragma once
#include <vector>
#include <string>
#include "raylib.h"
#include "Scene.h"
#include "Theme.h"

// Отрисовка: 3D-сцена и текст. Все получает параметрами
class Renderer {
public:
    bool showAABB = true;
    float viewWidth = 0;   // ширина области 3D-сцены слева от панели (0 — всё окно)

    // 3D-режим только для области сцены: проекция и центр кадра считаются по ширине viewWidth,
    // поэтому сцена стоит по центру свободной части окна, а не уходит под панель
    void BeginView(const Camera3D& cam) const;
    void EndView() const;
    float ViewWidth() const { return viewWidth > 0 ? viewWidth : (float)GetScreenWidth(); }
    Ray MouseRay(Vector2 mouse, const Camera3D& cam) const;          // луч из точки экрана в область сцены
    Vector2 ToScreen(Vector3 p, const Camera3D& cam) const;          // точка сцены на экране

    void Init();       
    void Shutdown();

    // colliding[i] == true — объект i сейчас участвует в коллизии
    void DrawScene(const Scene& scene, const std::vector<bool>& colliding,
                   int selected, const Camera3D& cam) const;

    void Text(const std::string& s, float x, float y, float size, Color c) const;
    float TextWidth(const std::string& s, float size) const;

private:
    Font font{};
    bool ownFont = false;
    void DrawGroundGrid(const AABB& area) const;
};
