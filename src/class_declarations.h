// Every other src/*.h now includes this file too (so each parses standalone
// for VSCode's IntelliSense, which - unlike GARUDA.cpp loaded through ROOT's
// interpreter - treats each open file as its own translation unit), so this
// needs a guard against multiple inclusion within one real compile.
#pragma once
#include <map>
#include <vector>
#include <algorithm> // find(), max() - the plot's detector selection, the export's efficiency sizing
#include <functional>
#include <fstream>
#include <iostream> // cout/endl - used throughout src/*.h
#include <string>

#include "isotope_table.h" // isotope_table, no_of_isotopes_table, find_isotope()
#include "material_table.h" // material_table, no_of_materials_table, find_material()
#include "shape_table.h" // shape_table, no_of_shapes_table, find_shape()
#include "detector_config.h" // MAX_DETECTORS, DetectorConfig, DetectorRun
#include "control_info_text.h" // INFO_* help strings for the Control Info panel

// Named constants for magic numbers repeated across src/*.h.
constexpr double CM_PER_INCH = 2.54;
constexpr double FWHM_TO_SIGMA = 2.35482; // 2*sqrt(2*ln(2))
constexpr int MAX_VIS_EVENTS = 100; // events above this force visualisation off
// Size of batch_quantity_rbtn/batch_quantities: energy, source distance,
// detector length, then the source's Y/Z position - see BatchQuantityDef.
constexpr int no_of_batch_quantities = 5;

// ROOT/CINT's interactive interpreter has an implicit "using namespace std;"
// that a real compiler (and therefore VSCode's IntelliSense) does not, so
// every unqualified cout/endl/string/ifstream/... elsewhere in src/ needs
// this to resolve outside of ROOT's interpreter.
using namespace std;

// kTRUE/kFALSE/kRed/kBlue/kOrange etc.
#include "Rtypes.h"
// kButtonDown/kButtonUp etc.
#include "GuiTypes.h"

// GUI widget types used as MyMainFrame member fields below.
#include "TGFrame.h"       // TGMainFrame, TGCompositeFrame, TGGroupFrame, TGHorizontalFrame
#include "TGButton.h"      // TGButton, TGCheckButton, TGRadioButton, TGTextButton
#include "TGLabel.h"       // TGLabel
#include "TGTab.h"         // TGTab - the Setup/Build & Run/Plot & Export pages
#include "TGNumberEntry.h" // TGNumberEntry, TGNumberFormat
#include "TGTextView.h"    // TGTextView
#include "TGWindow.h"      // TGWindow
#include "TString.h"       // TString
// The isotope picker's ^{137}Cs labels: a TLatex drawn in a one-line embedded
// canvas standing in for a TGLabel (see CreateLatexLabel).
#include "TRootEmbeddedCanvas.h" // TRootEmbeddedCanvas
#include "TLatex.h"              // TLatex
#include "TColor.h"              // TColor - GUI background colour as a ROOT colour index
#include "TGResourcePool.h"      // TGResourcePool - that background colour's pixel value

// Spectrum plotting members (h1/h1_gaus/f1/c1) and spec2gauss().
#include "TH1.h"     // TH1D
#include "TFile.h"
#include "TCanvas.h"

// ROOT globals used throughout src/*.h.
#include "TROOT.h"        // gROOT - batch flag while measuring a TLatex
#include "TQObject.h"     // gTQSender - the canvas that emitted a label click
#include "Buttons.h"      // kButton1Down - canvas event codes
#include "TSystem.h"      // gSystem
#include "TGClient.h"     // gClient
#include "TVirtualX.h"    // gVirtualX - text metrics for wrap_info_text()
#include "TApplication.h" // gApplication

// The mm/cm/in unit picker sitting next to each dimension row: three radio
// buttons, all three choices visible and one click to change, replacing the
// TGComboBox dropdown these rows used to carry (same reason the shape/material
// pickers became radio grids - see CreateRadioGroup).
//
// Stacked one per line (a single column, three rows) rather than side by side:
// the dimension rows are horizontally tight - the widest carry three number
// entries plus this picker - so the picker spends the vertical space it has
// instead of the horizontal space it does not.
//
// Deliberately not a signal-emitting widget class of its own: that would need
// a ClassDef and a dictionary, which ROOT's interpreter cannot generate for a
// macro. Exclusivity and change notification instead run through
// MyMainFrame::unit_selector_clicked(), exactly as the other radio groups do.
// GetSelected()/Select() keep the names and semantics of the TGComboBox calls
// they replace (ids 1 = mm, 2 = cm, 3 = in), so every site that only reads or
// sets a unit is unchanged.
class UnitSelector : public TGVerticalFrame
{
public:
    UnitSelector(const TGWindow* p) : TGVerticalFrame(p) {}

    TGRadioButton* btn[3] = { nullptr, nullptr, nullptr }; // mm, cm, in

    Int_t GetSelected() const
    {
        for (int i = 0; i < 3; ++i)
            if (btn[i] && btn[i]->IsOn()) return i + 1;
        return 2; // cm, matching unit_id_to_cm()'s fallback
    }

    // The Bool_t is the emit flag of TGComboBox::Select(); nothing is emitted
    // here either way, so it is accepted and ignored to keep the call sites
    // (Select(id, kFALSE)) identical.
    void Select(Int_t id, Bool_t = kTRUE)
    {
        for (int i = 0; i < 3; ++i)
            if (btn[i]) btn[i]->SetState((i + 1 == id) ? kButtonDown : kButtonUp, kFALSE);
    }
};

// One dimension entry's "same value, other unit" line - see
// MyMainFrame::unit_conversions.
struct UnitConversionDef
{
    TGNumberEntry* entry;
    UnitSelector*  sel;   // the selector giving this entry its unit
    TGLabel*       label; // the small line under the entry
};

// Single source of truth for a numeric geometry field's .gset key, widget and
// default - used by save_settings_button_clicked() and
// load_settings_button_clicked() so a field's key/default only needs editing
// in one place (MyMainFrame::init_geometry_fields(), class_definitions.h).
// Several fields (e.g. the two radii) share one unit selector and only the
// first of the pair "owns" writing/reading that selector's .gset line, so
// unit_key/unit_sel/default_unit are null on the others.
struct GeometryFieldDef
{
    const char*    key;           // .gset numeric key, e.g. "det_inner_radius"
    TGNumberEntry* entry;
    double         default_val;
    const char*    unit_key;      // .gset unit key, e.g. "det_radius_unit"; nullptr if not owned here
    UnitSelector*  unit_sel;      // nullptr iff unit_key is nullptr
    const char*    default_unit;  // "mm"/"cm"/"in" load fallback; nullptr iff unit_key is nullptr
};

// Single source of truth for an optional geometry piece (checkbox + the
// dimension entries it enables/disables + its .gset boolean) - generalizes
// the Al-cover/plastic-cover/wall-disc pattern so a new optional piece (e.g.
// a lead shield) is one struct instance instead of a checkbox handler + save
// write + load read all copied by hand. See
// MyMainFrame::init_optional_components() (unit_helpers.h).
struct OptionalComponentDef
{
    const char*    gset_key;      // .gset boolean key, e.g. "al_cover"; status_string becomes "<gset_key>_ON"/"_OFF"
    TGCheckButton* checkbox;
    TString*       status_string; // e.g. &al_cover_status_string; kept for the sim command line/filename tokens
    bool*          status_bool;   // e.g. &al_cover_on; the durable flag every other call site should read
    bool           default_on;    // load fallback; matches the constructor's initial SetState()
    std::vector<TGNumberEntry*> entries; // enabled/disabled together with the checkbox
    std::function<void(bool)> on_toggle; // extra per-instance logic (e.g. wall material radio group); may be empty
    bool           refresh_info_frame;   // call update_info_frame() after an interactive click
};

// Single source of truth for a sweepable batch quantity (particle energy /
// source distance / detector length), replacing the batch_quantity_int ==
// 1/2/3 chains that used to be duplicated in update_batch_ui_state()
// (batch_mode_checkbox_clicked.h), run_sim_button_clicked(), and the .gset
// save/load id<->string mapping. Adding a fourth sweepable quantity is one
// more entry in MyMainFrame::init_batch_quantities() (unit_helpers.h)
// instead of a new branch in each of those places.
struct BatchQuantityDef
{
    int            id;                  // matches batch_quantity_int / batch_quantity_rbtn index (1-based)
    const char*    log_name;            // lowercase, for log messages: "energy"/"source distance"/"detector length"
    const char*    gset_id;             // .gset value: "energy"/"source_distance"/"detector_length"
    const char*    short_tag;           // batch-summary filename tag, standing in for this quantity's value while it is swept: "Esweep"/"Dsweep"/"Lsweep"
    const char*    canonical_key;       // this quantity's key in canonical_param_string(): "E"/"srcDis"/"len"
    TGNumberEntry* entry;               // locked (SetState(kFALSE)) while this quantity is being swept
    UnitSelector*  unit_sel;            // nullptr -> use fixed_unit instead (energy has no unit selector)
    const char*    fixed_unit;          // "keV" for energy; nullptr when unit_sel is set
    bool           nuclei_incompatible; // true only for energy - radioactive nuclei have a fixed emission line
    // True for the source's Y/Z position, which - unlike energy/distance/
    // length - is legitimately negative (it is measured from the origin, not
    // from zero outward). update_batch_ui_state() widens Min/Max's limits to
    // match instead of the usual 0..1e5.
    bool           allow_negative;
};

// Height of a styled number entry: as tight as the 18px entry font allows
// without clipping the taller glyphs. Shared by set_style() and
// CreateEntryRow().
static const int entry_row_height = 32;

// The gap a container leaves around each frame it holds: window -> columns,
// column -> group frames, group frame -> its rows. Every container
// AddFrame() in class_definitions.h passes this rather than a hand-written
// pixel count, so the whole layout tightens or loosens from one place.
// Margins that are deliberately 0 (a group frame sitting directly under the
// one above it, say) stay 0 and are not affected.
//
// This is only the frame-to-frame spacing. The gaps *within* a row - between
// a label and its entry, or between the three captioned entry columns of a
// dimensions row - are separate, hand-tuned numbers left inline at their call
// sites, since they line the columns up with each other rather than with the
// box around them.
static const int frame_margin = 1;

// TGGroupFrame hard-codes fBorderWidth = 11, and its layout manager applies
// that inset on all four sides - so a child sits 11px in from the box whatever
// margin its AddFrame() asks for (frame_margin above is added on top of it, and
// on its own could never close the gap). Only the TOP needs the room: the
// caption is drawn across the top border line and stands about 10px tall in
// ROOT's default group-title font, which set_style() leaves alone - it restyles
// labels, entries and buttons, but not group captions. The left, right and
// bottom sides spend all 11px on a 2px border line.
//
// GroupFrame below narrows the border to group_border_width and gives the
// caption its room back explicitly, as a spacer that is always the group's
// first child. Contents then sit close to the left, right and bottom edges
// while the title stays clear of them.
static const int group_border_width   = 11; // inset a child sits at on the sides and bottom
static const int group_caption_height = 11; // top room the caption needs; TGGroupFrame's own border width, kept as the value it was calibrated to

class GroupFrame : public TGGroupFrame
{
public:
    GroupFrame(const TGWindow* p, const char* title)
        : TGGroupFrame(p, title, kVerticalFrame)
    {
        fBorderWidth = group_border_width; // protected in TGFrame; no public setter exists
        // Added in the constructor so it precedes every AddFrame() the caller
        // makes, whose frames then stack underneath it. 1px wide and drawn in
        // the group's own background colour, so it is invisible - it exists
        // only to occupy vertical space.
        //
        // A plain TGFrame, not a TGHorizontalFrame: a composite frame takes its
        // default size from its layout manager, and an empty one measures 0
        // high however it was constructed, so the spacer would occupy nothing.
        // TGFrame::GetDefaultSize() reports the size it was built with.
        // Clamped to 1: X11 rejects a zero-height window, so a
        // group_border_width raised to group_caption_height or beyond (which
        // already provides the clearance on its own) must not compute a 0 here.
        int caption_clearance = group_caption_height - group_border_width;
        if (caption_clearance < 1) caption_clearance = 1;
        AddFrame(new TGFrame(this, 1, caption_clearance),
                 new TGLayoutHints(kLHintsTop, 0, 0, 0, 0));
    }
};

// Margin left between the window and the screen edge - see the Resize() at the
// end of the MyMainFrame constructor. (The extra width that used to be asked
// for beyond the layout's default went with the columns' kLHintsExpandX: they
// are laid out at their natural widths now, so there is nothing to share out.)
static const int window_screen_margin = 60;


// Wrap width used for Control Info help text before the window has been laid
// out - i.e. for the panel's own opening text, which is built while the frame
// is still 0 wide. About 42 characters of the 18px label font, the fixed width
// this used everywhere before it started measuring the panel.
static const int info_wrap_fallback_px = 330;

// Top/bottom margin applied to every TGTextButton in set_style(), via
// SetMargins() - see the comment there for why this, and not a plain
// Resize(), is what actually makes the buttons render taller.
static const int button_row_v_margin = 3;

// The isotope and material pickers draw their labels as TLatex in a small
// embedded canvas rather than as TGLabel text, so a nuclide reads as ^{137}Cs
// instead of Cs137 and a formula as LaBr_{3}:Ce instead of LaBr3:Ce (see
// CreateLatexLabel, isotope_to_latex and material_to_latex). Numbers used by
// that helper:
//
// TLatex font 43 is precision 3, which means SetTextSize() is in PIXELS
// rather than in pad fractions - so latex_label_text_size is the same 18px
// the labels' helvetica font is (see label_font()), and a cell keeps its
// text size whatever the window is resized to.
static const int    latex_label_font       = 43;
static const float  latex_label_text_size  = 18;
// Cell height. The 18px text needs less, but a mass number sits above it and
// a formula's subscript below it, and the cell has to line up with the
// checkbox beside it.
static const int    latex_label_height     = 26;
// Slack added to the measured text width, so the glyphs do not touch the
// cell edge (the canvas clips at its border - there is no overflow).
static const int    latex_label_pad_width  = 4;
// Where the baseline sits inside the cell, in NDC. Chosen so the symbol lines
// up with the text of the plain TGLabels in the pickers above and below it.
static const double latex_label_x          = 0.02;
static const double latex_label_y          = 0.28;
//
// There is deliberately no alpha/opacity knob here: ROOT honours an alpha
// channel only on the OpenGL canvas and in vector/image output, and these
// cells are drawn by the plain X11 canvas, which ignores it - a
// SetTextColorAlpha() on them changes not one pixel on screen.

class MyMainFrame : public TGMainFrame
{

 private:

    TGGroupFrame  *vis_mode_frame;
    TGCheckButton *vis_mode_checkbox; // Ticked = run the Geant4 visualisation

    TGCheckButton *show_axes_checkbox; // Show scaled axes + scale bar in the Geant4 visualisation
    TString        show_axes_status_string;

    // Per-volume visualisation style. Ticked = wireframe, unticked = solid.
    // The world volume is always wireframe and has no selector.
    TGCheckButton *det_wireframe_checkbox;
    TGCheckButton *al_wireframe_checkbox;
    TGCheckButton *plastic_wireframe_checkbox;

    TGCheckButton *al_cover_checkbox; // Ticked = aluminium casing around the detector
    // Durable on/off flag every non-serialization call site should read
    // instead of comparing al_cover_status_string; kept in sync with it by
    // apply_optional_component_state() (unit_helpers.h). Default matches the
    // checkbox's initial SetState() in the constructor.
    bool           al_cover_on = true;

    // The casing's two pieces each pick their own material (aluminium or
    // lead): the curved cover around the crystal's sides, and the front disc
    // facing the source. Per detector, like everything else in the Detector
    // column - these ints are the selection the widgets currently show, kept
    // durable through a disabled group the same way wall_material_int is, and
    // stored into/loaded from DetectorConfig on a detector switch.
    TGRadioButton *al_curved_material_rbtn[no_of_cover_materials];
    TGRadioButton *al_front_material_rbtn[no_of_cover_materials];
    TGLabel       *al_curved_material_label;
    TGLabel       *al_front_material_label;
    int            al_curved_material_int = 1; // 1 = aluminium, 2 = lead
    int            al_front_material_int  = 1;

    TGCheckButton *plastic_cover_checkbox; // Ticked = plastic disc over the source

    TString       plastic_cover_status_string;
    bool           plastic_cover_on = true; // see al_cover_on

    TGCheckButton *target_ladder_checkbox; // Ticked = target ladder at the source position
    TString       target_ladder_status_string;
    bool           target_ladder_on = false; // see al_cover_on

    // Ladder material: square plate with a central hole (where the target
    // sits), hole axis perpendicular to the detector axis. Copper/Aluminium/
    // Tantalum.
    TGGroupFrame  *target_ladder_material_bgroup;
    TGRadioButton *target_ladder_material_rbtn[3];
    TString        target_ladder_material_string;
    int           target_ladder_material_int = 3; // 1 = copper, 2 = aluminium, 3 = tantalum

    // Ladder dimensions (only used when the ladder is ON). Defaults are
    // 25 mm square side, 20 mm hole diameter, 2 mm thickness. All three
    // share a single unit selector, same as the Al/plastic/wall dimension rows.
    TGLabel       *target_ladder_side_label;
    TGNumberEntry *target_ladder_side_entry;
    TGLabel       *target_ladder_hole_dia_label;
    TGNumberEntry *target_ladder_hole_dia_entry;
    TGLabel       *target_ladder_thickness_label;
    TGNumberEntry *target_ladder_thickness_entry;
    UnitSelector    *target_ladder_unit_sel;
    double         target_ladder_side_double;
    TString        target_ladder_side_string;
    double         target_ladder_hole_dia_double;
    TString        target_ladder_hole_dia_string;
    double         target_ladder_thickness_double;
    TString        target_ladder_thickness_string;

    // Ticked = the reaction-chamber wall: a pair of discs on the x axis, one
    // either side of the source, that the gammas pass through on their way out.
    // Part of the CHAMBER, so they are fixed in the lab frame and take no
    // notice of where the detectors are - see the wall block in
    // sim/construction.cc.
    TGCheckButton *wall_disc_checkbox;

    TGLabel       *wall_material_label;  // "Material" caption on the row holding the two buttons
    TGRadioButton *wall_material_rbtn[2]; // Steel / Aluminium

    TString       wall_disc_status_string;
    bool           wall_disc_on = false; // see al_cover_on
    TString        wall_material_string;
    int           wall_material_int = 1; // 1 = steel, 2 = aluminium

    // Wall disc dimensions (only used when the wall is ON). Defaults are
    // 5 mm thickness / 5 cm (50 mm) radius. Thickness and radius share a
    // single unit selector, same as the Al and plastic dimension rows.
    TGLabel       *wall_thickness_label;
    TGNumberEntry *wall_thickness_entry;
    TGLabel       *wall_radius_label;
    TGNumberEntry *wall_radius_entry;
    UnitSelector    *wall_unit_sel;
    double         wall_thickness_double;
    TString        wall_thickness_string;
    double         wall_radius_double;
    TString        wall_radius_string;

    // Distance of the wall disc from the source (shares wall_unit_sel with
    // the thickness/radius entries above). The wall face is always parallel
    // to the detector face, so it has no angle of its own.
    TGLabel       *wall_distance_label;
    TGNumberEntry *wall_distance_entry;
    double         wall_distance_double;
    TString        wall_distance_string;

    // Ticked = a wooden support table: one solid slab underneath the whole
    // setup, the bench the detectors and the chamber stand on. Like the
    // chamber wall it belongs to the LAB, not to any detector - it does not
    // follow a detector to another angle - so gammas that miss the crystals
    // can scatter off it and back into them, which is the whole reason for
    // having it. See the table block in sim/construction.cc.
    TGCheckButton *table_checkbox;

    TString       table_status_string;
    bool           table_on = false; // see al_cover_on

    // Slab dimensions (only used when the table is ON), one per lab axis:
    // length along the beam (z), breadth across it (x) and height the slab's
    // own vertical thickness (y). All three share a single unit selector,
    // same as the Al/plastic/wall dimension rows. Defaults are a 100 x 60 cm
    // bench top 5 cm thick.
    TGLabel       *table_length_label;
    TGNumberEntry *table_length_entry;
    TGLabel       *table_breadth_label;
    TGNumberEntry *table_breadth_entry;
    TGLabel       *table_height_label;
    TGNumberEntry *table_height_entry;
    UnitSelector    *table_unit_sel;
    double         table_length_double;
    TString        table_length_string;
    double         table_breadth_double;
    TString        table_breadth_string;
    double         table_height_double;
    TString        table_height_string;

    // Centre of the slab in the lab frame, measured from the source at the
    // origin. Its own unit selector rather than the dimensions' one: a table
    // is naturally quoted as (say) a 5 cm top 30 cm below the source, so the
    // two rows want different units more often than not. The default
    // (0, -30, 0) cm hangs the top 30 cm under the source, i.e. below every
    // detector at or near 90 deg.
    TGLabel       *table_pos_x_label;
    TGNumberEntry *table_pos_x_entry;
    TGLabel       *table_pos_y_label;
    TGNumberEntry *table_pos_y_entry;
    TGLabel       *table_pos_z_label;
    TGNumberEntry *table_pos_z_entry;
    UnitSelector    *table_pos_unit_sel;
    double         table_pos_x_double;
    TString        table_pos_x_string;
    double         table_pos_y_double;
    TString        table_pos_y_string;
    double         table_pos_z_double;
    TString        table_pos_z_string;

    // Plastic disc around the source (only used when the plastic cover is ON).
    // Diameter and thickness share a single unit selector.
    TGLabel       *plastic_dia_label;
    TGNumberEntry *plastic_dia_entry;
    TGLabel       *plastic_thickness_label;
    TGNumberEntry *plastic_thickness_entry;
    UnitSelector    *plastic_unit_sel;
    double         plastic_dia_double;
    TString        plastic_dia_string;
    double         plastic_thickness_double;
    TString        plastic_thickness_string;

    TString       spec_file_name_string;
    // param_hash_tag() for the current run, computed in build_spec_filename()
    // (before the sim) and reused by the export, so the tag written inside the
    // .ascii is the one its filename carries.
    TString       spec_hash_string;

    // Radio-button selectors (see CreateRadioGroup). Button ids follow the
    // array order + 1, matching the old combo-box entry ids.
    static const int no_of_isotopes = no_of_isotopes_table; // size of rad_nuclei_cbtn / isotope-batch run count; see isotope_table.h
    // Multi-select isotope picker: one ticked box = single run, two or more =
    // one run per ticked isotope (an isotope batch). At least one box is
    // always ticked (rad_nuclei_checkbox_clicked re-ticks the last one).
    TGGroupFrame  *rad_nuclei_bgroup;      // isotope grid, 5 per row, Cs137..Hf181
    TGCheckButton *rad_nuclei_cbtn[no_of_isotopes];
    // No half-life/emission-line summary label in this frame: clicking any
    // isotope box (or its label) already puts exactly that text - built from
    // the same isotope_table.h entry by isotope_info_text() - in the Control
    // Info panel, and it only had room here for the one ticked isotope.
    // Durable record of the ticked isotopes: disabling a TGButton wipes its
    // checked flag, so the ticks are restored from here on re-enable.
    bool           rad_nuclei_on[no_of_isotopes] = {true, false, false, false, false, false, false, false, false, false, false, false, false, false};
    TGGroupFrame  *rad_source_bgroup;      // Radioactive nuclei/Gamma/Proton/Neutron
    TGRadioButton *rad_source_rbtn[4];

    TGNumberEntry *particle_energy_entry;
    TGLabel       *particle_energy_label;

    // Ticked = throw every primary into a 2pi half-space instead of over
    // the full 4pi, which is what the sim has always done. The half-space is
    // aimed at the detectors - sim.cc picks the axis that covers all of them,
    // and refuses 2pi when no hemisphere does.
    // The detector only covers a small solid angle on one
    // side of the source, so half of every 4pi run is spent tracking particles
    // that leave in the opposite direction; restricting the isotropic
    // distribution to that hemisphere gives the same spectrum shape for half
    // the events (see the GPS block in sim/sim.cc). The exported efficiencies
    // are divided by emitted_solid_angle_fraction() so they stay per-decay
    // numbers comparable with a 4pi run.
    // Meaningless for a radioactive-nuclei source (GPS can only aim the ion,
    // not the gammas its decay emits), so rad_source_selected() greys the box
    // out and forces it off for that source - hence emit_2pi_on as the durable
    // record, same as det_dia_on/rad_nuclei_on.
    TGCheckButton *emit_2pi_checkbox;
    bool           emit_2pi_on = false;
    TString        emit_2pi_status_string;

    // Where the source itself sits in the lab frame - the point GPS actually
    // emits primaries from (see the GPS block in sim/sim.cc). Defaults to the
    // origin (0,0,0), which is what every run before this existed used and
    // what stays true of everything else in the GUI: a detector's own
    // "source distance" is still measured from the origin, not from here, so
    // moving the source does not move the detectors, the chamber wall, the
    // target ladder or the wooden table - exactly like the table's own
    // position is independent of them. One unit selector, shared with the
    // Detector column's own Source distance entry as well as both coordinates
    // here - see source_unit_sel below.
    //
    // X has deliberately no control of its own: with the default single
    // on-axis detector (angle 90, azimuth 0, i.e. on +x) an X offset of the
    // source is equivalent to changing that detector's own "source distance",
    // which already exists - so the two entries here are the ones that
    // actually let you see a detector's response to the source moving
    // TRANSVERSE to the line it sits on. source_pos_x_double/string stay as
    // members (build_sim_exe_command() still passes three numbers to the
    // sim) but are always 0 - there is no widget or sweep for them.
    TGLabel       *source_pos_y_label;
    TGNumberEntry *source_pos_y_entry;
    TGLabel       *source_pos_z_label;
    TGNumberEntry *source_pos_z_entry;
    double         source_pos_x_double; // always 0 - see the comment above
    TString        source_pos_x_string;
    double         source_pos_y_double;
    TString        source_pos_y_string;
    double         source_pos_z_double;
    TString        source_pos_z_string;

    TGCheckButton *batch_mode_checkbox; // Enables batch mode (sweep one quantity)
    // Isotope (and material) batches are driven by the picker checkboxes, so
    // the sweep only offers the numeric quantities.
    TGGroupFrame  *batch_quantity_bgroup; // Selects which quantity is swept: energy, source distance, detector length, or the source's Y/Z position
    TGRadioButton *batch_quantity_rbtn[no_of_batch_quantities];

    // Shared min/max/step entries reused for whichever quantity is being
    // swept (their labels name the unit, rewritten when the
    // batch_quantity_bgroup selection changes) - avoids three near-identical
    // sets of entry fields cluttering the UI. All three sit on one row, under
    // a labels row of their own.
    TGNumberEntry *batch_min_entry;
    TGLabel       *batch_min_label;
    TGNumberEntry *batch_max_entry;
    TGLabel       *batch_max_label;
    TGNumberEntry *batch_step_entry;
    TGLabel       *batch_step_label;
    int            batch_quantity_int = 1; // 1 = energy sweep, 2 = source distance sweep, 3 = detector length sweep, 4/5 = source Y/Z position sweep

    // Multi-select material picker, same rules as the isotope one: one ticked
    // box = single run, two or more = one run per ticked material, at least
    // one box always ticked. Combined with a multi-isotope selection the runs
    // cover every isotope x material combination.
    static const int no_of_materials = no_of_materials_table; // size of det_mat_cbtn / material-batch run count; see material_table.h
    TGGroupFrame  *det_mat_bgroup;         // NaI:Tl..LaCl3:Ce, 3 per row (was 2)
    TGCheckButton *det_mat_cbtn[no_of_materials];
    // No density/light-yield/resolution summary label in this frame, for the
    // same reason as the isotope picker above: clicking a material box already
    // shows that text - built from the same material_table.h entry by
    // material_info_text() - in the Control Info panel.

    static const int no_of_shapes = no_of_shapes_table; // size of det_shape_rbtn; see shape_table.h
    TGGroupFrame  *det_shape_bgroup;       // Cylinder/Box/Sphere/prisms/tapers - see shape_table.h
    TGRadioButton *det_shape_rbtn[no_of_shapes];

    // ---- Several detectors, one set of widgets ----------------------------
    // How many detectors the setup has, and which one the widgets in this
    // column are currently editing. Everything below (shape, material,
    // dimensions, source distance, angle, Al casing) belongs to the SELECTED
    // detector; the others' settings sit in det_cfg until they are selected
    // again. See DetectorConfig (detector_config.h) and
    // store_active_detector()/load_active_detector().
    //
    // det_cfg is the durable record even for the selected detector between
    // edits, so read it only after store_active_detector() has run - which
    // read_sim_params_from_gui() and the .gset save both do first.
    TGNumberEntry *no_of_det_entry;
    TGLabel       *no_of_det_label;
    TGGroupFrame  *det_select_bgroup;      // "Editing detector": Det 1..Det MAX_DETECTORS
    TGRadioButton *det_select_rbtn[MAX_DETECTORS];
    int            no_of_detectors_int = 1;
    int            active_det_int      = 1; // 1-based
    DetectorConfig det_cfg[MAX_DETECTORS];
    // This run's detectors, resolved into the sim's fixed units - filled by
    // read_sim_params_from_gui(), read by build_sim_exe_command() (which
    // writes them to the detector table), the spectrum naming/hashing, and the
    // per-detector plots and exports.
    std::vector<DetectorRun> det_runs;

    // Per-dimension unit selectors (entry ids: 1 = mm, 2 = cm, 3 = inch),
    // each shown next to its number entry.
    UnitSelector    *det_radius_unit_sel; // shared by detector length, inner radius and outer radius
    UnitSelector    *al_unit_sel; // shared by both cover thicknesses and the crystal gap
     
    TGNumberEntry *no_of_events_entry;
    TGLabel       *no_of_events_label;

    TGNumberEntry *no_of_threads_entry;
    TGLabel       *no_of_threads_label;

    // Random seed for the simulation (Run setup frame). 0 in the entry means
    // "a fresh seed every run"; any positive value is passed through as is, so
    // a run can be repeated exactly. last_seed_label shows the seed the most
    // recent run actually used, and reuse_seed_button copies it into the entry.
    TGNumberEntry *seed_entry;
    TGLabel       *seed_label;
    TGLabel       *last_seed_label;
    TGTextButton  *reuse_seed_button;
    
    TGNumberEntry *det_inner_radius_entry;
    TGLabel       *det_inner_radius_label;

    TGNumberEntry *det_outer_radius_entry;
    TGLabel       *det_outer_radius_label;

    // Ticked = the inner/outer radius entries (cylinder only) hold diameters
    // instead; each value is halved before use. Disabled and reset for the
    // other shapes, so det_dia_on is the durable record (disabling a
    // TGButton wipes its checked flag, same as rad_nuclei_on/wall_material_int).
    TGCheckButton *det_dia_checkbox;
    bool           det_dia_on = false;

    TGNumberEntry *det_length_entry;
    TGLabel       *det_length_label;
    
    // One thickness per casing piece: the curved cover around the crystal's
    // sides and the front disc facing the source. Both in the unit al_unit_sel
    // names, which the crystal gap shares.
    TGNumberEntry *al_curved_thickness_entry;
    TGLabel       *al_curved_thickness_label;

    TGNumberEntry *al_front_thickness_entry;
    TGLabel       *al_front_thickness_label;

    TGNumberEntry *al_gap_entry;
    TGLabel       *al_gap_label;

    TGNumberEntry *det_source_dis_entry;
    TGLabel       *det_source_dis_label;
    // Shared by the source distance above and by both source position
    // coordinates (source_pos_y_entry/source_pos_z_entry) - one set of
    // mm/cm/in radio buttons for all three, rather than a separate one for
    // distance and another for position.
    UnitSelector  *source_unit_sel;

    // Detector angle from the beam (+z) axis, in degrees, measured in the zx
    // plane: 90 (the default) puts the detector on +x, square-on to the chamber
    // wall; 0 would put it downstream along the beam itself, 135 at a backward
    // angle. Only the detector moves with it - the source, plastic cover,
    // target ladder and chamber wall are all fixed in the lab frame.
    TGLabel       *wireframe_heading_label; // "Draw as wireframe instead of solid:" above the three wireframe boxes
    TGLabel       *det_angle_label;
    TGNumberEntry *det_angle_entry;
    double         det_angle_double;
    TString        det_angle_string;

    // Azimuth about the beam axis, in degrees, sharing the angle's row,
    // measured from +x towards +y. 0 is
    // the zx plane on the +x side - where every detector sat before this
    // existed - 180 the opposite side of the source, 90 straight out of that
    // plane. Together with the angle above it places a detector anywhere on
    // the sphere around the source.
    TGLabel       *det_azimuth_label;
    TGNumberEntry *det_azimuth_entry;
    double         det_azimuth_double;
    TString        det_azimuth_string;

    // Roll about the detector's OWN axis, in degrees, sharing the same row.
    // The two angles above say where the detector is; this says which way up it
    // is there. Nothing changes for a cylinder or a sphere; for a box or a
    // polygonal crystal it turns the flats, which is what lets an array of
    // tapered polygons close into a shell.
    TGLabel       *det_roll_label;
    TGNumberEntry *det_roll_entry;
    double         det_roll_double;
    TString        det_roll_string;

    TGTextButton  *import_energy_dis_file_button; // Button for picking an energy-distribution file
    TGTextButton  *parameters_help_button; // Button opening the parameters help panel
    
    TGTextButton  *clear_build_button; // Button for emptying src/build
    TGTextButton  *build_button; // Button for cmake followed by make
    // Doubles as the batch-sweep stop button while a sweep is running: see
    // update_run_sim_button_mode().
    // Null until it is built, which is after the constructor's first
    // rad_source_selected(1)/update_batch_ui_state() pass - and that pass now
    // relabels it, so update_run_sim_button_mode() checks for null.
    TGTextButton  *run_sim_button = nullptr; // Button for running simulation
    bool           batch_running = false;
    bool           batch_stop_requested = false;

    // True for the whole lifetime of a single ./sim invocation (standalone
    // run or one step of a batch); lets run_sim_button double as a Stop
    // button that kills the running process instead of waiting for it to
    // finish on its own. See run_single_sim() (run_sim_button_clicked.h) and
    // launch_and_wait_for_sim() (launch_and_wait_for_sim.h).
    bool           sim_running = false;
    bool           sim_stop_requested = false;
    // PID of the setsid'd launcher shell (see launch_and_wait_for_sim()) -
    // also its process group id, so is_sim_process_running()/stop_running_sim()
    // can target this run's process tree directly instead of matching "sim"
    // by name.
    int            sim_pid = 0;

    TGTextButton  *plot_spec_button; // Button for running simulation

    // Which detectors "Plot spectrum" draws. One entry per curve the plot can
    // hold: a detector number (1..MAX_DETECTORS) picks that detector, 0 leaves
    // the slot unused. All of them left at 0 means "every detector in the
    // file", which is what the plot did before this row existed.
    //
    // Six slots, on one row: the plot draws at most six detectors at a time.
    // That is the number the plot can actually say something with - the curve
    // colours cycle through six (detector_curve_colors in
    // plot_spec_button_clicked.h), and every named detector costs two curves
    // and a legend line, so a seventh would repeat a colour and start hiding
    // the curves under it. There used to be a slot per detector the setup can
    // hold (32, eight to a row, four rows deep) and the excess boxes are gone
    // with the limit.
    //
    // Any six of any array, in any order: the cap is on how many are drawn
    // together, not on which. Comparing detector 7 against detector 30 is the
    // same one-row selection as plotting the first two.
    //
    // The sum block below keeps all 32 slots - see SUM_DET_SLOTS.
    static const int PLOT_DET_COLS  = 6;  // boxes per row
    static const int PLOT_DET_SLOTS = 6;  // rows = SLOTS/COLS
    TGNumberEntry *plot_det_entry[PLOT_DET_SLOTS];

    // Draw the resolution-broadened curves only, leaving the raw ones out of
    // the plot. Every curve on the canvas is then what a real detector of that
    // material would have recorded, which is what a plot meant to be compared
    // with a measurement should show - the raw curve beside it is a Geant4
    // deposit spectrum with no counterpart on a real spectrum, and with several
    // detectors it doubles the number of curves for nothing.
    //
    // The raw histograms are still BUILT: they are what the broadening reads
    // and what Export writes (the exported .ascii is the raw spectrum either
    // way), so this is a question about the canvas alone. Unlike the sum-only
    // tick, which decides whether curves exist at all.
    TGCheckButton *broadened_only_checkbox;

    // Draw the spectrum on a LINEAR y axis instead of the logarithmic one it
    // has always used. Log is the default and stays it: a gamma spectrum
    // covers orders of magnitude between its photopeak and its continuum, and
    // on a linear axis everything below the peak is flat against the axis.
    // Linear is what you want when the peak itself is the subject - a fitted
    // peak and its baseline are straight lines and Gaussian curves on a linear
    // axis and misleading shapes on a log one, where a straight baseline
    // renders as a sag.
    TGCheckButton *linear_scale_checkbox;

    // Add-back: draw one more spectrum, of the energy the selected detectors
    // deposited TOGETHER in each event, on top of their individual ones.
    //
    // A photon that Compton scatters out of one crystal and is absorbed in its
    // neighbour puts a count in each detector's continuum and none in either
    // photopeak, though the full energy was collected by the pair. Summing the
    // deposits of one event recovers it, which is what a segmented detector or
    // a close-packed array is built to do - so the sum spectrum has a
    // photopeak the singles spectra are missing counts from.
    //
    // Summed per EVENT, and only over at least two detectors: the sum of one
    // detector is that detector.
    TGCheckButton *sum_dets_checkbox;

    // WHICH detectors the sum runs over. One TICK per detector, captioned with
    // that detector's number: sum_det_cbtn[k] down means detector k+1 is in
    // the sum. None of them down means EVERY detector in the file - the
    // whole-array add-back, which is what the Sum tick does on its own.
    //
    // The sum is its own selection and never follows the plot boxes. It used
    // to fall back to the plotted detectors when nothing was named here, which
    // tied it to a selection made for a different reason - and now that the
    // plot draws at most six, that fallback would have quietly capped a
    // 32-detector array's add-back at six terms.
    //
    // Ticks rather than the typed detector numbers this used to be. The sum is
    // a SET of detectors - unordered, and each either in or out - which is
    // exactly what a row of ticks says and what a row of number entries could
    // only approximate: typing a number twice, or typing one no detector
    // exists for, were both states that had to be detected and reported at
    // plot time, and neither can be expressed here. Picking the four leaves of
    // a clover is now four clicks rather than four typed digits, and which
    // detectors are in the sum can be read off the panel at a glance instead
    // of by reading 32 boxes for non-zero values.
    //
    // A tick per detector the setup can hold, unlike the six plot slots above:
    // the six is a limit on how many CURVES can be told apart on one canvas,
    // and the sum is one curve however many detectors go into it. Summing a
    // 16-crystal array is an ordinary thing to ask for and costs the plot
    // nothing.
    //
    // Separate from the plot boxes because the two questions are separate: a
    // clover's four leaves are summed to one spectrum whether or not each leaf
    // is drawn beside it, and one array's sum is often wanted next to another
    // detector's singles spectrum for comparison. A detector ticked here need
    // not be plotted at all - the sum reads its column from the ntuple, not
    // its curve.
    static const int SUM_DET_COLS  = 8;              // ticks per row
    static const int SUM_DET_SLOTS = MAX_DETECTORS;  // rows = SLOTS/COLS
    TGCheckButton *sum_det_cbtn[SUM_DET_SLOTS];

    // There is no "sum all in the file" tick beside the Sum one. There was,
    // back when leaving the boxes below empty meant "the detectors being
    // plotted" and saying "the whole array" needed a control of its own. Empty
    // now means every detector in the file, so that tick said exactly what its
    // own absence says - and two controls with one meaning are worse than one.

    // Draw the summed spectrum and nothing else. The detectors' own curves are
    // then not built at all, rather than built and hidden - so the export
    // writes the one spectrum too, which is the point: the array's add-back
    // spectrum is a measurement in its own right, and a file of it beside
    // thirty-two singles files it was not asked for is not what anyone means by
    // "the array's spectrum".
    //
    // The plot boxes cannot say this: 0 there means every detector, and there
    // is no way to spell "none of them" in a row whose empty state is "all".
    TGCheckButton *sum_only_checkbox;

    // The detectors the last plot actually summed, zero-based, recorded for the
    // export: it names them in the file and its filename and adds up their
    // geometry, and it cannot recover them from h1 any more now that the summed
    // set and the plotted set need not be the same. Empty = the last plot drew
    // no sum.
    std::vector<int> last_sum_dets;

    // Coincidence gate for the plot: the detector that must ALSO have fired
    // for an event to be counted, 1-based, and the deposit in it (keV) above
    // which it counts as having fired. 0 in the first entry means no gate, and
    // the plot is the singles spectrum this column has always drawn.
    //
    // No coincidence WINDOW is involved and none is offered. The Scoring
    // ntuple writes one row per event with one energy column per detector (see
    // sim/run.cc), and a Geant4 event is one primary and everything it went on
    // to produce - so two detectors firing "in the same event" already means
    // they were hit by the same photon, and the event itself is the window.
    // A real setup's resolving time exists to separate that case from two
    // unrelated decays landing close together in time, which cannot happen
    // here: independent decays are separate events. Time of flight between the
    // detectors is sub-nanosecond at any bench distance and is far below the
    // scintillator timing that would set a real window anyway.
    // The energy the gate accepts is a WINDOW, not just a threshold: the low
    // entry is the discriminator level below which the partner is taken not to
    // have fired, and the high entry closes the window from above so the gate
    // can be set on a peak (say 511 +- 30 keV) instead of on "anything above
    // this". A high limit of 0 means no upper edge, which is the plain
    // threshold this row offered before and stays the default.
    TGNumberEntry *coinc_det_entry;
    TGNumberEntry *coinc_thresh_entry;
    TGNumberEntry *coinc_thresh_hi_entry;

    // The gate the last plot actually applied, recorded so the export can name
    // it in the file and in the filename - a coincidence spectrum and a
    // singles spectrum of the same run are different measurements and must not
    // be confusable once they are two .ascii files in a directory. 0 = the
    // last plot was ungated.
    int    last_coinc_det_int       = 0; // 1-based, as typed
    double last_coinc_thresh_mev    = 0.0;
    double last_coinc_thresh_hi_mev = 0.0; // 0 = no upper edge

    // Peak fit: an energy window on the plotted spectrum and what to fit in it
    // - one Gaussian or two, over a linear or quadratic baseline. Read at plot
    // time like everything else in this column, and the fit is drawn on the
    // spectrum with its numbers put in the Information panel.
    //
    // Fitted on the resolution-BROADENED curve, not the raw one: the raw
    // spectrum's photopeak is a full-energy line one bin wide (Geant4 deposits
    // the whole energy or it does not), so a Gaussian through it measures the
    // binning and nothing else. The broadened curve is the one with a width to
    // measure, which is the whole point of quoting a FWHM and a resolution.
    //
    // The window is typed in MeV, which is what the spectrum's x axis is - so
    // a range is read straight off the plot and the fitted centroid can be
    // checked against it by eye, with no factor of a thousand anywhere between
    // the entry, the curve and the result. The coincidence gate above it is in
    // MeV for the same reason.
    TGCheckButton *fit_peak_checkbox;
    TGNumberEntry *fit_min_entry;
    TGNumberEntry *fit_max_entry;
    TGCheckButton *fit_two_peaks_checkbox;    // two Gaussians sharing one baseline
    TGCheckButton *fit_quad_baseline_checkbox; // pol2 under the peaks instead of pol1

    // Export's Geometric fraction (Omega/4pi) column: ticked, force the
    // analytic on-axis solid-disc formula (detector_geom_frac() in export_
    // spec_button_clicked.h); unticked (default), use the run's own simulated
    // photon hits on the crystal when the output.root has them, falling back
    // to the same analytic formula only if it does not (last_hit_data_valid).
    // A plot/export-time read of already-simulated data, like broadened_only_
    // checkbox above - it changes nothing about the simulation itself, so it
    // is read straight off the checkbox where it is used rather than saved to
    // a .gset or folded into the run hash.
    TGCheckButton *geom_frac_analytic_checkbox;

    // One fitted peak, as the Information panel and the terminal report it.
    // The fit is per spectrum and can hold two peaks, so results carry the
    // detector they came from (SUM_SPECTRUM_INDEX for the summed curve, like
    // h1_det_index) and are kept in the order the peaks sit in energy.
    struct PeakFitResult
    {
        int    det_index;      // as h1_det_index: 0-based detector, or SUM_SPECTRUM_INDEX
        double centroid_mev;      // in the spectrum's own axis unit, as typed
        double centroid_err_mev;
        double fwhm_mev;
        double fwhm_err_mev;
        double resolution_pct; // FWHM/centroid, in per cent
        double counts;         // area of this Gaussian alone - baseline excluded
        double counts_err;
        double chi2_per_ndf;   // of the whole fit this peak came from
    };
    // What the last plot's fits found, empty when the tick was off or every
    // fit failed. Shown by update_info_frame(), which picks out the selected
    // detector's - the terminal gets all of them.
    std::vector<PeakFitResult> last_peak_fits;
    // The window ("0.6-0.7 MeV") and the model ("2 peaks, quadratic baseline")
    // the results above came from, so the panel says what was fitted and not
    // just what came out. Two strings rather than one sentence because the
    // panel puts them on two rows - see update_info_frame(), which keeps this
    // block narrow enough not to set the width of the column it sits in.
    // Empty when there is nothing to show.
    TString last_peak_fit_range_desc;
    TString last_peak_fit_model_desc;

    // Fits the window on one spectrum and appends what it found to
    // last_peak_fits; returns false if the window is unusable or the fit did
    // not converge (both said out loud in the terminal). Defined in
    // fit_peak_in_spectrum.h.
    bool fit_peak_in_spectrum(TH1D* hist, int det_index,
                              double min_mev, double max_mev,
                              bool two_peaks, bool quad_baseline);

    TGTextButton  *export_spec_button; // Button for running simulation
    
    TGTextButton  *exit_button;  // Button for exiting the application
   
    TGTextButton  *save_settings_button;  // Button for saving all GUI parameters to a .gset file
    TGTextButton  *load_settings_button;  // Button for loading a .gset file back into the GUI

    // The window's three pages - Setup / Build & Run / Plot & Export - shown
    // one at a time instead of as four ever-widening columns side by side.
    // See MyMainFrame::MyMainFrame() for what goes on each page.
    TGTab *fTab;

    TGGroupFrame  *det_frame;

    TGGroupFrame  *grid_frame_2; //grid 2
    TGGroupFrame  *grid_frame_3; //grid 3 
    TGGroupFrame  *grid_frame_4; //grid 3

    // Info panel under the Simulation Parameters column: the separations
    // between the source and everything around it (crystal centre and face, Al
    // cover face, wall), each in inch and cm. Dimensions themselves are not
    // repeated here - every dimension entry carries its own converted value
    // underneath it, see unit_conversions. Blank while a batch is running or
    // pending (multiple isotopes/materials ticked), since no single selection
    // describes those runs.
    TGGroupFrame  *info_frame = nullptr;
    TGLabel       *info_label = nullptr;

    // Separate panel showing on-demand help text for whichever control was
    // last clicked (see control_info_targets/control_info_label_clicked),
    // independent of info_frame's always-on distances summary. Help texts
    // differ a lot in length, and the panel resizes to whichever is showing -
    // so it has the Analysis column to itself, the Information panel sitting
    // in the empty space under the Primary functions column (see
    // functions_col in the constructor) to make room for the longest ones.
    TGGroupFrame  *control_info_frame = nullptr;
    TGLabel       *control_info_label = nullptr;

    // Width the help text is wrapped to, in pixels. Measured off the laid-out
    // control_info_frame once, at the end of the constructor, and then left
    // alone: the wrapped label is itself one of the things the column's width
    // is derived from, so re-measuring on every click would let a wide line
    // widen the panel, which would widen the wrap, and so on. 0 until then -
    // wrap_info_text() falls back to info_wrap_fallback_px.
    Int_t          info_wrap_px = 0;

    TString        vis_mode_string;
    
    TString        det_mat_string;
    TString        det_shape_string;
    TString        det_inner_radius_string;
    TString        det_outer_radius_string;
    
    TString        al_cover_status_string;
    // Detector 1's casing, in mm, for the sim command line and the spectrum
    // filename; every detector's own values live in det_runs.
    TString        al_curved_thickness_string;
    double         al_curved_thickness_double;
    TString        al_front_thickness_string;
    double         al_front_thickness_double;
    TString        al_curved_material_string; // "Al" | "Pb"
    TString        al_front_material_string;
    TString        al_gap_string;
    double         al_gap_double;
    
    TString        det_length_string;
    TString        det_source_dis_string;
   
    TString        rad_source_string;
    TString        rad_source_data_string;
    TString        rad_nuclei_string;
    TString        energy_dis_file_path;
    double         rad_particle_energy_double;
    // Also the durable record of each radio group's selection (see the
    // *_radio_clicked slots); initialized to each group's default button.
    int            rad_source_int = 1;
    int            det_mat_int    = 1;
    int            det_shape_int  = 1;
    // Shared "Working..."/"ERROR!"/blank status indicator for both the build
    // (build_button_clicked.h) and simulation-run (launch_and_wait_for_sim.h,
    // run_sim_button_clicked.h) flows - never both at once, so one label does.
    TGLabel       *status_label;
    int            no_of_events_int;
    TString        no_of_events_string;
    TString        no_of_threads_string;
    int            no_of_threads_int;
    // Seed of the current/most recent run, chosen by read_sim_params_from_gui()
    // and passed to the sim as argument 45. 0 = no run yet.
    long           run_seed_long = 0;
    TString        run_seed_string;
    int            no_of_cores_int;
    
    TString        no_of_cores_string;
    double         det_inner_radius_double;
    double         det_outer_radius_double;
    double         det_length_double;
    double         det_source_dis_double;

    // One raw and one resolution-broadened spectrum per detector, in detector
    // order, filled by plot_spec_button_clicked() from the run's output.root
    // and read back by export_spec_button_clicked(). Empty until the first
    // plot of the session; the export checks that before doing anything.
    std::vector<TH1D*> h1;
    std::vector<TH1D*> h1_gaus;
    // Which detector each entry of h1/h1_gaus belongs to, zero-based. Not the
    // position in h1 any more: the plot-detector slots above can plot detector
    // 3 and 5 alone, and everything downstream (the legend's material, the
    // export's geometry and filenames) needs the detector, not the curve's
    // place in the vector.
    // The summed spectrum, when one is asked for, is an entry of h1 like any
    // other so that the drawing, the y-range, the legend and the export all
    // reach it without a second path - but it belongs to no single detector,
    // and this is what its h1_det_index entry holds. Everything that looks a
    // detector up (its material, its geometry, its efficiency slot) has to
    // check for it first; everything that only reads the histogram does not.
    // constexpr, not const: push_back() takes it by reference, which needs the
    // member to have a definition, and in C++17 a static constexpr member is
    // implicitly inline and so has one without a separate .cpp line.
    static constexpr int SUM_SPECTRUM_INDEX = -1;
    std::vector<int>   h1_det_index;
    int      no_of_bins_h1 = 10000;
    double   min_bin_h1    = 0.0;
    double   max_bin_h1    = 10.0;
    TFile   *f1 = nullptr;
    TCanvas *c1 = nullptr;

    // How many gammas geometrically entered each detector's crystal over the
    // whole run, summed from the sim's per-event "fHit..." ntuple columns by
    // plot_spec_button_clicked() - one entry per detector in the file, same
    // indexing as det_runs/h1_det_index. This is what export_spec_button_
    // clicked() now divides by (instead of the analytic on-axis solid-disc
    // solid angle, detector_geom_frac()) to get the intrinsic efficiency, so
    // an annular, tapered or off-axis crystal - none of which that formula
    // could see - gets the right answer too.
    // last_hit_data_valid is false for a file written before the sim carried
    // these columns (or one somehow missing them), in which case the export
    // falls back to the old analytic formula and says so.
    std::vector<double> last_hit_total_double;
    bool                 last_hit_data_valid = false;

    // Efficiencies of the most recent export, one entry per detector (the
    // batch summary writes a row per detector from these, and the Information
    // panel shows the selected detector's).
    std::vector<double> last_absolute_det_eff_double;
    std::vector<double> last_absolute_photopeak_eff_double;
    TString  batch_summary_file_name_string;

    // Every gamma line's efficiency (not just the primary one), for a
    // radioactive source with several lines - or the single beam energy as a
    // one-line list. last_run_peaks is the source's line list, the same for
    // every detector in a run; last_absolute_peak_eff_double[k] /
    // last_intrinsic_peak_eff_double[k] are detector k's per-line
    // efficiencies, indexed the same way as last_run_peaks. The batch summary
    // reports one Energy/Absolute/Intrinsic column triple per line from
    // these, instead of collapsing a multi-line isotope down to its primary
    // peak.
    std::vector<IsotopePeak> last_run_peaks;
    std::vector<std::vector<double>> last_absolute_peak_eff_double;
    std::vector<std::vector<double>> last_intrinsic_peak_eff_double;

    // Efficiency summary of the most recent export, mirrored into the
    // Information panel by update_info_frame(). Written by
    // export_spec_button_clicked() from the same numbers it writes into the
    // .ascii header, so panel and file can never disagree; last_eff_valid
    // stays false until the first export of the session, which is when the
    // panel starts showing the block at all.
    // All per detector, in detector order, same as the two vectors above.
    bool     last_eff_valid = false;
    std::vector<double> last_solid_angle_sr_double;      // Omega subtended by the crystal face at the source
    std::vector<double> last_geom_frac_double;           // Omega/4pi
    std::vector<double> last_face_dis_cm_double;         // source to that face
    std::vector<double> last_intrinsic_det_eff_double;   // total, per decay / geometric fraction
    std::vector<double> last_intrinsic_photopeak_eff_double;
    double   last_eff_peak_kev_double        = 0.0; // line the photopeak numbers belong to - the source's, so shared
    TString  last_eff_peak_label_string;

    // Maps a label's window id to the check/radio button it visually labels.
    // Every checkbox/radio button's on/off icon is a separate, small widget
    // from its label (an 18px label text clips against the icon's fixed
    // size), so clicking the label has to be forwarded to the button it sits
    // next to; label_click_slot() is the one shared handler for every such
    // label (see CreateLabeledCheckButton and the label-decoupling in
    // CreateRadioGroup/CreateCheckGroup).
    std::map<Window_t, TGButton*> label_click_targets;

    // The same two lookups for the isotope picker's LaTeX labels, which are
    // embedded canvases rather than TGLabels (see CreateLatexLabel). A canvas
    // reports its clicks through its own ProcessedEvent() signal rather than
    // as an Event_t carrying a window id, and the sender it hands the slot is
    // the TCanvas - so these are keyed by that pointer instead of by
    // Window_t. Kept separate from the maps above rather than merged: a
    // canvas id and an X window id are numbers from two different spaces and
    // must not be looked up in one map.
    std::map<TCanvas*, TGButton*> latex_label_targets;
    std::map<TCanvas*, TString>   latex_label_infos;

    // Maps a clickable widget's window id to its descriptive help text, shown
    // in control_info_label when that widget is clicked (see
    // MakeInfoClickable()/control_info_label_clicked()). Covers plain labels,
    // the labels of check/radio buttons (whose click ALSO toggles the button,
    // via label_click_slot()) and the number entries' own text fields, so
    // every entry in it is looked up by the window the click landed on.
    std::map<Window_t, TString> control_info_targets;

    // Help text for widgets that have no window of their own to key on and no
    // spare signal argument to carry a string - i.e. the text buttons and the
    // check/radio icons, which are connected to show_control_info_id() with
    // their index into this vector baked in as a default argument, exactly the
    // way CreateRadioGroup bakes in a button id.
    std::vector<TString> control_info_by_id;

    // One entry per button that disable_everything()/enable_everything()
    // should manage, populated by CreateButton() at construction time so a
    // new button only needs to opt in there, not in both functions. Null
    // can_disable/can_enable means "always disable"/"always enable"; a
    // non-null one overrides that button's behaviour (see run_sim_button's
    // and export_spec_button's CreateButton() calls in class_definitions.h).
    struct LockoutButtonDef {
        TGTextButton* button;
        std::function<bool()> can_disable;
        std::function<bool()> can_enable;
    };
    std::vector<LockoutButtonDef> lockout_buttons;

    private:
    // `info`, here and on every Create* helper below, is the Control Info
    // panel's text for the widget being built (see control_info_text.h);
    // nullptr means "no help text", which is what an unlabelled spacer or a
    // purely decorative widget gets.
    TGTextButton* CreateButton(TGCompositeFrame* parent,
                               const char* label,
                               const char* handler,
                               bool lockout = true,
                               std::function<bool()> can_disable = nullptr,
                               std::function<bool()> can_enable = nullptr,
                               const char* info = nullptr);
    TGHorizontalFrame* CreateEntryRow(TGCompositeFrame* parent,
                                      const char* label_text,
                                      TGLabel*& row_label,
                                      TGNumberEntry*& row_entry,
                                      Double_t init_value,
                                      Int_t digit_width,
                                      TGNumberFormat::EStyle entry_style,
                                      Int_t entry_width = 110,
                                      const char* info = nullptr);
    // Builds a number entry inside its own wrapper frame (the entry's real
    // parent, so its window is correctly reparented - adding it to a wrapper
    // after construction leaves its X window under the wrong parent and it
    // never appears) so it can be AddFrame'd with kLHintsExpandX - claiming
    // the same column share its label above spans - while rendering at a
    // fixed, compact width instead of stretching to fill that column.
    // The wrapper stacks vertically so a dimension entry can carry its
    // converted-value line (see unit_conversions) directly underneath; pass
    // conv_label to have that second label built and handed back, and register
    // it with add_unit_conversion() once the row's unit selector exists.
    // pass label_text to have the column's caption built *inside* this wrapper,
    // above the entry, and handed back through col_label. That is the only way
    // a caption stays centred over its entry: a separate labels row laid out
    // with kLHintsExpandX does not produce equal columns - ExpandX shares out
    // the *leftover* space, so each column ends up its own natural width plus
    // an equal slice, and captions drift further off their entries the further
    // right they sit. Inside the wrapper there is only one column to centre in.
    TGVerticalFrame* CreateNarrowEntry(TGCompositeFrame* row,
                                       TGNumberEntry*& entry,
                                       Double_t init_value,
                                       Int_t digit_width,
                                       TGNumberFormat::EStyle entry_style,
                                       Int_t width = 80,
                                       const char* info = nullptr,
                                       TGLabel** conv_label = nullptr,
                                       const char* label_text = nullptr,
                                       TGLabel** col_label = nullptr);
    // Retitles a caption built by CreateNarrowEntry's label_text. The new text
    // is a different width, so the label has to be resized to it and its column
    // (and the row holding the column, whose width may now change) re-laid-out,
    // or the caption stays at its old size and slides off centre.
    void retitle_column_label(TGLabel* label, const char* text);
    // Titled grid of exclusive radio buttons; replacement for TGComboBox
    // selectors (the combo popup mis-sizes on this ROOT build). Exclusivity
    // is manual, via the per-group *_radio_clicked slots below.
    // `infos`, when given, is a parallel array of per-button help texts, one
    // for each of the n labels (see control_info_text.h).
    TGGroupFrame* CreateRadioGroup(TGCompositeFrame* parent, const char* title,
                                   UInt_t cols,
                                   const char* const* labels, Int_t n,
                                   TGRadioButton** btns,
                                   Int_t default_id, const char* click_slot,
                                   const char* const* infos = nullptr);
    // The same buttons in an untitled frame, for a group that is already named
    // by something next to it and does not need a titled box of its own (the
    // wall material picker, captioned by a plain label on its row).
    TGVerticalFrame* CreateRadioRows(TGCompositeFrame* parent,
                                     UInt_t cols,
                                     const char* const* labels, Int_t n,
                                     TGRadioButton** btns,
                                     Int_t default_id, const char* click_slot,
                                     const char* const* infos = nullptr);
    // Shared body of the two above: lays the icon+label pairs out as `cols`
    // per horizontal row inside `container`.
    void FillRadioButtons(TGCompositeFrame* container,
                          UInt_t cols,
                          const char* const* labels, Int_t n,
                          TGRadioButton** btns,
                          Int_t default_id, const char* click_slot,
                          const char* const* infos);
    // Same layout as CreateRadioGroup but with independent (multi-select)
    // check buttons; used by the isotope picker.
    //
    // With latex_labels set, each label is drawn as TLatex in a small embedded
    // canvas instead of as a TGLabel, and the strings in `labels` are read as
    // LaTeX (^{137}Cs, LaBr_{3}:Ce) rather than as plain text - see
    // CreateLatexLabel. The isotope and material pickers both ask for this;
    // the shape picker is a radio group and has nothing to raise or lower
    // anyway, so it stays on the cheaper TGLabel path.
    TGGroupFrame* CreateCheckGroup(TGCompositeFrame* parent, const char* title,
                                   UInt_t cols,
                                   const char* const* labels, Int_t n,
                                   TGCheckButton** btns,
                                   Int_t default_id, const char* click_slot,
                                   const char* const* infos = nullptr,
                                   bool latex_labels = false);
    // A TGLabel-shaped cell that draws `latex_text` with TLatex instead of
    // with the GUI's own font, so it can carry a superscript. Clicking it
    // toggles `btn` and shows `info` in the Control Info panel, exactly as
    // clicking a TGLabel built by the same caller would. The cell is sized to
    // the text it holds, in the label colour and on the GUI background, so it
    // is indistinguishable from a label except for the glyphs.
    TRootEmbeddedCanvas* CreateLatexLabel(TGCompositeFrame* parent,
                                          const char* latex_text,
                                          TGButton* btn,
                                          const char* info = nullptr);
    // Pixel width TLatex needs for `latex_text` at the picker's font and size.
    // Measured on a throwaway batch canvas, since a TLatex only knows its
    // extent once it has been painted somewhere.
    UInt_t measure_latex_width(const char* latex_text) const;
    // The GUI's own frame background as a ROOT colour index, so a label
    // canvas can be filled with it and leave no visible seam. Resolved once.
    static Color_t gui_background_color();
    // The colour the app's plain labels are actually painted in, as a ROOT
    // colour index a TLatex can be drawn in - so a LaTeX label and a TGLabel
    // beside it are the same blue. Resolved once.
    static Color_t latex_label_text_color();
    // Builds a standalone check button whose on/off icon is a separate,
    // small widget from its label (see the comment on label_click_targets
    // for why), for the checkboxes outside CreateRadioGroup/CreateCheckGroup
    // (Al casing, plastic/wall cover, visualisation options, batch mode).
    // Returns the row to add to the caller's layout; out_button is the
    // checkbox itself (SetState()/status-string reads elsewhere are unchanged).
    // latex_label reads label_text as LaTeX and draws it with TLatex, exactly
    // as CreateCheckGroup's flag of the same name does.
    TGHorizontalFrame* CreateLabeledCheckButton(TGCompositeFrame* parent,
                                                const char* label_text,
                                                TGCheckButton*& out_button,
                                                const char* info = nullptr,
                                                bool latex_label = false);
    // Registers an existing widget so clicking it shows help_text in
    // control_info_label (see control_info_targets/control_info_label_clicked).
    // The TGLabel form is for plain labels; the TGNumberEntry form registers
    // the entry's own text field, so clicking into a value explains it too.
    void MakeInfoClickable(TGLabel* lbl, const TString& help_text);
    void MakeInfoClickable(TGNumberEntry* entry, const TString& help_text);
    // Word-wraps prose help text to the Control Info panel's width, keeping
    // any newlines already in it as hard paragraph breaks - so the INFO_*
    // strings can be written as ordinary sentences. width_px <= 0 means "use
    // info_wrap_px", the panel width measured once the window is laid out.
    TString wrap_info_text(const TString& text, Int_t width_px = 0) const;
    // The 18px label font, shared by set_style() and the pixel-accurate
    // wrapping in wrap_info_text() - proportional, so the wrap has to measure
    // words rather than count characters.
    static FontStruct_t label_font();
    // Usable text width of the Control Info panel in pixels, measured from
    // control_info_frame. Called once at the end of the constructor to fill
    // info_wrap_px; see that member for why it is not re-measured per click.
    Int_t measure_info_wrap_px() const;
    // Records help_text in control_info_by_id and returns its index, for the
    // widgets that carry their help text as a baked-in slot argument rather
    // than a window id (see control_info_by_id).
    Int_t register_control_info(const TString& help_text);
    // Connects btn so that pressing it also shows info in the Control Info
    // panel, alongside whatever the button already does. No-op if info is null.
    void connect_button_info(TGButton* btn, const char* info);
    void show_control_info(const TString& help_text); // paints the panel and re-lays it out
    // Per-picker help text generated from isotope_table.h/material_table.h, so
    // adding an isotope or material needs no new INFO_* string.
    TString isotope_info_text(const IsotopeDef& iso) const;
    TString material_info_text(const MaterialDef& mat) const;
    Int_t radio_group_selected(TGRadioButton* const* btns, Int_t n) const; // 1-based checked id
    void set_radio_group(TGRadioButton* const* btns, Int_t n, Int_t id); // check id, no signals
    void set_radio_group_enabled(TGRadioButton* const* btns, Int_t n, Bool_t on, Int_t selected_id);
    // Check-group equivalent of set_radio_group_enabled: restores the ticks
    // recorded in `checked` on enable (disabled buttons forget them).
    void set_check_group_enabled(TGCheckButton* const* btns, Int_t n, Bool_t on, const bool* checked);
    Int_t selected_isotope_count() const; // how many isotope checkboxes are ticked
    Int_t selected_material_count() const; // how many material checkboxes are ticked

public:
    // Radio-group click slots: enforce exclusivity within the group, record
    // the selection (disabled buttons forget their checked flag, so the
    // member int is the durable record), then run the same handler the old
    // combo's Selected(Int_t) signal drove. The id is baked into each
    // button's Connect() as a default argument.
    void rad_source_radio_clicked(Int_t id)     { set_radio_group(rad_source_rbtn, 4, id); rad_source_int = id; rad_source_selected(id); }
    void rad_nuclei_checkbox_clicked(Int_t id); // keeps >=1 isotope ticked, records ticks, refreshes dependent widgets
    void det_shape_radio_clicked(Int_t id)      { set_radio_group(det_shape_rbtn, no_of_shapes, id); det_shape_int = id; det_shape_selected(id); }
    void det_mat_checkbox_clicked(Int_t id); // keeps >=1 material ticked, refreshes the batch-mode lock
    // Switches which detector the column's widgets edit: stores what is on
    // screen into the outgoing detector, then loads the incoming one.
    void det_select_radio_clicked(Int_t id);
    void batch_quantity_radio_clicked(Int_t id) { set_radio_group(batch_quantity_rbtn, no_of_batch_quantities, id); batch_quantity_selected(id); }
    void wall_material_radio_clicked(Int_t id)  { set_radio_group(wall_material_rbtn, 2, id); wall_material_int = id; update_info_frame(); }
    // The casing's two pieces choose their materials independently.
    void al_curved_material_radio_clicked(Int_t id) { set_radio_group(al_curved_material_rbtn, no_of_cover_materials, id); al_curved_material_int = id; update_info_frame(); }
    void al_front_material_radio_clicked(Int_t id)  { set_radio_group(al_front_material_rbtn, no_of_cover_materials, id); al_front_material_int = id; update_info_frame(); }
    void target_ladder_material_radio_clicked(Int_t id) { set_radio_group(target_ladder_material_rbtn, 3, id); target_ladder_material_int = id; update_info_frame(); }
    // Shared slot for every mm/cm/in radio button; id encodes both which
    // selector and which unit - see unit_selector_clicked() in unit_helpers.h.
    void unit_selector_clicked(Int_t id);
    // Shared slot for every decoupled check/radio label (see
    // label_click_targets): simulates a real click on whichever button the
    // clicked label belongs to.
    void label_click_slot(Event_t *event);
    // The same, for the isotope picker's LaTeX labels: a canvas reports its
    // clicks through ProcessedEvent(Int_t,Int_t,Int_t,TObject*) rather than as
    // an Event_t, and identifies itself as the signal's sender - see
    // latex_label_targets.
    void latex_label_click_slot(Int_t event, Int_t px, Int_t py, TObject *selected);
    // Shared slot for every widget registered via MakeInfoClickable(): shows
    // that widget's help text (control_info_targets) in control_info_label,
    // instead of toggling a button.
    void control_info_label_clicked(Event_t *event);
    // Shared slot for every widget whose help text is held in
    // control_info_by_id (text buttons, check/radio icons): shows entry `id`
    // of that vector, which is baked into each Connect() as a default argument.
    void show_control_info_id(Int_t id);

private:

public:

MyMainFrame(const TGWindow *p, UInt_t w, UInt_t h);
    virtual ~MyMainFrame();
    void import_energy_dis_file_button_clicked(); // Action for "Click Me" button
    void parameters_help_button_clicked();
    void al_cover_checkbox_clicked(); // Toggles the cover's material, thickness and gap controls
    void plastic_cover_checkbox_clicked(); // Toggles the plastic disc fields
    void wall_disc_checkbox_clicked(); // Toggles the wall material/thickness/radius fields
    void target_ladder_checkbox_clicked(); // Toggles the tantalum target ladder
    void table_checkbox_clicked(); // Toggles the wooden table's dimension/position fields
    void clear_build_button_clicked(); // Action for "Click Me" button
    bool run_cmake(); // Runs cmake in src/build; returns false on failure
    bool run_make(); // Runs make in src/build; returns false on failure
    void build_button_clicked(); // Runs cmake, then make if cmake succeeded
    void run_sim_button_clicked(); // Starts a run, or stops the sweep if one is running
    bool run_single_sim(bool batch_mode_on, double batch_value_double, int isotope_id = 0, int material_id = 0); // Runs one simulation, optionally with a batch-supplied energy/source distance, or a specific isotope/material (0 = first ticked box)
    // run_single_sim() split into stages, in the order it calls them - each
    // in its own file:
    void read_sim_params_from_gui(bool batch_mode_on, double batch_value_double, int isotope_id, int material_id); // Reads every widget into the *_int/*_double/*_string members below - validate_config() covers rejecting invalid values, so this always succeeds. read_sim_params_from_gui.h
    TString build_spec_filename(); // Assembles spec_file_name_string from the members read_sim_params_from_gui() just populated. build_spec_filename.h
    // Run identity/provenance helpers behind build_spec_filename() and the
    // .ascii export - see spec_run_record.h for why the filename no longer
    // spells every parameter out.
    TString canonical_param_string(const TString& swept_keys = "") const; // Every run parameter as one deterministic "key=value|" string; keys a batch sweeps are masked to "*". spec_run_record.h
    TString param_hash_tag(const TString& canonical) const; // 6 hex characters of a canonical string; the filename's uniqueness, fixed length however many parameters exist. spec_run_record.h
    TString build_batch_summary_stem(const TString& swept_keys, const TString& sweep_def) const; // Same five-slots-plus-hash naming as build_spec_filename(), with each swept slot standing in for its quantity. spec_run_record.h
    void write_param_block(std::ostream& out) const; // Writes every parameter into the exported .ascii as "#| key = value" lines that lift back out into a loadable .gset. spec_run_record.h
    TString unique_export_stem(const TString& dir, const TString& stem, const TString& ext) const; // First free stem/_002/_003/... in dir - an existing export is never overwritten. spec_run_record.h
    TString build_sim_exe_command(); // Assembles the "./sim ..." command line from the same members. build_sim_exe_command.h
    void write_detector_table(); // Writes src/build/detectors.dat, one line per detector - the sim's argument 34. build_sim_exe_command.h
    bool launch_and_wait_for_sim(const TString &exe_command); // Runs exe_command in the background, polls until it finishes, returns success. launch_and_wait_for_sim.h
    void update_run_sim_button_mode(); // Relabels run_sim_button as Run/Stop to match sim_running/batch_running. launch_and_wait_for_sim.h
    bool is_sim_process_running(); // True if this run's launcher process (sim_pid) is still alive. launch_and_wait_for_sim.h
    void stop_running_sim(); // Sends SIGTERM (then SIGKILL if needed) to the running sim process, if any. launch_and_wait_for_sim.h
    void batch_mode_checkbox_clicked(); // Toggles the batch mode controls
    void batch_quantity_selected(Int_t); // Toggles which sweep range (energy or distance) is editable
    void update_batch_ui_state(); // Shared logic for enabling/disabling batch range fields
    void emit_2pi_checkbox_clicked(); // Toggles half-sphere (2pi) emission; see emit_2pi_on
    // Fraction of the full sphere the source actually emits into: 0.5 in 2pi
    // mode, 1 otherwise. The exported efficiencies divide by it so a 2pi run
    // reports the same per-decay numbers as the equivalent 4pi run.
    double emitted_solid_angle_fraction() const;
    void vis_mode_checkbox_clicked(); // Toggles the visualisation sub-options
    void update_vis_mode_ui_state(); // Shared logic for enabling/disabling the visualisation sub-options
    void plot_spec_button_clicked(); // Action for "Click Me" button
    void exit_button_clicked();  // Action for "Exit" button
    void set_style(TGFrame*);
    FontStruct_t entry_font(); // Cached 18px font used for entries
    // 12px font for the converted-value lines under the dimension entries, so
    // they read as an annotation rather than as a second field. Cached.
    FontStruct_t conversion_font();
    void style_conversion_label(TGLabel* lbl); // conversion_font(), left as the default colour
    void det_shape_selected(Int_t);
    void det_dia_checkbox_clicked(); // Toggles radius-entries-as-diameter mode (cylinder only)

    // ---- Several detectors, one set of widgets (see det_cfg) --------------
    // Copies the Detector column's widgets into det_cfg[active_det_int - 1].
    // Called before anything reads det_cfg (a detector switch, a run, a .gset
    // save), so what is on screen is never lost.
    void store_active_detector();
    // The reverse: paints det_cfg[active_det_int - 1] onto the widgets, and
    // brings along everything that follows from it - the per-shape dimension
    // captions, the diameter tick's availability, the Al entries' enabled
    // state and the Information panel.
    void load_active_detector();
    // Applies a new detector count: greys out the "Det k" buttons beyond it,
    // pulls the selection back if it pointed at one of those, and seeds any
    // detector being used for the first time from detector 1 (so a new
    // detector starts as a copy of one that is already set up, and only its
    // angle usually needs changing). Called by the number entry and by a
    // .gset load.
    void no_of_detectors_changed();
    // Resolves det_cfg[i] into the sim's fixed units. batch_length is the
    // sweep's value for a detector-length sweep (only applied to the active
    // detector), material_id forces a material during a selection batch;
    // 0/negative means "use what is ticked".
    DetectorRun resolve_detector(int i, bool batch_mode_on, double batch_value_double, int material_id) const;
    // Per-detector counterparts of write_geometry_field()/read_geometry_field():
    // the same .gset keys and the same value-then-unit line layout, but reading
    // and writing det_cfg[k] instead of the widgets (which only ever hold the
    // selected detector). Detector 1 uses the unprefixed keys; the rest are
    // prefixed "det<k>_". See detector_selection.h.
    bool detector_field(const DetectorConfig& c, const char* key,
                        double& value, const char*& unit_key, int& unit_id) const;
    void set_detector_field(DetectorConfig& c, const char* key, double value, int unit_id);
    void write_detector_field(std::ofstream& out, int k, const char* key);
    void read_detector_field(int k, const char* key,
                             const std::function<double(const char*, double)>& getD,
                             const std::function<TString(const char*, const char*)>& getS);
    // "Det 1"/"Det 2"/... - the selector's button labels, and the suffix the
    // per-detector spectrum files and plot legend entries carry.
    static TString detector_label(int i_zero_based) { return TString::Format("Det %d", i_zero_based + 1); }

    // Names a SET of detectors - the ones a summed spectrum adds up. Written
    // out term by term ("Det 1+Det 3"), except for a contiguous run of three or
    // more, which becomes "Det 1-32": a 32-detector array's sum is named in a
    // plot legend, in a caption and in a filename, and thirty-two "+Det n"
    // terms fit in none of the three. Two detectors are left as a pair, "Det
    // 1-2" being no shorter than "Det 1+Det 2" and less plain.
    static bool detector_set_is_run(const std::vector<int>& dets)
    {
        if (dets.size() < 3) return false;
        for (size_t i = 1; i < dets.size(); ++i)
            if (dets[i] != dets[i-1] + 1) return false;
        return true;
    }
    static TString detector_set_label(const std::vector<int>& dets)
    {
        if (dets.empty()) return TString();
        if (detector_set_is_run(dets))
            return TString::Format("Det %d-%d", dets.front() + 1, dets.back() + 1);
        TString out;
        for (size_t i = 0; i < dets.size(); ++i)
            out += (i ? "+" : "") + detector_label(dets[i]);
        return out;
    }
    // The same set as a filename fragment - bare numbers, no "Det".
    static TString detector_set_tag(const std::vector<int>& dets)
    {
        if (detector_set_is_run(dets))
            return TString::Format("%d-%d", dets.front() + 1, dets.back() + 1);
        TString out;
        for (size_t i = 0; i < dets.size(); ++i)
            out += TString::Format(i ? "+%d" : "%d", dets[i] + 1);
        return out;
    }
    UnitSelector* make_unit_selector(TGCompositeFrame* parent, int default_unit_id); // mm/cm/in radio buttons
    // A dimension entry, the selector giving its unit, and the small label
    // under the entry that repeats the value in the other measuring system:
    // inches while the selector is on mm or cm, centimetres while it is on in.
    // The point is the mixed-unit datasheets these dimensions come from - a
    // crystal quoted in inches next to a casing quoted in mm - so the number
    // you did not type is always on screen.
    std::vector<UnitConversionDef> unit_conversions;
    // Registers one entry/selector/label triple and connects the entry so the
    // line follows what is typed. Call once the row's selector exists.
    void add_unit_conversion(TGNumberEntry* entry, UnitSelector* sel, TGLabel* label);
    void update_unit_conversions(); // repaints every registered conversion line
    // Every selector built by make_unit_selector(), in build order: a button's
    // position here is baked into its Clicked() connection so
    // unit_selector_clicked() can find the selector it belongs to.
    std::vector<UnitSelector*> unit_selectors;
    double unit_id_to_cm(int unit_id) const; // Conversion factor from a unit selector id to cm
    double unit_id_to_inch(int unit_id) const; // Conversion factor from a unit selector id to inch
    double unit_id_to_mm(int unit_id) const; // Conversion factor from a unit selector id to mm
    TString unit_id_name(int unit_id) const; // "mm"/"cm"/"in" for a unit selector id
    int unit_id_from_name(const TString& name) const; // inverse of unit_id_name; unrecognised/"cm" -> 2
    std::string format_dim(double value, int precision = 3) const; // fixed-precision string for a converted dimension value

    // Registry of numeric geometry fields (radii, length, Al/plastic/wall
    // dims, source/wall distance, wall angle) - see GeometryFieldDef above.
    // Populated once in the constructor after every entry/combo exists.
    std::vector<GeometryFieldDef> geometry_fields;
    void init_geometry_fields();
    const GeometryFieldDef* find_geometry_field(const char* key) const;
    void write_geometry_field(std::ofstream& out, const char* key); // save_settings_button_clicked() helper
    void read_geometry_field(const char* key, // load_settings_button_clicked() helper
                              const std::function<double(const char*, double)>& getD,
                              const std::function<TString(const char*, const char*)>& getS);

    // Registry of optional geometry pieces (Al casing, plastic cover, wall
    // disc) - see OptionalComponentDef above. Populated once in the
    // constructor after every relevant checkbox/entry exists.
    std::vector<OptionalComponentDef> optional_components;
    void init_optional_components();
    OptionalComponentDef* find_optional_component(const char* key);
    void apply_optional_component_state(OptionalComponentDef& c, bool on); // sets status_string, toggles entries, runs on_toggle
    void optional_component_checkbox_clicked(const char* key); // shared body of al_cover/plastic_cover/wall_disc_checkbox_clicked()
    void write_optional_component(std::ofstream& out, const char* key); // save_settings_button_clicked() helper
    bool read_optional_component(const char* key, // load_settings_button_clicked() helper; returns the loaded on/off state
                                  const std::function<int(const char*, int)>& getI);

    // Registry of sweepable batch quantities (particle energy/source
    // distance/detector length/source Y/Z position) - see BatchQuantityDef
    // above. Populated once in the constructor after every relevant
    // entry/combo exists.
    std::vector<BatchQuantityDef> batch_quantities;
    void init_batch_quantities();
    const BatchQuantityDef* find_batch_quantity(int id) const;
    const BatchQuantityDef* find_batch_quantity(const TString& gset_id) const;
    TString batch_quantity_unit(const BatchQuantityDef& def) const; // current unit string, from unit_sel or fixed_unit

    // Centralized config validation, replacing the two ad hoc checks that
    // used to live inline in read_sim_params_from_gui() (inner<outer
    // radius) and run_sim_button_clicked() (batch min/max/step) - both read
    // straight from widget state, so this runs identically right after a
    // .gset load and right before a sim launch (run_single_sim()). Logs an
    // error and returns false on the first failing rule.
    bool validate_config();
    // True when 2+ isotope x material combinations are ticked (a
    // "selection batch": one run per combination). Shared by
    // validate_config() and run_sim_button_clicked(), which additionally
    // needs the actual ticked ids for the sweep loop.
    bool is_selection_batch() const;

    void rad_source_selected(Int_t);
    void update_info_frame(); // refreshes the always-on Information (distances) panel
    void save_settings_button_clicked(); // Saves all GUI parameters to a .gset file chosen by the user
    void load_settings_button_clicked(); // Loads a .gset file and applies it to the GUI
    void reuse_seed_button_clicked(); // Copies the last run's seed into the seed entry
    void export_spec_button_clicked();
    void disable_everything();
    void enable_everything();
    void LoadFile(const char *filename);  // Function to load file into TGTextView
    TH1D* spec2gauss(const TH1D* hist, Double_t res_a, Double_t res_b); // sigma(E) = sqrt(res_a + res_b*E)
    
    virtual void CloseWindow();  // Properly handle window close
    TString       pwd_path;
};    