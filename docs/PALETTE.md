# BABYAGA — Colour palette & material language

Derived from the two reference photographs with k-means clustering (12 clusters each) plus point samples of lamps,
gauge faces, needles and painted zone frames. Constants live in `Source/gui/Palette.h`.

## Photo 1 — vintage "RADIATION" monitoring rack (warm-lit)

| Role | Hex | Share / source |
|---|---|---|
| Anthracite-teal rack plate | `#16262A` | 17.6 % — left bay plates, placard |
| Warm anthracite | `#312F2E` | 17.3 % — frame, shadows |
| Bronze-dark panel | `#483833` | 15.3 % |
| Bronze | `#714232` | 7.7 % |
| Copper sheen | `#BC6F4D` / `#DA8B62` | 6 % / 5 % — right bay under warm light |
| Cream gauge face | `#EDDBD0` | meter faces |
| Amber lamp (lit) | `#F38105` | NEG/POS TRIP jewel lamps |
| Amber lamp (unlit) | `#5C2724` | RESET lamps |
| Pilot teal | `#0A3440` | A.C. pilot lamp |

## Photo 2 — jet-cockpit instrument panel

| Role | Hex | Source |
|---|---|---|
| Lit aluminium | `#DBDCD8` | panel highlights (9.2 %) |
| Aluminium mid | `#B6B5B0` | panel body (7.5 %) |
| Aluminium shade | `#87847E` | 5.3 % |
| Deep aluminium | `#4F4F4B` | 4.8 % |
| Bezel black | `#070709` | instrument bezels (23.8 %) |
| Zone olive | `#7E8F6A` | green zone frame → **PEAK** |
| Zone signal red | `#B0503E` | red zone frame → **PROPHET**, RANDOM rings |
| Zone cream | `#DFCEAB` | yellow zone frame → **JUNO** |
| Phosphor green | `#8CF0A8` | heading-needle green → matrix-display dots |

## Materials

* **Brushed aluminium** (chassis, header/footer, master columns): procedural tileable grain, long horizontal brush streaks,
  a light sheen from the upper left, and a bevel lit at the top and shaded at the bottom.
* **Relief metal**: raised plates with drop shadow and slotted screws at random angles; a raised diamond-tread band in the footer;
  the BABYAGA logo is embossed into the aluminium.
* **Anthracite plates** for the six EM modules, **bronze/copper plates** for Texture and Hybrid, matching the two bays of photo 1.
* **Graphite plates in painted zone frames** for the ZED modules, as in the colour-coded zones of the cockpit.
* **Instruments:** cream-faced needle meters, amber jewel lamps, chrome knurled knobs, black bakelite knobs,
  chrome bat-lever toggles, black rubber cap buttons, and black-glass dot-matrix displays (5 × 7 font).

## Case & faceplates (v0.8 theme)

- **All faceplates**: one uniform brushed grey aluminium (`Material::Aluminium`, light), with dark engraved
  captions. Switch: `kUniformGreyFaceplates` in `Source/gui/Palette.h` (set `false` to restore the
  per-module materials).
- **Case frame**: walnut — 22 px side cheeks (vertical grain) and top/bottom strips (horizontal grain),
  procedurally generated tile (`Draw::wood`), lacquer gradient, dark edge.
  `woodDark #32200F` · `woodBase #5A3A22` · `woodLight #8A5E3A`.
- ZED module title bands (sage / brick / cream) stay as the only colour accents to tell the three engines apart.

## Typography

* `BABYAGA` — Montserrat ExtraBold, top left.
* `EMF POLYPHONIC SYNTH` — Montserrat Thin, wide tracking.
* `fiftyONE³` — Montserrat Light + ExtraBold, bottom right.
* Captions — Montserrat SemiBold, engraved (cream on dark metal, dark with a highlight on aluminium).
* Displays and dropdowns — a built-in 5 × 7 dot-matrix font in phosphor green.
