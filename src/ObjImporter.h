#pragma once
#include <string>
#include "Scene.h"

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
