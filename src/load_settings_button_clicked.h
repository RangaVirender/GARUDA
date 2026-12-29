#pragma once
#include <fstream>
#include <string>
#include <memory>
#include "class_declarations.h"
#include "TGFileDialog.h" // TGFileDialog, TGFileInfo, kFDOpen
#include "TObjArray.h"
#include "TObjString.h"

// Reads back a "key = value" text file written by save_settings_button_clicked()
// and applies every value to the matching widget. Unknown/missing keys keep
// the GUI's current value, so a hand-edited file only listing the fields the
// user cares about still loads fine.
void MyMainFrame::load_settings_button_clicked()
{
    gSystem->mkdir("saved_parameters", kTRUE); // no-op if it already exists

    TString cwd = gSystem->WorkingDirectory(); // save current directory

    static const char *file_types[] = {"GARUDA settings files", "*.gset",
                                        "All files",             "*",
                                        0,                       0};
    TGFileInfo file_info;
    file_info.fFileTypes = file_types;
    file_info.fIniDir = StrDup("saved_parameters"); // starting folder; user can browse elsewhere

    new TGFileDialog(gClient->GetRoot(), gClient->GetRoot(), kFDOpen, &file_info);

    gSystem->ChangeDirectory(cwd); // restore original directory

    if (!file_info.fFilename)
    {
        cout << "Load cancelled, no file selected..." << endl;
        return;
    }

    TString in_path = file_info.fFilename;

    ifstream inFile(in_path.Data());
    if (!inFile.is_open())
    {
        cout << "\033[31m" << "ERROR: Unable to open " << in_path << " for reading." << "\033[0m" << endl;
        return;
    }

    std::map<TString, TString> kv;
    std::string line;
    while (std::getline(inFile, line))
    {
        TString tline = line.c_str();
        tline = tline.Strip(TString::kBoth);
        if (tline.IsNull() || tline.BeginsWith("#") || tline.BeginsWith("["))
            continue;

        Ssiz_t eq_pos = tline.First('=');
        if (eq_pos == kNPOS)
            continue;

        TString key = tline(0, eq_pos);
        key = key.Strip(TString::kBoth);

        TString val = tline(eq_pos + 1, tline.Length() - eq_pos - 1);
        Ssiz_t hash_pos = val.First('#');
        if (hash_pos != kNPOS)
            val = val(0, hash_pos);
        val = val.Strip(TString::kBoth);

        kv[key] = val;
    }
    inFile.close();

    auto getS = [&](const char* k, const char* def) -> TString
    {
        auto it = kv.find(k);
        return (it != kv.end() && !it->second.IsNull()) ? it->second : TString(def);
    };
    // TString::Atof()/Atoi() silently return 0 for unparseable text (a typo,
    // a stray comma, a locale-style decimal separator), which would otherwise
    // feed a degenerate 0 straight into the geometry with no warning. Check
    // the text actually looks numeric first and fall back to the default
    // (like a missing key does) when it doesn't.
    auto getD = [&](const char* k, double def) -> double
    {
        auto it = kv.find(k);
        if (it == kv.end() || it->second.IsNull()) return def;
        if (!it->second.IsFloat())
        {
            cout << "\033[33m" << "WARNING: " << k << " = \"" << it->second
                 << "\" is not a number, using default " << def << "\033[0m" << endl;
            return def;
        }
        return it->second.Atof();
    };
    auto getI = [&](const char* k, int def) -> int
    {
        auto it = kv.find(k);
        if (it == kv.end() || it->second.IsNull()) return def;
        if (!it->second.IsFloat())
        {
            cout << "\033[33m" << "WARNING: " << k << " = \"" << it->second
                 << "\" is not a number, using default " << def << "\033[0m" << endl;
            return def;
        }
        return it->second.Atoi();
    };
    // Splits a comma-separated list into ticks against a name table; leaves
    // every entry unticked if the list is empty or names none of them (the
    // caller falls back to ticking the first one, same as an empty picker
    // would never normally happen in the GUI).
    auto apply_ticked_list = [](const TString& csv, const char* const* names, int n, bool* out_ticked)
    {
        for (int i = 0; i < n; ++i) out_ticked[i] = false;
        if (!csv.IsNull())
        {
            std::unique_ptr<TObjArray> toks(csv.Tokenize(","));
            for (int t = 0; t < toks->GetEntries(); ++t)
            {
                TString tok = ((TObjString*)toks->At(t))->GetString();
                tok = tok.Strip(TString::kBoth);
                for (int i = 0; i < n; ++i)
                    if (tok == names[i]) out_ticked[i] = true;
            }
        }
        bool any = false;
        for (int i = 0; i < n; ++i) any = any || out_ticked[i];
        if (!any) out_ticked[0] = true;
    };

    // ---- Radiation source ----
    TString rs = getS("rad_source", "rad_nuclei");
    Int_t rad_source_id = (rs == "rad_gamma")  ? 2
                         : (rs == "rad_proton") ? 3
                         : (rs == "rad_neutron") ? 4
                                                 : 1;
    set_radio_group(rad_source_rbtn, 4, rad_source_id);
    rad_source_int = rad_source_id;

    const char* isotope_names[no_of_isotopes];
    for (Int_t i = 0; i < no_of_isotopes; ++i) isotope_names[i] = isotope_table[i].name;
    bool isotope_ticks[no_of_isotopes];
    apply_ticked_list(getS("isotopes", ""), isotope_names, no_of_isotopes, isotope_ticks);
    for (Int_t i = 0; i < no_of_isotopes; ++i)
    {
        rad_nuclei_cbtn[i]->SetState(isotope_ticks[i] ? kButtonDown : kButtonUp, kFALSE);
        rad_nuclei_on[i] = isotope_ticks[i];
    }

    particle_energy_entry->SetNumber(getD("particle_energy_keV", 662.0));

    // Only the durable flag is set here; the tick itself is applied by the
    // rad_source_selected() call at the bottom of this function, which is also
    // what greys it out again for a nuclei source. Default 0 = full 4pi, so a
    // .gset written before this option existed loads as it always behaved.
    emit_2pi_on = (getI("emit_2pi", 0) != 0);
    emit_2pi_status_string = emit_2pi_on ? "emit_2pi" : "emit_4pi";

    // Source position: no on/off flag to read first (unlike the table/wall/
    // ladder, it is always in effect), just the three values and their shared
    // unit line.
    read_geometry_field("source_pos_y", getD, getS);
    read_geometry_field("source_pos_z", getD, getS);

    // ---- Detectors ----
    // Straight into det_cfg rather than onto the widgets: the Detector column
    // shows one detector at a time, so the widgets are painted once at the end
    // of this block by load_active_detector(). A file without
    // no_of_detectors - anything written before there could be more than one -
    // loads as the single detector it describes.
    no_of_detectors_int = getI("no_of_detectors", 1);
    if (no_of_detectors_int < 1)              no_of_detectors_int = 1;
    if (no_of_detectors_int > MAX_DETECTORS)
    {
        cout << "\033[33m" << "This file asks for " << no_of_detectors_int
             << " detectors; this build supports " << MAX_DETECTORS
             << ", so the rest are ignored." << "\033[0m" << endl;
        no_of_detectors_int = MAX_DETECTORS;
    }
    no_of_det_entry->SetNumber(no_of_detectors_int);

    // Detectors the file does not describe keep whatever they had, so a
    // one-detector file loaded over a three-detector setup does not silently
    // leave two half-configured detectors behind: the count above is what
    // decides how many are used.
    for (Int_t k = 0; k < no_of_detectors_int; ++k)
    {
        DetectorConfig& c = det_cfg[k];
        const TString key_prefix = (k == 0) ? TString() : TString::Format("det%d_", k + 1);

        TString ds = getS((key_prefix + "det_shape").Data(), "cylinder");
        const ShapeDef* ds_match = find_shape(ds.Data());
        c.shape_int = ds_match ? (ds_match - shape_table) + 1 : 1;

        const char* det_mat_names[no_of_materials];
        for (Int_t i = 0; i < no_of_materials; ++i) det_mat_names[i] = material_table[i].name;
        bool det_mat_ticks[no_of_materials];
        apply_ticked_list(getS((key_prefix + "det_materials").Data(), ""), det_mat_names, no_of_materials, det_mat_ticks);
        for (Int_t i = 0; i < no_of_materials; ++i) c.mat_on[i] = det_mat_ticks[i];

        c.dia_on = (getI((key_prefix + "det_diameter_mode").Data(), 0) != 0);

        read_detector_field(k, "det_inner_radius", getD, getS);
        read_detector_field(k, "det_outer_radius", getD, getS);
        read_detector_field(k, "det_length", getD, getS);
        read_detector_field(k, "det_source_distance", getD, getS);
        read_detector_field(k, "det_angle_deg", getD, getS);
        read_detector_field(k, "det_azimuth_deg", getD, getS);
        read_detector_field(k, "det_roll_deg", getD, getS);

        // Each detector has its own casing. The al_cover flag is per detector
        // and so is not read through read_optional_component(), which drives
        // the one shared checkbox; load_active_detector() sets that from the
        // selected detector's flag at the end of this block.
        c.al_cover_on = (getI((key_prefix + "al_cover").Data(), 1) != 0);
        // The casing's curved cover and front disc each carry their own
        // material and thickness. A file written before they could differ has
        // one "al_thickness" and no materials at all, so that value is the
        // default for both thicknesses here and the materials default to
        // aluminium - which reproduces exactly the casing such a file meant.
        static const DetectorConfig cover_defaults;
        const double legacy_al_thickness = getD((key_prefix + "al_thickness").Data(),
                                                cover_defaults.al_curved_thickness);
        c.al_curved_thickness = getD((key_prefix + "al_curved_thickness").Data(), legacy_al_thickness);
        c.al_front_thickness  = getD((key_prefix + "al_front_thickness").Data(),  legacy_al_thickness);
        c.al_curved_material_int = cover_material_id_from_name(getS((key_prefix + "al_curved_material").Data(), "aluminium"));
        c.al_front_material_int  = cover_material_id_from_name(getS((key_prefix + "al_front_material").Data(),  "aluminium"));
        read_detector_field(k, "al_gap", getD, getS); // owns the shared al_unit line
    }

    // The selection may point past the loaded count, and the buttons past it
    // have to be greyed out; both are no_of_detectors_changed()'s job. It
    // seeds detectors above the PREVIOUS count from detector 1, and
    // no_of_detectors_int was set to the loaded count above - so it sees no
    // increase here and leaves the records this block just filled alone.
    if (active_det_int > no_of_detectors_int) active_det_int = no_of_detectors_int;
    no_of_detectors_changed();
    set_radio_group(det_select_rbtn, MAX_DETECTORS, active_det_int);
    load_active_detector(); // paints the selected detector onto the widgets
    Int_t det_shape_id = det_cfg[active_det_int - 1].shape_int;

    // ---- Plastic cover ----
    read_optional_component("plastic_cover", getI);
    read_geometry_field("plastic_diameter", getD, getS);
    read_geometry_field("plastic_thickness", getD, getS);

    // ---- Target ladder ----
    // Material is read before target_ladder so read_optional_component()'s
    // on_toggle (which re-enables the material radio group using the current
    // target_ladder_material_int) sees the value just loaded, not last
    // session's - same ordering as the chamber wall below.
    TString tlm = getS("target_ladder_material", "tantalum");
    target_ladder_material_int = (tlm == "copper") ? 1 : (tlm == "aluminium") ? 2 : 3;
    set_radio_group(target_ladder_material_rbtn, 3, target_ladder_material_int);
    read_optional_component("target_ladder", getI);
    read_geometry_field("target_ladder_side", getD, getS);
    read_geometry_field("target_ladder_hole_dia", getD, getS);
    read_geometry_field("target_ladder_thickness", getD, getS);

    // ---- Chamber wall ----
    // wall_material is read before wall_disc so read_optional_component()'s
    // on_toggle (which re-enables the material radio group using the current
    // wall_material_int) sees the value just loaded, not last session's.
    TString wm = getS("wall_material", "steel");
    wall_material_int = (wm == "aluminium" || wm == "Al") ? 2 : 1;
    set_radio_group(wall_material_rbtn, 2, wall_material_int);
    read_optional_component("wall_disc", getI);
    // A "wall_per_detector" key from an older file is ignored: the chamber
    // wall is a fixed pair of discs now, independent of where the detectors
    // are, so there is no placement to choose.
    read_geometry_field("wall_thickness", getD, getS);
    read_geometry_field("wall_radius", getD, getS);
    read_geometry_field("wall_distance", getD, getS);

    // ---- Wooden table ----
    // No material to read first (the slab is always wood), so unlike the
    // ladder and the wall this is just the flag and then the values.
    read_optional_component("table", getI);
    read_geometry_field("table_length", getD, getS);
    read_geometry_field("table_breadth", getD, getS);
    read_geometry_field("table_height", getD, getS);
    read_geometry_field("table_pos_x", getD, getS);
    read_geometry_field("table_pos_y", getD, getS);
    read_geometry_field("table_pos_z", getD, getS);

    // ---- Run settings ----
    no_of_events_entry->SetNumber(getD("no_of_events", 1.0));
    no_of_threads_entry->SetNumber(getD("no_of_threads", no_of_cores_int));
    // Missing in files saved before there was a seed control: 0, a new seed
    // every run, which is also what the entry defaults to.
    {
        double s = getD("random_seed", 0.0);
        if (s < 0 || s > 2147483647.0) s = 0.0;
        seed_entry->SetIntNumber((Long_t)s);
    }

    // ---- Visualisation ----
    vis_mode_checkbox->SetState(getI("vis_mode", 1) ? kButtonDown : kButtonUp, kFALSE);
    show_axes_checkbox->SetState(getI("show_axes", 1) ? kButtonDown : kButtonUp, kFALSE);
    det_wireframe_checkbox->SetState(getI("det_wireframe", 0) ? kButtonDown : kButtonUp, kFALSE);
    al_wireframe_checkbox->SetState(getI("al_wireframe", 0) ? kButtonDown : kButtonUp, kFALSE);
    plastic_wireframe_checkbox->SetState(getI("plastic_wireframe", 0) ? kButtonDown : kButtonUp, kFALSE);

    // ---- Batch mode ----
    batch_mode_checkbox->SetState(getI("batch_mode", 0) ? kButtonDown : kButtonUp, kFALSE);
    TString bq = getS("batch_quantity", "energy");
    const BatchQuantityDef* loaded_bq = find_batch_quantity(bq);
    batch_quantity_int = loaded_bq ? loaded_bq->id : 1;
    set_radio_group(batch_quantity_rbtn, no_of_batch_quantities, batch_quantity_int);
    batch_min_entry->SetNumber(getD("batch_min", 100.0));
    batch_max_entry->SetNumber(getD("batch_max", 1000.0));
    batch_step_entry->SetNumber(getD("batch_step", 100.0));

    // Re-run the slots that own enabling/disabling and label text so every
    // dependent widget matches the values just loaded (order matters: shape
    // before source, since rad_source_selected's batch lock depends on the
    // final isotope/material tick counts, and both end with
    // update_batch_ui_state()/update_info_frame()). load_active_detector()
    // above already ran det_shape_selected() for the selected detector; this
    // repeat is harmless and keeps the ordering below intact.
    det_shape_selected(det_shape_id);
    rad_source_selected(rad_source_id);
    update_vis_mode_ui_state();
    update_batch_ui_state();
    update_info_frame();
    update_unit_conversions(); // loaded values and units both changed

    cout << "\033[32m" << "Settings loaded from " << in_path << "\033[0m" << endl;

    // Flag an invalid loaded config immediately rather than waiting for the
    // user to hit Run and get the same error mid-launch.
    validate_config();

    return;
}
