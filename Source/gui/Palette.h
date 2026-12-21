// BABYAGA — Palette.h
// Colour palette sampled from the two reference photographs
// (vintage "RADIATION" monitoring rack + jet-cockpit instrument panel).
// See docs/PALETTE.md for the full analysis.
#pragma once
#include <JuceHeader.h>

namespace bby::ui
{
namespace Palette
{
    // ---- brushed-aluminium chassis (cockpit panel, photo 2) --------------
    const juce::Colour alu        { 0xffDBDCD8 };   // lit aluminium
    const juce::Colour aluMid     { 0xffB6B5B0 };
    const juce::Colour aluShade   { 0xff87847E };
    const juce::Colour aluDeep    { 0xff4F4F4B };

    // ---- anthracite rack plates (photo 1, left bay) -----------------------
    const juce::Colour anthracite     { 0xff16262A };   // blue-teal anthracite
    const juce::Colour anthraciteWarm { 0xff312F2E };
    const juce::Colour graphite       { 0xff232322 };
    const juce::Colour bezel          { 0xff070709 };   // instrument bezels / knob caps

    // ---- bronze / copper rack plates (photo 1, right bay, warm light) -----
    const juce::Colour bronzeDark { 0xff483833 };
    const juce::Colour bronze     { 0xff714232 };
    const juce::Colour copper     { 0xffBC6F4D };
    const juce::Colour copperHi   { 0xffDA8B62 };

    // ---- instrument faces & indicators -----------------------------------
    const juce::Colour gaugeFace  { 0xffEDDBD0 };   // cream meter face
    const juce::Colour gaugeInk   { 0xff1A1614 };
    const juce::Colour amber      { 0xffF38105 };   // indicator lamp, lit
    const juce::Colour amberDim   { 0xff5C2724 };   // indicator lamp, unlit
    const juce::Colour amberGlow  { 0xffFFB347 };
    const juce::Colour pilotTeal  { 0xff0A3440 };   // "A.C." pilot lamp

    // ---- cockpit zone frames (photo 2) used to colour-code ZED modules -----
    const juce::Colour zoneOlive  { 0xff7E8F6A };   // PEAK
    const juce::Colour zoneRed    { 0xffB0503E };   // PROPHET
    const juce::Colour zoneCream  { 0xffDFCEAB };   // JUNO

    // ---- matrix displays: black glass, phosphor-green dots ----------------
    const juce::Colour glass       { 0xff040706 };
    const juce::Colour phosphor    { 0xff8CF0A8 };   // derived from the cockpit's green heading needle
    const juce::Colour phosphorDim { 0xff10291A };

    // ---- typography -------------------------------------------------------
    const juce::Colour engraveLight { 0xffE9DCCB };  // cream engraving on dark metal
    const juce::Colour engraveDark  { 0xff1C1B1A };  // dark engraving on aluminium
}

/** Display names of the three ZED modules (sonic references: Peak · Prophet · Juno). */
inline juce::String zedDisplayName (int i)
{
    static const char* n[] { "DURMITOR", "LOV\xc4\x86" "EN", "PROKLETIJE" };
    return juce::String::fromUTF8 (n[juce::jlimit (0, 2, i)]);
}

enum class Material { Aluminium, Anthracite, Bronze, Graphite };

/** Theme switch: every module faceplate in the same brushed grey metal (engraving dark on light metal).
    Set to false to return to the mixed anthracite / bronze / graphite faceplates. */
constexpr bool kUniformGreyFaceplates = true;

namespace Palette
{
    // ---- walnut case frame ----------------------------------------------
    const juce::Colour woodBase  { 0xff5A3A22 };
    const juce::Colour woodDark  { 0xff32200F };
    const juce::Colour woodLight { 0xff8A5E3A };
}

/** Montserrat faces embedded as binary data. */
struct Fonts
{
    static juce::Font extraBold (float h);
    static juce::Font semiBold (float h);
    static juce::Font medium (float h);
    static juce::Font light (float h);
    static juce::Font thin (float h);
};
} // namespace bby::ui
