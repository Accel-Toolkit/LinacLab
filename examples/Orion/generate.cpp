// SPDX-License-Identifier: GPL-3.0-or-later
// Generate Orion from first principles with no input files.
#include "engine.h"
#include "bundle.h"
#include <QCoreApplication>
#include <QDir>
#include <QTextStream>

namespace {
using ll::Obj;
using ll::Arr;
constexpr int samplesPerCell = 24;

// A pi-mode standing wave. The signed integral against cos(pi*u) on
// one normalized cell [-1/2,1/2] is G for the chosen normalization.
Obj field(int cells, double beta, double frequency, double gradient) {
    const double length = cells * beta * ll::C / (2e6 * frequency);
    Arr samples;
    for(int j = 0; j <= cells * samplesPerCell; ++j) {
        const double s = std::sin(ll::Pi * (j % samplesPerCell) / samplesPerCell);
        const double sign = (j / samplesPerCell) % 2 ? -1.0 : 1.0;
        const double value = sign * s * s * gradient * (3 * ll::Pi / 4);
        samples.append(std::round(value * 1e8) / 1e8);
    }
    return {{"length", std::round(length * 1e9) / 1e9}, {"values", samples}};
}
}

namespace {
Obj section(QString name, double exitEnergy, double frequency, double beta,
            int cells, double gradient, int cavities, int group, int start, int end) {
    const Obj magnet{{"kind", group ? "solenoid" : "doublet"},
                     {"length_m", .24}, {"aperture_m", .035}, {"target_deg", 45}};
    Obj s{{"name", name}, {"target_mev", exitEnergy}, {"frequency_mhz", frequency},
          {"beta_g", beta}, {"cells", cells}, {"gradient_mv_m", gradient},
          {"map", field(cells, beta, frequency, gradient)}, {"radius_m", .035},
          {"phase_start_deg", start}, {"phase_end_deg", end}, {"phase_step_deg", 1},
          {"cavities", cavities}, {"modules", 1}, {"gap_m", .095}, {"tail_m", .12},
          {"scale", 1}, {"advance_limit_deg", 82}, {"power_limit_kw", 25},
          {"mode", "auto"}, {"finish", "trim"}, {"focusing", magnet},
          {"magnet_to_module_m", .12}, {"module_to_magnet_m", .09}};
    if(group) {
        s["in_module"] = true;
        s["periods_per_module"] = group;
    }
    return s;
}

Obj baseline() {
    auto bridge = section("Bridge", 62, 400, .31, 3, 7, 1, 3, -25, -19);
    bridge["cavity_pattern"] = Arr{1, 2, 1};
    bridge["program"] = Obj{{"columns", Arr{"period", "transverse_deg_m"}},
                            {"rows", Arr{Arr{1, 48}, Arr{9, 42}}}, {"interpolation", "linear"}};
    const Arr sections{
        section("Capture", 20, 200, .17, 2,  5, 1, 4, -31, -23),
        section("Ramp",    36, 400, .24, 2,  6, 2, 3, -28, -19),
        bridge,
        section("Booster",108, 600, .39, 4,  8, 3, 0, -23, -17),
        section("Exit",   174, 600, .49, 5, 10, 4, 0, -21, -15)
    };
    return {{"name", "Orion · 174 MeV proton linac"}, {"version", 1}, {"substeps", 1},
            {"beam", Obj{{"charge", 1}, {"mass_mev", 938.27208816}, {"current_ma", 2.5}, {"energy_mev", 10}}},
            {"optics", Obj{{"emit_x", .15}, {"emit_y", .15}, {"n_sigma", 4}}}, {"sections", sections}};
}

Obj patternGrid() {
    return {{"objective", "cavities"},
            {"order", Arr{"2.cavity_pattern", "3.cavity_pattern", "4.cavity_pattern", "5.cavities"}},
            {"axes", Obj{
                {"2.cavity_pattern", Arr{"2", "2-3-3-3-3-3", "2-3-3", "3-3-3-2-3-3", "3"}},
                {"3.cavity_pattern", Arr{"1-2-1", "1-1-2", "2-1-1"}},
                {"4.cavity_pattern", Arr{"3", "3-3-3-3-3-2", "3-3-3-3-2-2", "4", "4-4-4-4-1"}},
                {"5.cavities", Arr{3, 4}}
            }}};
}

Obj countGrid() {
    return {{"objective", "length"}, {"order", Arr{"2.cavities", "4.cavities", "5.cavities"}},
            {"axes", Obj{{"2.cavities", Arr{1, 2, 3}}, {"4.cavities", Arr{2, 3, 4}},
                         {"5.cavities", Arr{3, 4, 5}}}}};
}

Obj winner(const Obj &project, const Obj &grid, const QString &label) {
    ll::Context context;
    auto best = ll::search(project, grid, context);
    const int n = best.result["cavities"].toArray().size();
    best.project["name"] = QString("Orion · %1 cavities · %2 scan").arg(n).arg(label);
    return best.project;
}
} // namespace

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    const bool check = args.value(1) == "--check";
    if(args.size() != (check ? 3 : 2) || args.last().isEmpty()) {
        QTextStream(stderr) << "Usage: orion_example [--check] DIRECTORY\n";
        return 2;
    }
    try {
        QDir dir(args.last());
        if(!check && !dir.mkpath(".")) ll::fail("Cannot create " + dir.path());
        auto output = [&](const QString &name, const Obj &data) {
            const QString path = dir.filePath(name + ".json");
            if(check) {
                if(ll::jsonFile(path) != data) ll::fail("Reproduction mismatch in " + path);
            } else {
                if(dir.exists(name + ".json")) ll::fail("Choose an empty directory to avoid replacing " + path);
                ll::saveFile(path, QJsonDocument(data).toJson());
            }
            QTextStream(stdout) << (check ? "Verified " : "Wrote ") << path << '\n';
        };
        const auto design = baseline(), patterns = patternGrid(), counts = countGrid();
        ll::validate(design);
        output("Orion", design);
        output("Orion patterns", patterns);
        output("Orion counts", counts);
        output("Orion optimized", winner(design, patterns, "Pattern"));
        output("Orion alternate", winner(design, counts, "Count"));
    } catch(const std::exception &error) {
        QTextStream(stderr) << error.what() << '\n';
        return 1;
    }
}
