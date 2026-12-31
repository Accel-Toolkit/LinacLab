#pragma once
#include "engine.h"
#include <optional>

class QWidget;
namespace ui {
// Returns a validated project only when the user finishes all four steps.
std::optional<ll::Obj> newProject(QWidget *parent);
}
