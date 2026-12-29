#pragma once
#include <cstring>
#include <cmath>
#include <sstream>
#include <iomanip>
#include "class_declarations.h"

// mm/cm/in radio buttons placed next to a dimension's number entry - see the
// UnitSelector comment in class_declarations.h for why this is three buttons
// rather than the dropdown it replaced, and why the clicks go through a
// MyMainFrame slot instead of a signal of the selector's own.
//
// Each button is an icon-only TGRadioButton with its text in a separate 18px
// TGLabel, and the label forwards its clicks to the button - the same
// decoupling (and for the same clipping reason) as CreateRadioGroup.
//
// One unit per line: the selector is a vertical frame of three single-button
// rows (see the UnitSelector comment for why). The buttons keep their own
// default height here rather than being grown to entry_row_height the way the
// side-by-side radio grids are - three stacked 32px rows would make every
// dimension row nearly a hundred pixels tall.
UnitSelector* MyMainFrame::make_unit_selector(TGCompositeFrame* parent, int default_unit_id)
{
    static const char* const unit_labels[3] = { "mm", "cm", "in" };

    UnitSelector* sel = new UnitSelector(parent);
    // Index into unit_selectors, baked into each button's Connect() below so
    // the shared slot knows which selector was clicked.
    const int sel_index = (int)unit_selectors.size();
    unit_selectors.push_back(sel);

    for (int i = 0; i < 3; ++i)
    {
        TGHorizontalFrame* row = new TGHorizontalFrame(sel);
        sel->AddFrame(row, new TGLayoutHints(kLHintsLeft, 0, 0, 0, 0));

        sel->btn[i] = new TGRadioButton(row, "");
        // One encoded argument rather than two: id = index*10 + unit id, the
        // same baked-in default-argument trick CreateRadioGroup uses.
        sel->btn[i]->Connect("Clicked()", "MyMainFrame", this,
                             Form("unit_selector_clicked(=%d)", sel_index * 10 + i + 1));
        row->AddFrame(sel->btn[i], new TGLayoutHints(kLHintsCenterY, 2, 1, 0, 0));

        TGLabel* lbl = new TGLabel(row, unit_labels[i]);
        set_style(lbl);
        lbl->AddInput(kButtonPressMask);
        label_click_targets[lbl->GetId()] = sel->btn[i];
        // Every unit selector means the same thing, so they all share one
        // Control Info text.
        control_info_targets[lbl->GetId()] = INFO_UNIT_SEL;
        lbl->Connect("ProcessedEvent(Event_t*)", "MyMainFrame", this, "label_click_slot(Event_t*)");
        row->AddFrame(lbl, new TGLayoutHints(kLHintsCenterY, 0, 4, 0, 0));
    }
    sel->Select(default_unit_id, kFALSE);
    return sel;
}

// Shared slot for every unit radio button: `code` is the selector's index in
// unit_selectors times ten plus the clicked unit id (1 = mm, 2 = cm, 3 = in),
// baked into the Connect() by make_unit_selector(). Re-asserts exclusivity
// within that selector (nothing else does - these are plain radio buttons, not
// a TGButtonGroup), then runs the refreshes the old combo's Selected(Int_t)
// signal used to be wired to individually. Both refreshes run for every
// selector: each is cheap, both are safe at any time, and the panels they
// redraw quote units from more than one row.
void MyMainFrame::unit_selector_clicked(Int_t code)
{
    const int index = code / 10;
    if (index < 0 || index >= (int)unit_selectors.size()) return;
    unit_selectors[index]->Select(code % 10);
    show_control_info(INFO_UNIT_SEL);
    update_batch_ui_state(); // batch labels quote the swept quantity's unit
    update_info_frame();     // Information panel quotes the distances live
    update_unit_conversions(); // the other-unit lines under the entries follow the click
}

// Conversion factor from a unit selector id to cm.
double MyMainFrame::unit_id_to_cm(int unit_id) const
{
    switch (unit_id)
    {
    case 1:  return 0.1;  // mm
    case 3:  return CM_PER_INCH; // inch
    default: return 1.0;  // cm
    }
}

// Conversion factor from a unit selector id to inch - the sim's radii/length unit.
double MyMainFrame::unit_id_to_inch(int unit_id) const
{
    return unit_id_to_cm(unit_id) / CM_PER_INCH;
}

// Conversion factor from a unit selector id to mm - the sim's Al/plastic/wall unit.
double MyMainFrame::unit_id_to_mm(int unit_id) const
{
    return unit_id_to_cm(unit_id) * 10.0;
}

TString MyMainFrame::unit_id_name(int unit_id) const
{
    switch (unit_id)
    {
    case 1:  return "mm";
    case 3:  return "in";
    default: return "cm";
    }
}

int MyMainFrame::unit_id_from_name(const TString& name) const
{
    if (name == "mm") return 1;
    if (name == "in") return 3;
    return 2; // cm, and fallback
}

// Fixed-precision string for an already-converted dimension value - the
// ostringstream boilerplate repeated after every read/convert step in
// read_sim_params_from_gui().
std::string MyMainFrame::format_dim(double value, int precision) const
{
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(precision) << value;
    return ss.str();
}

// Populates geometry_fields - see GeometryFieldDef in class_declarations.h.
// Order and unit-ownership match the existing [Plastic cover]/[Target ladder]/
// [Chamber wall] .gset layout exactly (value, value, unit) so
// save_settings_button_clicked() reproduces byte-identical output via a plain
// per-key call. Only the second field of a shared-unit-selector pair (plastic
// dia/thickness, wall thickness/radius) carries the
// unit_key/unit_sel/default_unit - the first leaves them null so the pair's
// single unit line is written/read exactly once.
//
// The DETECTOR fields (the radii, length, source distance, angle and Al
// casing) are deliberately absent: this registry reads and writes widgets, and
// the Detector column's widgets only ever hold the selected detector, so a
// per-detector .gset line cannot come from here. Their counterpart is
// write_detector_field()/read_detector_field() (detector_selection.h), which
// use the same key names and the same value-then-unit layout but read and
// write a DetectorConfig record.
void MyMainFrame::init_geometry_fields()
{
    geometry_fields = {
        { "plastic_diameter",     plastic_dia_entry,        30.0, nullptr,                     nullptr,                  nullptr },
        { "plastic_thickness",    plastic_thickness_entry,  4.0,  "plastic_unit",              plastic_unit_sel,        "mm" },
        { "target_ladder_side",       target_ladder_side_entry,       25.0, nullptr,                    nullptr,                     nullptr },
        { "target_ladder_hole_dia",   target_ladder_hole_dia_entry,   20.0, nullptr,                    nullptr,                     nullptr },
        { "target_ladder_thickness",  target_ladder_thickness_entry,  2.0,  "target_ladder_unit",       target_ladder_unit_sel,     "mm" },
        { "wall_thickness",       wall_thickness_entry,     5.0,  nullptr,                     nullptr,                  nullptr },
        { "wall_radius",          wall_radius_entry,        50.0, "wall_unit",                  wall_unit_sel,           "mm" },
        { "wall_distance",        wall_distance_entry,      5.0,  nullptr,                      nullptr,                  nullptr }, // unit shared with wall_radius's wall_unit
        { "table_length",         table_length_entry,       100.0, nullptr,                     nullptr,                  nullptr },
        { "table_breadth",        table_breadth_entry,      60.0, nullptr,                      nullptr,                  nullptr },
        { "table_height",         table_height_entry,       5.0,  "table_unit",                 table_unit_sel,          "cm" },
        // The table's position row owns a second unit selector of its own,
        // written out under table_pos_z the way table_unit is under the
        // dimensions' last field.
        { "table_pos_x",          table_pos_x_entry,        0.0,  nullptr,                      nullptr,                  nullptr },
        { "table_pos_y",          table_pos_y_entry,        -30.0, nullptr,                     nullptr,                  nullptr },
        { "table_pos_z",          table_pos_z_entry,        0.0,  "table_pos_unit",             table_pos_unit_sel,      "cm" },
        // The source's own position row, same shape as the table's above -
        // one unit selector, owned by the last field, also shared with the
        // Detector column's Source distance entry (see detector_field()'s
        // "det_source_distance" case). No X: see the comment on
        // source_pos_y_entry's row in class_definitions.h.
        { "source_pos_y",        source_pos_y_entry,       0.0,  nullptr,                      nullptr,                  nullptr },
        { "source_pos_z",        source_pos_z_entry,       0.0,  "source_pos_unit",            source_unit_sel,         "cm" },
    };
}

const GeometryFieldDef* MyMainFrame::find_geometry_field(const char* key) const
{
    for (const GeometryFieldDef& f : geometry_fields)
        if (std::strcmp(f.key, key) == 0) return &f;
    return nullptr;
}

// Writes "<key> = <value>" and, if this field owns a unit selector,
// "<unit_key> = mm|cm|in  # mm | cm | in" right after it.
void MyMainFrame::write_geometry_field(std::ofstream& out, const char* key)
{
    const GeometryFieldDef* f = find_geometry_field(key);
    out << f->key << " = " << f->entry->GetNumber() << endl;
    if (f->unit_key)
        out << f->unit_key << " = " << unit_id_name(f->unit_sel->GetSelected()) << "  # mm | cm | in" << endl;
}

// Inverse of write_geometry_field(): applies a loaded value (falling back to
// the field's default) and, if owned, its unit selection. getD/getS are the
// key-lookup lambdas load_settings_button_clicked() builds from the parsed
// .gset file.
void MyMainFrame::read_geometry_field(const char* key,
                                       const std::function<double(const char*, double)>& getD,
                                       const std::function<TString(const char*, const char*)>& getS)
{
    const GeometryFieldDef* f = find_geometry_field(key);
    f->entry->SetNumber(getD(f->key, f->default_val));
    if (f->unit_key)
        f->unit_sel->Select(unit_id_from_name(getS(f->unit_key, f->default_unit)), kFALSE);
}

// Populates optional_components - see OptionalComponentDef in
// class_declarations.h. default_on matches each checkbox's initial SetState()
// in the constructor; on_toggle carries the one piece of behavior beyond
// enabling/disabling entries that isn't shared (the wall's material radio
// group).
void MyMainFrame::init_optional_components()
{
    optional_components = {
        { "al_cover", al_cover_checkbox, &al_cover_status_string, &al_cover_on, true,
          { al_curved_thickness_entry, al_front_thickness_entry, al_gap_entry },
          [this](bool on)
          {
              // Both pieces' material pickers follow the tick, the same way the
              // wall's and the ladder's do.
              set_radio_group_enabled(al_curved_material_rbtn, no_of_cover_materials, on ? kTRUE : kFALSE, al_curved_material_int);
              set_radio_group_enabled(al_front_material_rbtn,  no_of_cover_materials, on ? kTRUE : kFALSE, al_front_material_int);
          },
          /*refresh_info_frame=*/true },
        { "plastic_cover", plastic_cover_checkbox, &plastic_cover_status_string, &plastic_cover_on, true,
          { plastic_dia_entry, plastic_thickness_entry }, nullptr, /*refresh_info_frame=*/false },
        { "target_ladder", target_ladder_checkbox, &target_ladder_status_string, &target_ladder_on, false,
          { target_ladder_side_entry, target_ladder_hole_dia_entry, target_ladder_thickness_entry },
          [this](bool on) { set_radio_group_enabled(target_ladder_material_rbtn, 3, on ? kTRUE : kFALSE, target_ladder_material_int); },
          /*refresh_info_frame=*/false },
        { "wall_disc", wall_disc_checkbox, &wall_disc_status_string, &wall_disc_on, false,
          { wall_thickness_entry, wall_radius_entry, wall_distance_entry },
          [this](bool on) { set_radio_group_enabled(wall_material_rbtn, 2, on ? kTRUE : kFALSE, wall_material_int); },
          /*refresh_info_frame=*/true },
        { "table", table_checkbox, &table_status_string, &table_on, false,
          { table_length_entry, table_breadth_entry, table_height_entry,
            table_pos_x_entry, table_pos_y_entry, table_pos_z_entry },
          nullptr, /*refresh_info_frame=*/true },
    };
}

OptionalComponentDef* MyMainFrame::find_optional_component(const char* key)
{
    for (OptionalComponentDef& c : optional_components)
        if (std::strcmp(c.gset_key, key) == 0) return &c;
    return nullptr;
}

// Sets status_bool (the flag every other call site should read) and
// status_string (kept only for the sim command line/filename tokens, which
// need the literal "<gset_key>_ON"/"_OFF" text), enables/disables the piece's
// entries to match, and runs its extra on_toggle logic (if any). Shared by
// the interactive checkbox click and by read_optional_component() (.gset load).
void MyMainFrame::apply_optional_component_state(OptionalComponentDef& c, bool on)
{
    *c.status_bool = on;
    *c.status_string = TString(c.gset_key) + (on ? "_ON" : "_OFF");
    for (TGNumberEntry* e : c.entries) e->SetState(on ? kTRUE : kFALSE);
    if (c.on_toggle) c.on_toggle(on);
}

// Shared body of al_cover/plastic_cover/wall_disc_checkbox_clicked().
void MyMainFrame::optional_component_checkbox_clicked(const char* key)
{
    OptionalComponentDef* c = find_optional_component(key);
    bool on = (c->checkbox->GetState() == kButtonDown);
    apply_optional_component_state(*c, on);
    if (c->refresh_info_frame) update_info_frame();
}

// Writes "<gset_key> = 0|1" - save_settings_button_clicked() helper.
void MyMainFrame::write_optional_component(std::ofstream& out, const char* key)
{
    const OptionalComponentDef* c = find_optional_component(key);
    out << c->gset_key << " = " << ((c->checkbox->GetState() == kButtonDown) ? 1 : 0) << endl;
}

// Inverse of write_optional_component(): applies the loaded on/off state to
// the checkbox, status_string and entries, and returns it so the caller can
// still read/apply any component-specific extras (e.g. wall_material) in the
// right order. getI is the key-lookup lambda load_settings_button_clicked()
// builds from the parsed .gset file.
bool MyMainFrame::read_optional_component(const char* key,
                                           const std::function<int(const char*, int)>& getI)
{
    OptionalComponentDef* c = find_optional_component(key);
    bool on = (getI(c->gset_key, c->default_on ? 1 : 0) != 0);
    c->checkbox->SetState(on ? kButtonDown : kButtonUp, kFALSE);
    apply_optional_component_state(*c, on);
    return on;
}

// Populates batch_quantities - see BatchQuantityDef in class_declarations.h.
// id order matches batch_quantity_rbtn's construction order (Particle
// energy/Source distance/Detector length/Source Y/Source Z), so
// batch_quantity_int - which is set directly from that radio group's 1-based
// id - indexes it correctly.
void MyMainFrame::init_batch_quantities()
{
    batch_quantities = {
        { 1, "energy",          "energy",           "Esweep",  "E",       particle_energy_entry, nullptr,                  "keV",   true,  false },
        // Source distance can legitimately sweep through negative values too
        // (a signed offset from a reference position, not a pure radius), so
        // it carries allow_negative like the source's own X/Y position below -
        // see update_batch_ui_state() (batch_mode_checkbox_clicked.h) for how
        // that widens Min/Max's limits. Detector length has no such use, so
        // it stays non-negative.
        { 2, "source distance", "source_distance",  "Dsweep",  "srcDis",  det_source_dis_entry,  source_unit_sel,         nullptr, false, true },
        { 3, "detector length", "detector_length",  "Lsweep",  "len",     det_length_entry,       det_radius_unit_sel,     nullptr, false, false },
        // The source's own position: legitimately negative (it is measured
        // from the origin, not from zero outward). No X: see the comment on
        // source_pos_y_entry's row in class_definitions.h.
        { 4, "source y position", "source_y", "SYsweep", "srcPosY", source_pos_y_entry, source_unit_sel, nullptr, false, true },
        { 5, "source z position", "source_z", "SZsweep", "srcPosZ", source_pos_z_entry, source_unit_sel, nullptr, false, true },
    };
}

const BatchQuantityDef* MyMainFrame::find_batch_quantity(int id) const
{
    for (const BatchQuantityDef& q : batch_quantities)
        if (q.id == id) return &q;
    return nullptr;
}

const BatchQuantityDef* MyMainFrame::find_batch_quantity(const TString& gset_id) const
{
    for (const BatchQuantityDef& q : batch_quantities)
        if (gset_id == q.gset_id) return &q;
    return nullptr;
}

TString MyMainFrame::batch_quantity_unit(const BatchQuantityDef& def) const
{
    return def.unit_sel ? unit_id_name(def.unit_sel->GetSelected()) : TString(def.fixed_unit);
}

// See run_sim_button_clicked() for the analogous computation that also
// builds the actual ticked (isotope, material) id pairs the sweep loop
// needs; this only needs the resulting count.
bool MyMainFrame::is_selection_batch() const
{
    int isotope_count = 0;
    if (radio_group_selected(rad_source_rbtn, 4) == 1)
        for (int i = 0; i < no_of_isotopes; ++i)
            if (rad_nuclei_cbtn[i]->IsOn()) ++isotope_count;
    if (isotope_count == 0) isotope_count = 1;

    int material_count = 0;
    for (int i = 0; i < no_of_materials; ++i)
        if (det_mat_cbtn[i]->IsOn()) ++material_count;
    if (material_count == 0) material_count = 1;

    return (isotope_count * material_count) > 1;
}

// Centralized validation, replacing the ad hoc inner<outer-radius check
// (previously inline in read_sim_params_from_gui()) and the batch
// min/max/step check (previously inline in run_sim_button_clicked()).
// Reads current widget state directly - not the *_double members, which
// aren't populated until read_sim_params_from_gui() runs - so it can run
// identically right after a .gset load and right before a sim launch.
bool MyMainFrame::validate_config()
{
    // The Detector column's widgets only describe the selected detector, so
    // fold them back into its record before checking any of them.
    store_active_detector();

    // No geometry check here: whether two detectors, or a detector and the
    // chamber wall, run into each other is Geant4's own question and Geant4
    // answers it - every placement in construction.cc is made with
    // pSurfChk true, so G4PVPlacement tests the volume against its siblings
    // and reports an overlap when the geometry is built.
    //
    // This used to model each detector's assembly as a bounding solid and
    // sample its surface against the others, so a bad arrangement was refused
    // before the build rather than reported at the start of the run. That is
    // a second copy of geometry the simulation already knows, and a copy that
    // was wrong: it bounded every crystal by its outer radius, so an annular
    // detector's bore counted as filled and a crystal standing in the hole -
    // which is what the hole is for - was rejected as a collision. Sooner
    // notice is not worth a second source of truth that can disagree with the
    // geometry actually built.

    for (int k = 0; k < no_of_detectors_int; ++k)
    {
        const DetectorConfig& c = det_cfg[k];

        // A tapered crystal's two entries are its front and back apothems, and
        // either may be the larger one - a taper that narrows towards the back
        // is as buildable as one that widens. All it cannot be is nothing at
        // all, which G4Polyhedra would refuse.
        if (shape_is_tapered(c.shape_int))
        {
            if (c.inner_radius <= 0.0 && c.outer_radius <= 0.0)
            {
                cout << "\033[31m" << detector_label(k)
                     << ": a tapered crystal needs a front or back radius above zero..." << "\033[0m" << endl;
                return false;
            }
        }
        // Inner radius must be less than outer radius, for every shape whose
        // entries really are an inner and an outer radius. Shape id 2 (Box)
        // uses these two fields for breadth/height, so it is exempt.
        else if (c.shape_int != 2)
        {
            const double dia_scale     = (c.shape_int == 1 && c.dia_on) ? 0.5 : 1.0;
            const double inch_per_unit = unit_id_to_inch(c.radius_unit);
            const double inner = c.inner_radius * dia_scale * inch_per_unit;
            const double outer = c.outer_radius * dia_scale * inch_per_unit;
            if (inner >= outer)
            {
                cout << "\033[31m" << detector_label(k)
                     << ": inner radius should be less than outer radius..." << "\033[0m" << endl;
                return false;
            }
        }
    }


    // A 0 (or negative) event count reaches export_spec_button_clicked()'s
    // efficiency calculations (t_no_of_events / t_emitted_frac and friends)
    // as a silent divide-by-zero, writing NaN/Inf into the exported spectrum
    // instead of failing here where the problem is obvious.
    if (no_of_events_entry->GetNumber() < 1)
    {
        cout << "\033[31m" << "ERROR: Number of events must be at least 1..." << "\033[0m" << endl;
        return false;
    }
    if (no_of_threads_entry->GetNumber() < 1)
    {
        cout << "\033[31m" << "ERROR: Number of threads must be at least 1..." << "\033[0m" << endl;
        return false;
    }

    // The isotope/material pickers each enforce "at least one ticked" at
    // click time (see rad_source_selected.h), but a hand-edited/corrupted
    // .gset file can set every box unticked directly (load_settings_button_
    // clicked.h applies the file's ticks without re-asserting that
    // invariant). Left unchecked, read_sim_params_from_gui() silently falls
    // back to isotope/material #1 with no indication that nothing was
    // actually selected.
    if (radio_group_selected(rad_source_rbtn, 4) == 1)
    {
        int isotope_count = 0;
        for (int i = 0; i < no_of_isotopes; ++i)
            if (rad_nuclei_cbtn[i]->IsOn()) ++isotope_count;
        if (isotope_count == 0)
        {
            cout << "\033[31m" << "ERROR: No isotope is ticked..." << "\033[0m" << endl;
            return false;
        }
    }
    {
        int material_count = 0;
        for (int i = 0; i < no_of_materials; ++i)
            if (det_mat_cbtn[i]->IsOn()) ++material_count;
        if (material_count == 0)
        {
            cout << "\033[31m" << "ERROR: No detector material is ticked..." << "\033[0m" << endl;
            return false;
        }
    }

    // Batch sweep range - only meaningful when a numeric sweep (not an
    // isotope/material selection batch, which ignores min/max/step) is on.
    bool batch_on = (batch_mode_checkbox->GetState() == kButtonDown);
    if (batch_on && !is_selection_batch())
    {
        double batch_min  = batch_min_entry->GetNumber();
        double batch_max  = batch_max_entry->GetNumber();
        double batch_step = batch_step_entry->GetNumber();
        if (batch_step <= 0.0 || batch_min > batch_max)
        {
            const BatchQuantityDef* q = find_batch_quantity(batch_quantity_int);
            cout << "\033[31m" << "ERROR: Invalid batch " << (q ? q->log_name : "quantity")
                 << " range/step. Min must be <= max and step must be > 0." << "\033[0m" << endl;
            return false;
        }
    }

    return true;
}
