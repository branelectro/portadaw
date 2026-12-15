// The two name badges on the panel, drawn as our own stroked letters so they
// look the same on every machine: a wide, rounded italic for the model and a
// heavy upright for the maker.
#pragma once
#include <cairo.h>
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace ps::wordmark {

// A pen path on a grid 10 units tall (y = 0 is the cap line, 10 the baseline).
struct Pt { double x, y, r = 0; };       // r rounds the corner at this point
struct Stroke { std::vector<Pt> pts; bool closed = false; };
struct Glyph { double width = 0; std::vector<Stroke> strokes; };

inline Stroke box(double w, double r) { return {{{0, 0, r}, {w, 0, r}, {w, 10, r}, {0, 10, r}}, true}; }

// Model lettering: P, R and D leave a notch between the stem and the top bar.
inline Glyph model(char c) {
    constexpr double R = 3.2;
    switch (c) {
        case 'P': return {12, {{{{0, 0}, {12, 0, R}, {12, 5.6, R}, {0, 5.6}}}, {{{0, 3.3}, {0, 10}}}}};
        case 'R': return {12, {{{{0, 0}, {12, 0, R}, {12, 5.6, R}, {0, 5.6}}}, {{{0, 3.3}, {0, 10}}},
                               {{{6, 5.6}, {12, 10}}}}};
        case 'D': return {12.5, {{{{0, 0}, {12.5, 0, 4}, {12.5, 10, 4}, {0, 10}}}, {{{0, 3.3}, {0, 10}}}}};
        case 'O': return {13, {box(13, 3.8)}};
        case 'T': return {11, {{{{0, 0}, {11, 0}}}, {{{5.5, 0}, {5.5, 10}}}}};
        case 'A': return {13, {{{{0, 10}, {6.5, 0, 1.2}, {13, 10}}}, {{{3.6, 6.8}, {9.4, 6.8}}}}};
        case 'W': return {17, {{{{0, 0}, {4, 10}, {8.5, 1}, {13, 10}, {17, 0}}}}};
        case 'M': return {13, {{{{0, 10}, {0.8, 0}, {6.5, 7}, {12.2, 0}, {13, 10}}}}};
        case 'K': return {10.5, {{{{0, 0}, {0, 10}}}, {{{10.5, 0}, {1, 5.3}, {10.5, 10}}}}};
        case 'I': return {0.6, {{{{0.3, 0}, {0.3, 10}}}}};
        case 'v': return {8, {{{{0, 4}, {4, 10}, {8, 4}}}}};
        case '.': return {1.6, {{{{0.8, 9.2}, {0.8, 10.6}}}}};
        case '0': return {9, {box(9, 3)}};
        case '1': return {5, {{{{0, 3}, {5, 0}, {5, 10}}}}};
        case '2': return {9, {{{{0, 0}, {9, 0, R}, {9, 5, R}, {0, 5, R}, {0, 10}, {9, 10}}}}};
        case '3': return {9, {{{{0, 0}, {9, 0, R}, {9, 10, R}, {0, 10}}}, {{{2, 5}, {9, 5}}}}};
        case '4': return {11, {{{{8, 0}, {0, 7}, {11, 7}}}, {{{8, 2.8}, {8, 10}}}}};
        case '5': return {9, {{{{9, 0}, {0, 0}, {0, 4.6}, {9, 4.6, R}, {9, 10, R}, {0, 10}}}}};
        case '6': return {9, {{{{9, 0}, {0, 0, R}, {0, 10, R}, {9, 10, R}, {9, 5, R}, {0, 5}}}}};
        case '7': return {9, {{{{0, 0}, {9, 0}, {3, 10}}}}};
        case '8': return {9, {box(9, 3), {{{0, 5}, {9, 5}}}}};
        case '9': return {9, {{{{0, 10}, {9, 10, R}, {9, 0, R}, {0, 0, R}, {0, 5, R}, {9, 5}}}}};
    }
    return {6, {}};
}

// Maker lettering: geometric capitals for a very thick pen.
inline Glyph maker(char c) {
    switch (c) {
        case 'B': return {8.6, {{{{0, 0}, {7.6, 0, 2.4}, {7.6, 4.8, 2.4}, {0, 4.8}}},
                                {{{0, 4.8}, {8.6, 4.8, 2.6}, {8.6, 10, 2.6}, {0, 10}}}, {{{0, -1.4}, {0, 11.4}}}}};
        case 'R': return {9, {{{{0, 0}, {8.6, 0, 3}, {8.6, 5.4, 3}, {0, 5.4}}}, {{{0, -1.4}, {0, 11.4}}},
                              {{{4.6, 5.4}, {8.8, 11}}}}};
        case 'A': return {11, {{{{0, 11}, {4.4, 0}, {6.6, 0}, {11, 11}}}, {{{2.6, 7.2}, {8.4, 7.2}}}}};
        case 'N': return {8.8, {{{{0, 11.4}, {0, 0}, {8.8, 10}, {8.8, -1.4}}}}};
        case 'E': return {7, {{{{7, 0}, {0, 0}, {0, 10}, {7, 10}}}, {{{0, 4.9}, {6.4, 4.9}}}}};
        case 'L': return {6.6, {{{{0, -1.4}, {0, 10}, {6.6, 10}}}}};
        case 'T': return {8.6, {{{{0, 0}, {8.6, 0}}}, {{{4.3, 0}, {4.3, 11.4}}}}};
        case 'O': return {10, {box(10, 5)}};
        // Lowercase "bdx" for the noise-reduction mark: tall stems, round bowls.
        case 'b': return {7.4, {{{{0, 0}, {0, 10}}}, {{{0, 3.8}, {7.4, 3.8, 3.2}, {7.4, 10, 3.2}, {0, 10}}}}};
        case 'd': return {7.4, {{{{7.4, 0}, {7.4, 10}}}, {{{7.4, 3.8}, {0, 3.8, 3.2}, {0, 10, 3.2}, {7.4, 10}}}}};
        case 'x': return {7.6, {{{{0, 3.8}, {7.6, 10}}}, {{{7.6, 3.8}, {0, 10}}}}};
        case 'C': return {9.4, {{{{9.4, 1.6}, {7.6, 0, 1.5}, {0, 0, 5}, {0, 10, 5}, {7.6, 10, 1.5}, {9.4, 8.4}}}}};
    }
    return {6, {}};
}

inline void trace(cairo_t* cr, const Stroke& s) {
    const size_t n = s.pts.size();
    auto toward = [](const Pt& a, const Pt& b, double d) {
        const double len = std::hypot(b.x - a.x, b.y - a.y);
        const double k = len > 0 ? std::min(d, len / 2) / len : 0;
        return Pt{a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k};
    };
    cairo_new_sub_path(cr);
    for (size_t i = 0; i < n; ++i) {
        const Pt& p = s.pts[i];
        const bool end = !s.closed && (i == 0 || i == n - 1);
        if (p.r <= 0 || end) { cairo_line_to(cr, p.x, p.y); continue; }
        const Pt a = toward(p, s.pts[(i + n - 1) % n], p.r), b = toward(p, s.pts[(i + 1) % n], p.r);
        cairo_line_to(cr, a.x, a.y);
        cairo_curve_to(cr, a.x + (p.x - a.x) * 0.6, a.y + (p.y - a.y) * 0.6,
                       b.x + (p.x - b.x) * 0.6, b.y + (p.y - b.y) * 0.6, b.x, b.y);
    }
    if (s.closed) cairo_close_path(cr);
}

struct Run { std::string text; double cap; };   // cap height in panel units

// Space between letters and between words, in grid units.
inline double letterGap(bool heavy) { return heavy ? 3.9 : 3.0; }
constexpr double kWordSpace = 7;

// Width of the runs when set by draw().
inline double width(const std::vector<Run>& runs, bool heavy, double gapUnits = -1) {
    const double gap = gapUnits >= 0 ? gapUnits : letterGap(heavy), space = kWordSpace;
    double x = 0;
    for (const Run& r : runs)
        for (char c : r.text) {
            const double u = r.cap / 10;
            x += c == ' ' ? space * u : ((heavy ? maker(c) : model(c)).width + gap) * u;
        }
    return runs.empty() ? 0 : x - gap * runs.back().cap / 10;
}

// Set the runs on one baseline, ending at `right`, in the current colour.
inline void draw(cairo_t* cr, double right, double baseline, const std::vector<Run>& runs, bool heavy,
                 double gapUnits = -1, double weightUnits = -1) {
    const double gap = gapUnits >= 0 ? gapUnits : letterGap(heavy), space = kWordSpace,
                 weight = weightUnits > 0 ? weightUnits : heavy ? 2.9 : 2.3, slant = heavy ? 0 : 0.27;
    double x = right - width(runs, heavy, gap);
    for (const Run& r : runs)
        for (char c : r.text) {
            const double u = r.cap / 10;
            if (c == ' ') { x += space * u; continue; }
            const Glyph g = heavy ? maker(c) : model(c);
            cairo_save(cr);
            cairo_translate(cr, x, baseline);
            cairo_scale(cr, u, u);
            cairo_matrix_t shear;
            cairo_matrix_init(&shear, 1, 0, -slant, 1, 0, 0);
            cairo_transform(cr, &shear);
            cairo_translate(cr, 0, -10);
            // The heavy pen is trimmed flat at the cap line and baseline.
            if (heavy) { cairo_rectangle(cr, -3, -weight / 2, g.width + 6, 10 + weight); cairo_clip(cr); }
            cairo_set_line_width(cr, weight);
            cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
            cairo_set_line_join(cr, heavy ? CAIRO_LINE_JOIN_BEVEL : CAIRO_LINE_JOIN_ROUND);
            for (const Stroke& s : g.strokes) trace(cr, s);
            cairo_stroke(cr);
            cairo_restore(cr);
            x += (g.width + gap) * u;
        }
}

// "PORTADAW 414MKII", with the MK small as on a classic badge.
inline std::vector<Run> modelRuns(const std::string& version, double cap) {
    std::vector<Run> r = {{"PORTADAW 414", cap}, {"MK", cap * 0.68}, {"II", cap}};
    if (!version.empty()) r.push_back({"  v" + version, cap * 0.72});
    return r;
}
inline std::vector<Run> noiseRuns(double cap) { return {{"bdx", cap}}; }
inline std::vector<Run> makerRuns(double cap) { return {{"BRANELECTRO", cap}}; }

} // namespace ps::wordmark
