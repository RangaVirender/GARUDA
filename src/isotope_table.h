#pragma once
// Single source of truth for the 14 selectable isotopes. Every other site
// that used to hand-duplicate this list (the picker's checkbox labels in
// class_definitions.h, the id->name switch in read_sim_params_from_gui.h, the
// info-panel text in rad_source_selected.h, the peak/BR table in
// export_spec_button_clicked.h, and the isotope name arrays in
// save/load_settings_button_clicked.h) now reads it from here instead.
// Array order is the picker's grid order (CreateCheckGroup's column count in
// class_definitions.h); checkbox id = index + 1.
#include <initializer_list>
#include <cstring>
#include <cctype>
#include "TString.h"

struct IsotopePeak
{
    double      e_kev;
    double      br;    // emission probability per decay (per cascade for sum peaks)
    const char* label;
};

struct IsotopeDef
{
    const char* name;      // checkbox label, .gset isotopes= entry, sim rad_source_data_string
    const char* half_life; // info panel only, e.g. "30.1 y"
    // Gamma lines (keV) with emission probabilities per decay, including
    // coincidence-summing peaks: 1022 from two 511s in positron emitters, and
    // photopeak+511 / cascade-sum peaks where applicable. For 511 the BR is
    // photons per decay (2 x beta+ branch); for sum peaks it is the
    // probability per decay that all constituent photons are emitted.
    // peaks[0] is the primary line used for the info panel's single-line
    // summary; the batch summary reports every line's own efficiency
    // instead (see last_run_peaks in class_declarations.h).
    std::initializer_list<IsotopePeak> peaks;
};

static const IsotopeDef isotope_table[] = {
    { "Cs137", "30.1 y",  { {661.7, 0.851, "Photopeak 661.7"} } },
    { "Co60",  "5.27 y",  { {1173.2, 0.9985, "Photopeak 1173.2"}, {1332.5, 0.9998, "Photopeak 1332.5"},
                            {2505.7, 0.9983, "Sum peak 1173.2+1332.5"} } },
    { "Na22",  "2.60 y",  { {511.0, 1.798, "Annihilation peak 511"}, {1274.5, 0.9994, "Photopeak 1274.5"},
                            {1022.0, 0.899, "Sum peak 511+511"}, {1785.5, 0.899, "Sum peak 1274.5+511"},
                            {2296.5, 0.899, "Sum peak 1274.5+511+511"} } },
    { "Na24",  "15.0 h",  { {1368.6, 0.99994, "Photopeak 1368.6"}, {2754.0, 0.99855, "Photopeak 2754.0"},
                            {4122.6, 0.9985, "Sum peak 1368.6+2754.0"} } },
    { "Ba133", "10.5 y",  { {81.0, 0.329, "Photopeak 81.0"}, {276.4, 0.0716, "Photopeak 276.4"},
                            {302.9, 0.1834, "Photopeak 302.9"}, {356.0, 0.6205, "Photopeak 356.0"},
                            {383.8, 0.0894, "Photopeak 383.8"} } },
    { "Sc44",  "4.0 h",   { {511.0, 1.886, "Annihilation peak 511"}, {1157.0, 0.999, "Photopeak 1157.0"},
                            {1022.0, 0.943, "Sum peak 511+511"}, {1668.0, 0.942, "Sum peak 1157.0+511"},
                            {2179.0, 0.942, "Sum peak 1157.0+511+511"} } },
    { "Sc46",  "83.8 d",  { {889.3, 0.99984, "Photopeak 889.3"}, {1120.5, 0.99987, "Photopeak 1120.5"},
                            {2009.8, 0.9997, "Sum peak 889.3+1120.5"} } },
    { "O14",   "70.6 s",  { {511.0, 1.996, "Annihilation peak 511"}, {2312.6, 0.993, "Photopeak 2312.6"},
                            {1022.0, 0.998, "Sum peak 511+511"}, {2823.6, 0.991, "Sum peak 2312.6+511"},
                            {3334.6, 0.991, "Sum peak 2312.6+511+511"} } },
    { "Nb94",  "20300 y", { {702.6, 0.9979, "Photopeak 702.6"}, {871.1, 0.9989, "Photopeak 871.1"},
                            {1573.7, 0.9968, "Sum peak 702.6+871.1"} } },
    { "Y88",   "106.6 d", { {898.0, 0.9368, "Photopeak 898.0"}, {1836.1, 0.9924, "Photopeak 1836.1"} } },
    { "Cl38",  "37.2 m",  { {1642.7, 0.329, "Photopeak 1642.7"}, {2167.4, 0.440, "Photopeak 2167.4"} } },
    { "Cs134", "2.07 y",  { {563.2, 0.0834, "Photopeak 563.2"}, {569.3, 0.1537, "Photopeak 569.3"},
                            {604.7, 0.9762, "Photopeak 604.7"}, {795.9, 0.8546, "Photopeak 795.9"},
                            {801.9, 0.0869, "Photopeak 801.9"} } },
    { "Sb124", "60.2 d",  { {602.7, 0.9779, "Photopeak 602.7"}, {645.9, 0.0742, "Photopeak 645.9"},
                            {722.8, 0.1076, "Photopeak 722.8"}, {1691.0, 0.4757, "Photopeak 1691.0"},
                            {2090.9, 0.0549, "Photopeak 2090.9"} } },
    { "Hf181", "42.4 d",  { {133.0, 0.4331, "Photopeak 133.0"}, {345.9, 0.1512, "Photopeak 345.9"},
                            {482.2, 0.805, "Photopeak 482.2"} } },
};
static const int no_of_isotopes_table = sizeof(isotope_table) / sizeof(isotope_table[0]);

// The picker's spelling of a name: "Cs137" -> "^{137}Cs", the mass number as a
// leading superscript, for the TLatex labels built by CreateLatexLabel(). The
// names above stay the sim's and the .gset file's spelling - this is a display
// form only, so nothing that reads or writes a name has to change.
//
// Digits become the mass number and letters the symbol, wherever each sits in
// the name; a name with no digits is passed through unchanged.
inline TString isotope_to_latex(const char* name)
{
    TString symbol, mass;
    for (const char* p = name; p && *p; ++p)
        (isdigit((unsigned char)*p) ? mass : symbol).Append(*p);
    if (mass.IsNull()) return symbol;
    return TString::Format("^{%s}%s", mass.Data(), symbol.Data());
}

// isotope_table[i].name lookup by name (e.g. rad_source_data_string); nullptr if not found.
inline const IsotopeDef* find_isotope(const char* name)
{
    for (int i = 0; i < no_of_isotopes_table; ++i)
        if (std::strcmp(isotope_table[i].name, name) == 0) return &isotope_table[i];
    return nullptr;
}
