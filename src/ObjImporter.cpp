#include "ObjImporter.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

namespace {

// Одна группа файла: имя и треугольники (номера вершин в общем списке)
struct Group {
    std::string name;
    std::vector<int> tri;   // по три номера на треугольник
};

// Цвет по типу элемента: как в BIM-просмотрщиках, конструкции и инженерные сети разными цветами
Color ColorFor(const std::string& name)
{
    auto has = [&](const char* w) { return name.find(w) != std::string::npos; };
    if (has("Колонна") || has("Column"))                   return { 150, 156, 166, 255 };
    if (has("Балка") || has("Beam"))                       return { 196, 164, 120, 255 };
    if (has("Воздуховод") || has("Duct"))                  return {  92, 152, 222, 255 };
    if (has("Труба") || has("Pipe"))                       return {  86, 190, 140, 255 };
    if (has("Лоток") || has("Cable") || has("Tray"))       return { 232, 190,  72, 255 };
    if (has("Плита") || has("Перекрытие") || has("Slab") || has("Floor"))
                                                           return { 200, 204, 214, 70 };   // полупрозрачные
    if (has("Стена") || has("Wall"))                       return { 214, 204, 186, 70 };
    // игровая сцена (make_game_scene.py)
    if (has("Застрявший"))                                 return { 236,  96, 120, 255 };
    if (has("Персонаж"))                                   return {  96, 150, 236, 255 };
    if (has("Ящик"))                                       return { 190, 140,  86, 255 };
    if (has("Бочка"))                                      return { 176,  92,  64, 255 };
    if (has("Дерево"))                                     return {  86, 170,  96, 255 };
    if (has("Камень"))                                     return { 140, 144, 150, 255 };
    if (has("Забор"))                                      return { 214, 190, 140, 255 };
    if (has("Фонарь"))                                     return { 240, 214, 110, 255 };
    // остальные — цвет по хешу имени, чтобы одинаковые типы были одного цвета
    unsigned h = 2166136261u;
    for (unsigned char ch : name.substr(0, name.find(' '))) h = (h ^ ch) * 16777619u;
    return { (unsigned char)(90 + h % 140), (unsigned char)(90 + (h >> 8) % 140), (unsigned char)(90 + (h >> 16) % 140), 255 };
}

// номер вершины из записи грани «v», «v/vt», «v/vt/vn» или «v//vn»; отрицательные — с конца списка
int VertexIndex(const std::string& token, int vertexCount)
{
    int idx = std::atoi(token.c_str());   // atoi читает число до первого «/»
    if (idx < 0) return vertexCount + idx;
    return idx - 1;
}

} // namespace

ObjImportResult ImportObj(const std::string& path, Scene& scene, bool yUp)
{
    ObjImportResult res;
    std::ifstream in(path, std::ios::binary);
    if (!in) { res.error = "не удалось открыть файл"; return res; }

    // 1. чтение файла: вершины общие для всех групп, грани — по группам
    std::vector<Vector3> v;
    std::vector<Group> groups;
    groups.push_back({ "Объект", {} });
    std::string line, tag;
    std::vector<int> face;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() < 2 || line[0] == '#') continue;
        std::istringstream ss(line);
        ss >> tag;
        if (tag == "v") {
            float x = 0, y = 0, z = 0;
            ss >> x >> y >> z;
            v.push_back(yUp ? Vector3{ x, -z, y } : Vector3{ x, y, z });
        } else if (tag == "o" || tag == "g") {
            std::string name;
            std::getline(ss >> std::ws, name);
            if (name.empty()) name = "Объект " + std::to_string(groups.size());
            if (groups.back().tri.empty()) groups.back().name = name;   // пустая группа — просто переименовать
            else groups.push_back({ name, {} });
        } else if (tag == "f") {
            face.clear();
            std::string t;
            while (ss >> t) {
                int i = VertexIndex(t, (int)v.size());
                if (i < 0 || i >= (int)v.size()) { res.error = "неверный номер вершины в грани"; return res; }
                face.push_back(i);
            }
            for (size_t k = 1; k + 1 < face.size(); k++) {   // веер: (0, k, k+1)
                groups.back().tri.push_back(face[0]);
                groups.back().tri.push_back(face[k]);
                groups.back().tri.push_back(face[k + 1]);
            }
        }
        // vt, vn, usemtl, s и прочее не нужны для поиска коллизий
    }
    if (v.empty()) { res.error = "в файле нет вершин"; return res; }

    // 2. каждая непустая группа — отдельный объект сцены
    scene.Clear();
    for (const Group& g : groups) {
        if (g.tri.empty()) continue;
        // центр группы — центр её AABB; вершины сетки хранятся относительно него
        Vector3 lo = { FLT_MAX, FLT_MAX, FLT_MAX }, hi = { -FLT_MAX, -FLT_MAX, -FLT_MAX };
        for (int i : g.tri) {
            lo.x = std::min(lo.x, v[i].x); lo.y = std::min(lo.y, v[i].y); lo.z = std::min(lo.z, v[i].z);
            hi.x = std::max(hi.x, v[i].x); hi.y = std::max(hi.y, v[i].y); hi.z = std::max(hi.z, v[i].z);
        }
        Vector3 c = { (lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2 };

        Mesh mesh = {};
        mesh.vertexCount = (int)g.tri.size();
        mesh.triangleCount = mesh.vertexCount / 3;
        mesh.vertices = (float*)MemAlloc(mesh.vertexCount * 3 * sizeof(float));
        mesh.normals = (float*)MemAlloc(mesh.vertexCount * 3 * sizeof(float));
        for (int t = 0; t < mesh.triangleCount; t++) {
            Vector3 p[3];
            for (int k = 0; k < 3; k++) {
                const Vector3& w = v[g.tri[3 * t + k]];
                p[k] = { w.x - c.x, w.y - c.y, w.z - c.z };
            }
            // нормаль грани (плоское освещение)
            Vector3 a = { p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z };
            Vector3 b = { p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z };
            Vector3 n = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
            float len = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
            if (len > 0) { n.x /= len; n.y /= len; n.z /= len; }
            for (int k = 0; k < 3; k++) {
                int o = 9 * t + 3 * k;
                mesh.vertices[o] = p[k].x; mesh.vertices[o + 1] = p[k].y; mesh.vertices[o + 2] = p[k].z;
                mesh.normals[o] = n.x;     mesh.normals[o + 1] = n.y;     mesh.normals[o + 2] = n.z;
            }
        }
        UploadMesh(&mesh, false);
        scene.AddModel(g.name, LoadModelFromMesh(mesh), c, ColorFor(g.name));
        res.objects++;
        res.triangles += mesh.triangleCount;
    }
    if (res.objects == 0) { res.error = "в файле нет граней"; return res; }
    res.ok = true;
    return res;
}
