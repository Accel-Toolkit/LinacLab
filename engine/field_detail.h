#pragma once
#include "engine.h"

namespace ll::detail {
struct Tubes {
    QVector<double> radii, fractions;
    double fringe;
};
Tubes tubes(const Obj &s);
Field profileField(const Obj &s,int sectionNumber);
void validateProgram(const Obj &program);
} // namespace ll::detail
