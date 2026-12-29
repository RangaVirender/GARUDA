#pragma once
#include "class_declarations.h"

// The Detector column holds one set of widgets and they always edit the
// detector selected in its "Editing detector" row. These three functions are
// what makes that work:
//
//   store_active_detector()   widgets -> det_cfg[active]
//   load_active_detector()    det_cfg[active] -> widgets
//   no_of_detectors_changed() applies a new detector count
//
// Everything that reads a detector's settings goes through det_cfg, and
// store_active_detector() runs first at every such point (a detector switch, a
// run, a .gset save), so what is on screen is never lost and never stale.

// Copies the Detector column's widgets into the selected detector's record.
void MyMainFrame::store_active_detector()
{
    DetectorConfig& c = det_cfg[active_det_int - 1];

    c.shape_int = radio_group_selected(det_shape_rbtn, no_of_shapes);
    for (int i = 0; i < no_of_materials; ++i) c.mat_on[i] = det_mat_cbtn[i]->IsOn();
    // The diameter tick is disabled for every shape but the cylinder, and a
    // disabled TGButton has forgotten its checked flag - det_dia_on is the
    // durable record, exactly as it is for the isotope picker's ticks.
    c.dia_on = det_dia_on;

    c.inner_radius = det_inner_radius_entry->GetNumber();
    c.outer_radius = det_outer_radius_entry->GetNumber();
    c.length       = det_length_entry->GetNumber();
    c.radius_unit  = det_radius_unit_sel->GetSelected();

    c.source_dis      = det_source_dis_entry->GetNumber(); // unit is source_unit_sel, shared across detectors
    c.angle_deg       = det_angle_entry->GetNumber();
    c.azimuth_deg     = det_azimuth_entry->GetNumber();
    c.roll_deg        = det_roll_entry->GetNumber();

    // al_cover_on is the durable flag apply_optional_component_state() keeps
    // in step with the checkbox, so it is right even while the box is
    // disabled - same reason det_dia_on is used above.
    c.al_cover_on  = al_cover_on;
    c.al_curved_thickness = al_curved_thickness_entry->GetNumber();
    c.al_front_thickness  = al_front_thickness_entry->GetNumber();
    // The material ints, not the buttons: a disabled radio group has forgotten
    // which of its buttons was checked, same reason as al_cover_on above.
    c.al_curved_material_int = al_curved_material_int;
    c.al_front_material_int  = al_front_material_int;
    c.al_gap       = al_gap_entry->GetNumber();
    c.al_unit      = al_unit_sel->GetSelected();
}

// Paints the selected detector's record onto the widgets, and brings along
// everything that follows from it.
void MyMainFrame::load_active_detector()
{
    const DetectorConfig& c = det_cfg[active_det_int - 1];

    det_shape_int = c.shape_int;
    set_radio_group(det_shape_rbtn, no_of_shapes, c.shape_int);

    for (int i = 0; i < no_of_materials; ++i)
        det_mat_cbtn[i]->SetState(c.mat_on[i] ? kButtonDown : kButtonUp, kFALSE);

    det_dia_on = c.dia_on;

    det_inner_radius_entry->SetNumber(c.inner_radius);
    det_outer_radius_entry->SetNumber(c.outer_radius);
    det_length_entry->SetNumber(c.length);
    det_radius_unit_sel->Select(c.radius_unit, kFALSE);

    det_source_dis_entry->SetNumber(c.source_dis);
    det_angle_entry->SetNumber(c.angle_deg);
    det_azimuth_entry->SetNumber(c.azimuth_deg);
    det_roll_entry->SetNumber(c.roll_deg);

    al_curved_thickness_entry->SetNumber(c.al_curved_thickness);
    al_front_thickness_entry->SetNumber(c.al_front_thickness);
    al_gap_entry->SetNumber(c.al_gap);
    al_unit_sel->Select(c.al_unit, kFALSE);
    // Both material selections are recorded before the tick is applied below,
    // so the on_toggle that re-enables the two groups checks this detector's
    // buttons and not the outgoing detector's.
    al_curved_material_int = c.al_curved_material_int;
    al_front_material_int  = c.al_front_material_int;
    set_radio_group(al_curved_material_rbtn, no_of_cover_materials, al_curved_material_int);
    set_radio_group(al_front_material_rbtn,  no_of_cover_materials, al_front_material_int);
    // Goes through the optional-component registry rather than setting the
    // checkbox directly, so the tick, al_cover_on, al_cover_status_string and
    // the entries' and material groups' enabled state all move together - the
    // same path the checkbox's own click and a .gset load take.
    if (OptionalComponentDef* al = find_optional_component("al_cover"))
    {
        al->checkbox->SetState(c.al_cover_on ? kButtonDown : kButtonUp, kFALSE);
        apply_optional_component_state(*al, c.al_cover_on);
    }

    // Retitles the three dimension captions for this detector's shape, resets
    // the diameter tick's availability, and refreshes the Information panel.
    det_shape_selected(c.shape_int);
    // The "= x in"/"= x cm" lines under the entries are not part of any single
    // widget's value, so they have to be repainted for the values just loaded.
    update_unit_conversions();
}

// Switches which detector the column edits.
void MyMainFrame::det_select_radio_clicked(Int_t id)
{
    // Selecting a detector that does not exist at the current count would
    // silently edit a record no run will ever use, so put the button back.
    if (id < 1 || id > no_of_detectors_int)
    {
        set_radio_group(det_select_rbtn, MAX_DETECTORS, active_det_int);
        cout << "\033[33m" << "Detector " << id << " is beyond the current count of "
             << no_of_detectors_int << " - raise 'Number of detectors' first." << "\033[0m" << endl;
        return;
    }

    if (id == active_det_int)
    {
        set_radio_group(det_select_rbtn, MAX_DETECTORS, id); // clicked the one already selected
        return;
    }

    store_active_detector();          // keep the outgoing detector's edits
    active_det_int = id;
    set_radio_group(det_select_rbtn, MAX_DETECTORS, id);
    load_active_detector();           // show the incoming one

    cout << "\033[33m" << "Editing detector " << active_det_int << " of "
         << no_of_detectors_int << "..." << "\033[0m" << endl;
}

// Applies a new detector count.
void MyMainFrame::no_of_detectors_changed()
{
    const int previous_count = no_of_detectors_int;

    int requested = (int)no_of_det_entry->GetNumber();
    if (requested < 1)              requested = 1;
    if (requested > MAX_DETECTORS)  requested = MAX_DETECTORS;
    // The entry's own limits already clamp typed values; this also covers a
    // count arriving from a hand-edited .gset file.
    if ((int)no_of_det_entry->GetNumber() != requested) no_of_det_entry->SetNumber(requested);

    no_of_detectors_int = requested;

    // Detectors being used for the first time start as copies of detector 1
    // rather than as bare defaults: a second detector is nearly always the
    // same kind of crystal at a different angle, so this leaves just the angle
    // to change. Only detectors ABOVE the previous count are seeded, so
    // lowering the count and raising it again does not wipe what was set up.
    if (requested > previous_count)
    {
        // Detector 1's own record may be stale if it is the one on screen.
        store_active_detector();
        for (int i = previous_count; i < requested; ++i) det_cfg[i] = det_cfg[0];
    }

    // Buttons past the count stay visible but greyed out, so the row keeps its
    // size as the count is typed.
    for (int i = 0; i < MAX_DETECTORS; ++i)
        det_select_rbtn[i]->SetEnabled(i < no_of_detectors_int ? kTRUE : kFALSE);

    // Lowering the count out from under the selection would leave the widgets
    // editing a detector that no longer exists.
    if (active_det_int > no_of_detectors_int)
    {
        active_det_int = no_of_detectors_int;
        load_active_detector();
    }
    set_radio_group(det_select_rbtn, MAX_DETECTORS, active_det_int);

    update_info_frame(); // the panel names the detector count and the active one
}

// ---- .gset persistence, per detector -----------------------------------
// The geometry_fields registry (init_geometry_fields(), unit_helpers.h) reads
// and writes WIDGETS, which only ever hold the selected detector's values.
// These four are its per-detector counterpart: same key names, same
// value-then-unit line layout, but reading and writing a DetectorConfig
// record. Detector 1 uses the unprefixed keys the file has always had; the
// rest are prefixed "det<k>_".
//
// Which fields own a unit line matches init_geometry_fields() exactly - the
// second field of each shared-selector pair carries it, so the pair's single
// unit line is written and read once.

// This detector field's value and, if it owns one, its unit; false for an
// unknown key.
bool MyMainFrame::detector_field(const DetectorConfig& c, const char* key,
                                 double& value, const char*& unit_key, int& unit_id) const
{
    unit_key = nullptr;
    unit_id  = 0;

    if      (std::strcmp(key, "det_inner_radius")    == 0) { value = c.inner_radius; }
    else if (std::strcmp(key, "det_outer_radius")    == 0) { value = c.outer_radius;
                                                             unit_key = "det_radius_unit";          unit_id = c.radius_unit; }
    else if (std::strcmp(key, "det_length")          == 0) { value = c.length; } // unit shared with det_outer_radius
    else if (std::strcmp(key, "det_source_distance") == 0) { value = c.source_dis; } // unit is source_unit_sel - see source_pos_unit
    else if (std::strcmp(key, "det_angle_deg")       == 0) { value = c.angle_deg; }   // degrees, no unit selector
    else if (std::strcmp(key, "det_azimuth_deg")     == 0) { value = c.azimuth_deg; } // likewise
    else if (std::strcmp(key, "det_roll_deg")        == 0) { value = c.roll_deg; }    // likewise
    else if (std::strcmp(key, "al_curved_thickness") == 0) { value = c.al_curved_thickness; }
    else if (std::strcmp(key, "al_front_thickness")  == 0) { value = c.al_front_thickness; }
    else if (std::strcmp(key, "al_gap")              == 0) { value = c.al_gap;
                                                             unit_key = "al_unit";                  unit_id = c.al_unit; }
    else return false;

    return true;
}

// The inverse. unit_id is ignored for a field that owns no unit line.
void MyMainFrame::set_detector_field(DetectorConfig& c, const char* key, double value, int unit_id)
{
    if      (std::strcmp(key, "det_inner_radius")    == 0) c.inner_radius = value;
    else if (std::strcmp(key, "det_outer_radius")    == 0) { c.outer_radius = value; c.radius_unit = unit_id; }
    else if (std::strcmp(key, "det_length")          == 0) c.length = value;
    else if (std::strcmp(key, "det_source_distance") == 0) c.source_dis = value;
    else if (std::strcmp(key, "det_angle_deg")       == 0) c.angle_deg = value;
    else if (std::strcmp(key, "det_azimuth_deg")     == 0) c.azimuth_deg = value;
    else if (std::strcmp(key, "det_roll_deg")        == 0) c.roll_deg = value;
    else if (std::strcmp(key, "al_curved_thickness") == 0) c.al_curved_thickness = value;
    else if (std::strcmp(key, "al_front_thickness")  == 0) c.al_front_thickness = value;
    else if (std::strcmp(key, "al_gap")              == 0) { c.al_gap = value; c.al_unit = unit_id; }
}

// Writes "<prefix><key> = <value>" and, if this field owns a unit selector,
// "<prefix><unit_key> = mm|cm|in" right after it - the same two lines
// write_geometry_field() produces, for detector k's record.
void MyMainFrame::write_detector_field(std::ofstream& out, int k, const char* key)
{
    double value = 0.0;
    const char* unit_key = nullptr;
    int unit_id = 0;
    if (!detector_field(det_cfg[k], key, value, unit_key, unit_id)) return;

    const TString key_prefix = (k == 0) ? TString() : TString::Format("det%d_", k + 1);
    out << key_prefix << key << " = " << value << endl;
    if (unit_key)
        out << key_prefix << unit_key << " = " << unit_id_name(unit_id) << "  # mm | cm | in" << endl;
}

// Inverse of write_detector_field(). The default comes from a fresh
// DetectorConfig, so a file that omits a key leaves that field at the same
// value a newly added detector would have. getD/getS are the key-lookup
// lambdas load_settings_button_clicked() builds from the parsed file.
void MyMainFrame::read_detector_field(int k, const char* key,
                                      const std::function<double(const char*, double)>& getD,
                                      const std::function<TString(const char*, const char*)>& getS)
{
    static const DetectorConfig defaults;

    double default_value = 0.0;
    const char* unit_key = nullptr;
    int default_unit_id = 0;
    if (!detector_field(defaults, key, default_value, unit_key, default_unit_id)) return;

    const TString key_prefix = (k == 0) ? TString() : TString::Format("det%d_", k + 1);
    const TString full_key   = key_prefix + key;

    double value   = getD(full_key.Data(), default_value);
    int    unit_id = default_unit_id;
    if (unit_key)
    {
        const TString full_unit_key = key_prefix + unit_key;
        unit_id = unit_id_from_name(getS(full_unit_key.Data(), unit_id_name(default_unit_id).Data()));
    }

    set_detector_field(det_cfg[k], key, value, unit_id);
}

// One detector's parameters for one run, in the fixed units the sim executable
// and the spectrum bookkeeping expect: radii and length in inches, source
// distance in cm, casing thicknesses/gap in mm, angle in degrees. The counterpart of
// the conversions read_sim_params_from_gui() used to do inline for the single
// detector, now done once per detector.
DetectorRun MyMainFrame::resolve_detector(int i, bool batch_mode_on, double batch_value_double, int material_id) const
{
    const DetectorConfig& c = det_cfg[i];
    DetectorRun r;

    r.shape_int    = c.shape_int;
    r.shape_string = shape_table[c.shape_int - 1].sim_token;

    // During a selection batch the caller names the material; otherwise the
    // first ticked box wins, exactly as it did with one detector. The batch
    // only ever drives the detector whose picker it was read from, so
    // material_id is applied to that detector alone - see
    // read_sim_params_from_gui().
    int mat_int = material_id;
    if (mat_int <= 0)
        for (int m = 0; m < no_of_materials; ++m)
            if (c.mat_on[m]) { mat_int = m + 1; break; }
    if (mat_int <= 0) mat_int = 1;
    r.mat_int    = mat_int;
    r.mat_string = material_table[mat_int - 1].sim_token;

    // Cylinder + "Diameter" ticked: both radius entries hold diameters, so
    // halve each into a radius before the unit conversion.
    const bool   entries_are_dia = (c.shape_int == 1 && c.dia_on);
    const double dia_scale       = entries_are_dia ? 0.5 : 1.0;
    const double radius_inch     = unit_id_to_inch(c.radius_unit);

    r.inner_radius = c.inner_radius * dia_scale * radius_inch;
    r.outer_radius = c.outer_radius * dia_scale * radius_inch;
    // A detector-length sweep varies the ACTIVE detector's length only; every
    // other detector keeps the length it was set up with.
    const bool sweeping_this_length = batch_mode_on && batch_quantity_int == 3 && (i + 1) == active_det_int;
    r.length = (sweeping_this_length ? batch_value_double : c.length) * radius_inch;

    // Likewise for a source-distance sweep.
    const bool sweeping_this_distance = batch_mode_on && batch_quantity_int == 2 && (i + 1) == active_det_int;
    r.source_dis  = (sweeping_this_distance ? batch_value_double : c.source_dis) * unit_id_to_cm(source_unit_sel->GetSelected());
    r.angle_deg   = c.angle_deg;
    r.azimuth_deg = c.azimuth_deg;
    r.roll_deg    = c.roll_deg;

    // A switched-off casing contributes zeroes rather than whatever was left
    // in its greyed-out entries, so two runs that differ only there hash and
    // name identically (see canonical_param_string()).
    r.al_cover_on = c.al_cover_on;
    if (c.al_cover_on)
    {
        const double al_mm = unit_id_to_mm(c.al_unit);
        r.al_curved_thickness = c.al_curved_thickness * al_mm;
        r.al_front_thickness  = c.al_front_thickness * al_mm;
        r.al_gap              = c.al_gap * al_mm;
        r.al_curved_material_int = c.al_curved_material_int;
        r.al_front_material_int  = c.al_front_material_int;
    }
    else
    {
        // Same reasoning for the materials as for the thicknesses: a casing
        // that is not built must not put the picker's leftover selection into
        // the hash, or two identical runs would name differently.
        r.al_curved_thickness = 0.0;
        r.al_front_thickness  = 0.0;
        r.al_gap              = 0.0;
        r.al_curved_material_int = 1;
        r.al_front_material_int  = 1;
    }
    r.al_curved_mat_string = cover_material_token(r.al_curved_material_int);
    r.al_front_mat_string  = cover_material_token(r.al_front_material_int);

    return r;
}
