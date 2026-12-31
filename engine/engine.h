#pragma once
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStringList>
#include <QVector>
#include <QByteArray>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <functional>

namespace ll {
using Obj = QJsonObject;
using Arr = QJsonArray;
constexpr double C=299792458.;
constexpr double Pi=3.14159265358979323846;
struct Field { double length=0; QVector<double> values; };
struct Element { QString name; double length,aperture; int module; QString category; };
struct Cancelled:std::runtime_error { Cancelled():std::runtime_error("Calculation cancelled"){} };
struct Context {
    std::atomic_bool stop{false};
    std::function<void(int,int)> progress;
    void check() const { if(stop.load()) throw Cancelled(); }
};
[[noreturn]] inline void fail(const QString &s){throw std::runtime_error(s.toStdString());}
// fields
Field fieldFor(const Obj &section);
// Characterize a single cavity at unit drive without tracking a beam.
// All zero bounds select the solver's automatic grid, including its refined
// peak. A custom grid includes both endpoints and has at most 4097 samples.
Arr transitCurve(const Obj &s,int sectionNumber,double betaMin=0,double betaMax=0,
                 double betaStep=0,Context *ctx=nullptr);
Field readField(const QByteArray &bytes);
QByteArray writeEdz(const Field &field);
QByteArray writeAxisTable(const Field &field);
Obj focusing(const Obj &section);
int modulesPerPeriod(const Obj &section);
// A pattern entry overrides the uniform cavities/module for one whole period.
// Indices are local to the section. cavityCount includes all modules and both
// halves of a FODO period in the first periodCount periods.
Obj periodSection(const Obj &section, int zeroBasedPeriod);
int cavityCount(const Obj &section, int periodCount);
double coldAperture(const Obj &section);
QVector<Element> components(const Obj &section, double fieldLength);
double moduleLength(const Obj &section, double fieldLength);
void validate(const Obj &project);
Obj readProgram(const QByteArray &bytes);
QByteArray writeProgram(const Obj &program);
Obj importGen(const QByteArray &bytes, const QString &gapReference="nominal");
QByteArray editGen(const QByteArray &bytes, const Obj &changes,const QString &gapReference="nominal");
Obj inspectGen(const QByteArray &bytes);
Obj replayDat(const QString &path,int substeps=0);
// synthesis
Obj run(const Obj &project, Context &ctx);
void addProfiles(const Obj &project, Obj &result);
double beta(double energy,double mass);
Obj rephase(const Obj &project, const QString &model, Context &ctx);
Obj errorStudy(const Obj &project,int trials,double rmsPct,const QString &distribution,int seed,Context &ctx);
// optics
void analyze(const Obj &project, Obj &result, Context &ctx);
struct Selection{Obj project,result;};
int validateGrid(const Obj &project,const Obj &grid);
Selection search(const Obj &project,const Obj &grid,Context &ctx);
Selection optimize(const Obj &project,Context &ctx);
Obj compare(const Obj &project,Context &ctx);
}
