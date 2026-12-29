#pragma once
// Single source of truth for the 6 selectable detector materials. Every other
// site that used to hand-duplicate this list (the picker's checkbox labels in
// class_definitions.h, the id->name switch in read_sim_params_from_gui.h, the
// info-panel text in rad_source_selected.h, and the material name arrays in
// save/load_settings_button_clicked.h) now reads it from here instead.
// Array order is the picker's 2-per-row grid order; checkbox id = index + 1.
#include <cstring>
#include <cctype>
#include "TString.h"

struct MaterialDef
{
    const char* name;       // checkbox label / .gset det_materials= entry, e.g. "NaI:Tl"
    const char* sim_token;  // short form for det_mat_string: sim command line & filename, e.g. "NaI"
    double      density;    // g/cm3, info panel only
    const char* light_yield; // info panel only, e.g. "~38 ph/keV" or "semiconductor"
    const char* fwhm_662;    // info panel only, e.g. "~7% FWHM @ 662 keV"
};

static const MaterialDef material_table[] = {
    { "NaI:Tl",    "NaI",   3.67, "~38 ph/keV",     "~7% FWHM @ 662 keV" },
    { "LaBr3:Ce",  "LaBr3", 5.08, "~63 ph/keV",     "~3% FWHM @ 662 keV" },
    { "CeBr3",     "CeBr3", 5.10, "~60 ph/keV",     "~4% FWHM @ 662 keV" },
    { "HPGe",      "HPGe",  5.32, "semiconductor",  "~0.2% FWHM @ 662 keV" },
    { "BGO",       "BGO",   7.13, "~9 ph/keV",      "~10% FWHM @ 662 keV" },
    { "LaCl3:Ce",  "LaCl3", 3.85, "~49 ph/keV",     "~4% FWHM @ 662 keV" },
};
static const int no_of_materials_table = sizeof(material_table) / sizeof(material_table[0]);

// The picker's spelling of a name: "LaBr3:Ce" -> "LaBr_{3}:Ce", each run of
// digits subscripted as a chemical formula is written, for the TLatex labels
// built by CreateLatexLabel(). Names without digits (NaI:Tl, HPGe, BGO) come
// back unchanged.
//
// The counterpart of isotope_to_latex() in isotope_table.h, and subscripts
// where that one superscripts: a mass number sits above the symbol, the count
// of atoms in a formula below it. Like that one this is a display form only -
// material_table[i].name stays what the .gset file and every lookup use, and
// sim_token stays what the sim command line does.
inline TString material_to_latex(const char* name)
{
    TString out;
    for (const char* p = name; p && *p; )
    {
        if (!isdigit((unsigned char)*p)) { out.Append(*p++); continue; }
        out.Append("_{");
        while (*p && isdigit((unsigned char)*p)) out.Append(*p++);
        out.Append("}");
    }
    return out;
}

// material_table[i].name lookup by name (e.g. .gset det_materials= entries); nullptr if not found.
inline const MaterialDef* find_material(const char* name)
{
    for (int i = 0; i < no_of_materials_table; ++i)
        if (std::strcmp(material_table[i].name, name) == 0) return &material_table[i];
    return nullptr;
}
