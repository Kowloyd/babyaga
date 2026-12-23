// BABYAGA — factory preset tests (no JUCE): renders every one of the 1200 factory presets.
//   c++ -std=c++17 -O2 -ISource tests/preset_tests.cpp -o preset_tests && ./preset_tests
#include "dsp/BabyagaSynth.h"
#include "dsp/presets/FactoryPresets.h"
#include "dsp/Randomizer.h"
#include "PresetAudition.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace bby;
using namespace bby::presets;
using namespace audition;
static int failures = 0;

static void check (const std::string& name, bool ok, const std::string& detail = {})
{
    if (! ok) ++failures;
    std::printf ("  %-58s %s %s\n", name.c_str(), ok ? "OK  " : "FAIL", detail.c_str());
}

int main()
{
    std::printf ("\nFactory presets\n");
    int total = 0;
    for (int b = 0; b < BankCount; ++b)
    {
        const auto& info = bankInfo (b);
        const auto& v = factory (b);
        total += (int) v.size();
        check (std::string (info.name) + ": " + std::to_string (info.factory) + " presets", (int) v.size() == info.factory, std::to_string (v.size()));

        // names unique, alphabetical within category, every category populated
        bool sorted = true, unique = true; std::set<std::string> names;
        std::vector<int> perCat (info.categories.size(), 0);
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (! names.insert (v[i].name).second) unique = false;
            ++perCat[(size_t) v[i].category];
            if (i > 0 && v[i].category == v[i - 1].category && v[i].name < v[i - 1].name) sorted = false;
            if (i > 0 && v[i].category < v[i - 1].category) sorted = false;
        }
        bool allCats = true; for (int c : perCat) if (c == 0) allCats = false;
        check ("  unique names · sorted by category then A–Z · all categories", unique && sorted && allCats);

        // audition every preset
        int silent = 0, loud = 0, bad = 0, matched = 0; double lo = 0, hi = -200;
        std::vector<Features> fs;
        std::string worst;
        for (const auto& pr : v)
        {
            const std::string cat = info.categories[(size_t) pr.category];
            const auto f = audition::audition (context (b, pr.p), noteFor (cat));
            fs.push_back (f);
            if (! f.finite) ++bad;
            if (f.loudDb < kTargetDb - 14.0) { ++silent; worst = pr.name + " (" + cat + ") " + std::to_string (f.loudDb) + " dB"; }
            if (f.peak > 0.885f) ++loud;
            if (std::abs (f.loudDb - kTargetDb) <= 3.0) ++matched;
            lo = std::min (lo, f.loudDb); hi = std::max (hi, f.loudDb);
        }
        check ("  every preset renders finite audio", bad == 0, std::to_string (bad) + " bad");
        check ("  no quiet preset (loudness > target − 14 dB)", silent == 0, std::to_string (silent) + " quiet " + worst);
        // ≥ 90 % on the reference build; 85 % leaves room for compiler / FPU differences (MSVC, arm64)
        check ("  level-matched: ≥ 85 % within ±3 dB of the target", matched * 20 >= (int) v.size() * 17, std::to_string (matched) + "/" + std::to_string (v.size()));
        check ("  none drives the safety limiter (peak ≤ −1 dBFS)", loud == 0, std::to_string (loud) + " at the ceiling");
        double mn = 1e9;
        for (size_t i = 0; i < fs.size(); ++i)
            for (size_t j = i + 1; j < fs.size(); ++j)
            {
                const double dd = std::abs (fs[i].rmsDb - fs[j].rmsDb) / 6.0 + std::abs (std::log (fs[i].bright + 1e-9) - std::log (fs[j].bright + 1e-9))
                                + std::abs (fs[i].attack - fs[j].attack) * 4.0 + std::abs (fs[i].sustain - fs[j].sustain) * 2.0 + std::abs (fs[i].late - fs[j].late);
                mn = std::min (mn, dd);
            }
        check ("  every preset sounds different (no identical twins)", mn > 1.0e-3, "min feature distance " + std::to_string (mn));
        std::printf ("      loudness range %.1f … %.1f dBFS (target %.0f)\n", lo, hi, kTargetDb);
    }
    check ("1200 factory presets in total", total == 1200, std::to_string (total));

    std::printf ("\nScopes\n");
    {
        SynthParams cur; cur.locks[3] = true; cur.zed[1].cutoff = 0.123f; cur.em[2].tune = 5.0f; cur.looper.rec = true;
        const auto& z = factory (Durmitor).front().p;
        SynthParams a = cur; applyScope (Durmitor, z, a);
        check ("DURMITOR preset changes only DURMITOR", a.zed[1].cutoff == 0.123f && a.em[2].tune == 5.0f && a.zed[0].cutoff == z.zed[0].cutoff);
        SynthParams g = cur; applyScope (Global, factory (Global).front().p, g);
        check ("GLOBAL preset keeps LOCKs and looper transport", g.locks[3] && g.looper.rec);
        SynthParams e = cur; applyScope (EngineOne, factory (EngineOne)[5].p, e);
        check ("ENGINE ONE preset leaves ZED alone", e.zed[1].cutoff == 0.123f && e.em[2].tune == factory (EngineOne)[5].p.em[2].tune);
    }

    std::printf ("\nLOCK\n");
    {
        SynthParams p; p.locks[LkEm1 + 2] = true; p.locks[LkFx] = true; p.locks[LkZed1] = true;
        const SynthParams before = p;
        Randomizer r (77);
        r.all (p);
        check ("global RANDOM leaves locked EM 3 untouched", p.em[2].model == before.em[2].model && p.em[2].tune == before.em[2].tune && p.em[2].level == before.em[2].level);
        check ("  … locked FX untouched", p.fx.reverb.on == before.fx.reverb.on && p.fx.sendEjch[1] == before.fx.sendEjch[1]);
        check ("  … locked DURMITOR untouched", p.zed[0].cutoff == before.zed[0].cutoff && p.zed[0].env.attack == before.zed[0].env.attack);
        check ("  … unlocked sections do change", p.em[0].model != before.em[0].model || p.em[0].tune != before.em[0].tune || p.em[0].level != before.em[0].level);
        // 50 global randomisations stay level-safe
        int unsafe = 0;
        for (int k = 0; k < 50; ++k)
        {
            SynthParams q; Randomizer rr ((uint32_t) (k * 31 + 5)); rr.all (q);
            const auto f = audition::audition (q, 48);
            if (! f.finite || f.peak > 0.9f) ++unsafe;
        }
        check ("50 global randomisations (all sections) are safe", unsafe == 0, std::to_string (unsafe) + " unsafe");
    }

    std::printf (failures == 0 ? "\nALL PRESET TESTS PASSED — 0 failure(s)\n" : "\n%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
