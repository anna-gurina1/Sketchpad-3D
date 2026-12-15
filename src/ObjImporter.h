#pragma once
#include <string>
#include <vector>
#include "Scene.h"
#include "CollisionDetector.h"

// Результат загрузки OBJ-файла
struct ObjImportResult {
    bool ok = false;
    int objects = 0;            // сколько объектов (групп o/g) добавлено в сцену
    long long triangles = 0;    // сколько треугольников всего
    std::string error;          // текст ошибки, если ok == false
};

// Импорт модели формата OBJ (как при выгрузке из BIM-программ):
// каждая группа «o» или «g» становится отдельным объектом сцены со своим AABB,
// многоугольные грани разбиваются на треугольники веером.
// yUp = true: в файле вертикальная ось Y (так пишут большинство программ),
// при загрузке она переводится в ось Z, которая вертикальна в Sketchpad 3D.
ObjImportResult ImportObj(const std::string& path, Scene& scene, bool yUp = true);

// Сохранение сцены в OBJ после редактирования: каждый объект — группа «o» с его именем,
// вершины записываются в мировых координатах (с учётом перемещения), ось Z переводится обратно в Y.
// Получившийся файл снова открывается программой и другими 3D-редакторами.
bool ExportObj(const Scene& scene, const std::string& path, std::string& error, bool yUp = true);

// Отчёт о коллизиях в CSV: разделитель «;» и запятая в дробных числах, как ожидает Excel с русскими
// настройками. Для каждой пары записываются имена объектов и центр области пересечения их AABB.
bool ExportCollisionsCsv(const Scene& scene, const std::vector<CollisionPair>& pairs,
                         const std::string& algorithm, const std::string& path, std::string& error);

// Путь в кодировке UTF-8 (так их отдаёт raylib) для открытия файла: в Windows без этого
// не открываются файлы, в пути к которым есть русские буквы (например, «Документы»)
#include <filesystem>
inline std::filesystem::path Utf8Path(const std::string& s) { return std::filesystem::u8path(s); }
