#pragma once
#include <cmath>
#include "TString.h"
#include "material_table.h" // no_of_materials_table
#include "shape_table.h"    // no_of_shapes_table

// Name of detector i's energy column in the Scoring ntuple, and of one of its
// columns in simulationInfo. Detector 1 keeps the bare name the
// single-detector build wrote ("fEdep", "fdetDistance"), so an existing
// analysis reads a multi-detector file as it always did; the rest are
// suffixed "_2", "_3", ...
//
// MUST match MyRunAction::DetectorColumnName() in sim/run.hh, which is what
// actually books the columns - the two are separate because the GUI and the
// simulation are separate programs and share no headers.
inline TString detector_column_name(const char* base, int i)
{
    return (i == 0) ? TString(base) : TString::Format("%s_%d", base, i + 1);
}
inline TString edep_column_name(int i) { return detector_column_name("fEdep", i); }
// Detector i's geometric-hit column - how many distinct gammas entered its
// crystal in a given event (MyEventAction::AddHit() in sim/event.hh/.cc).
// MUST match MyRunAction::HitColumnName() in sim/run.hh.
inline TString hit_column_name(int i) { return detector_column_name("fHit", i); }

// Unit vector from the source towards a detector at polar angle `angle_deg`
// from the beam and azimuth `azimuth_deg` about it.
//
// The BEAM runs along +z, so these are the textbook spherical angles: the
// angle is the polar angle from +z and the azimuth is measured in the xy
// plane from +x towards +y, i.e. a right-handed rotation about the beam. That
// is also what the axes drawn in the Geant4 viewer show - blue is +z, the beam
// and the polar axis; red is +x, where azimuth 0 puts a detector; green is +y,
// azimuth 90. Azimuth 0 therefore keeps the detector in the zx plane on the +x
// side, where every detector sat before there was an azimuth, and the pair
// reduces to (sin a, 0, cos a) there.
//
// The same expression MyDetectorConstruction::DetectorRotation() builds its
// local +z from (sim/construction.cc); repeated here because the GUI and the
// simulation are separate programs sharing no headers, and the GUI needs it
// for the Information panel's source-to-object distances.
inline void detector_direction(double angle_deg, double azimuth_deg,
                               double& dx, double& dy, double& dz)
{
    const double a = angle_deg   * M_PI/180.0;
    const double z = azimuth_deg * M_PI/180.0;
    dx = std::sin(a)*std::cos(z);
    dy = std::sin(a)*std::sin(z);
    dz = std::cos(a);
}

// How many detectors the setup may hold. The Detector column's "Editing"
// selector shows one button per detector, eight to a row, so raising this
// costs a row of buttons and nothing else - every other site loops over
// no_of_detectors_int rather than hard-coding a count. The sim executable
// itself has no limit: it builds whatever the detector table lists.
static const int MAX_DETECTORS = 32;

// One detector's complete configuration, in the units and ids the GUI widgets
// use - NOT the fixed units the sim executable is given (that conversion
// happens once per run, in read_sim_params_from_gui()).
//
// The Detector column holds ONE set of widgets, and they always edit the
// detector currently selected there. So this struct is where a detector's
// settings live while another one is being edited: switching detectors runs
// store_active_detector() (widgets -> this) and then load_active_detector()
// (this -> widgets). Everything a detector owns is here, which is what lets
// two detectors differ in every respect - a LaBr3 cylinder at 90 deg next to a
// bare BGO hexagonal prism at 45 deg is an ordinary setup, not a special case.
//
// Everything the SOURCE owns - the plastic cover, the target ladder, the
// chamber wall, the emission solid angle, the beam energy - is deliberately
// NOT here: those are fixed in the lab frame and shared by every detector, as
// construction.cc's coordinate-convention block explains.
struct DetectorConfig
{
    // Shape picker id (1-based index into shape_table).
    int    shape_int = 1;

    // Material picker ticks. Multi-select like the isotope picker: one ticked
    // material is a plain run, several mean one run per material (a selection
    // batch). At least one is always ticked.
    bool   mat_on[no_of_materials_table] = { true };

    // Cylinder only: the two radius entries below hold diameters instead.
    bool   dia_on = false;

    // Crystal dimensions, in the unit radius_unit names (1 = mm, 2 = cm,
    // 3 = inch), matching UnitSelector::GetSelected(). For a box the two
    // "radii" are breadth and height instead.
    double inner_radius = 0.0;
    double outer_radius = 1.0;
    double length       = 1.0;
    int    radius_unit  = 3; // inch

    // Where this detector sits, as seen from the source: how far away its
    // crystal centre is, and the two angles giving the direction.
    //
    //   angle_deg   - polar, from the beam (+z) axis
    //   azimuth_deg - around the beam axis, from +x towards +y; 0 is the zx
    //                 plane on the +x side, where every detector sat before
    //                 there was an azimuth
    //
    //   direction = (sin a cos z, sin a sin z, cos a)
    //
    // so (90, 0) is +x - square-on to the chamber wall, the setup this program
    // started with - (90, 180) is -x, the opposite side of the source, and
    // (90, 90) is +y, straight out of the old plane.
    //
    // The third angle turns the detector about its OWN axis without moving it:
    //
    //   roll_deg    - right-handed about the axis, applied before the aiming
    //                 above; 0 is the frame the other two give on their own
    //
    // A round crystal is unchanged by it. A box or a polygon is not, and an
    // array of tapered polygons only closes when each one is rolled to mate
    // with its neighbours - see saved_parameters/4pi-array-32.gset.
    double source_dis      = 1.0; // unit is source_unit_sel, shared across every detector - see class_declarations.h
    double angle_deg       = 90.0;
    double azimuth_deg     = 0.0;
    double roll_deg        = 0.0;

    // This detector's own casing. Built for the cylinder and the polygons,
    // same as before; the entries stay editable for the other shapes so the
    // values survive a shape change.
    //
    // The casing is two pieces and each one has its own material and its own
    // thickness: the CURVED cover - the tube/shell around the crystal's sides,
    // and the inner tube lining a bore when there is one - and the FRONT disc
    // that closes it off facing the source. Everything else about the casing
    // (the crystal gap, and the radii, which follow from the crystal) is
    // shared, so there is one gap entry and one unit selector as before.
    //
    // Materials are 1 = aluminium, 2 = lead; both default to aluminium, which
    // is the casing this program had before the front disc could differ.
    bool   al_cover_on = true;
    double al_curved_thickness = 1.0;
    double al_front_thickness  = 1.0;
    int    al_curved_material_int = 1;
    int    al_front_material_int  = 1;
    double al_gap       = 1.0;
    int    al_unit      = 1; // mm
};

// One detector's parameters for ONE run, resolved into the fixed units the sim
// executable and the spectrum bookkeeping expect - the counterpart of the
// *_double/*_string members read_sim_params_from_gui() has always filled, one
// per detector instead of one in total.
//
// Radii and length are in INCHES, the source distance in CM, the casing thicknesses
// and gap in MM, the angle in DEGREES - exactly the units the detector table
// file (and, for a single detector, the sim command line) carries, so nothing
// downstream has to convert again.
struct DetectorRun
{
    TString shape_string;    // shape_table.h sim_token: "cylinder" | "box" |
                             // "sphere" | "hexagon" | "pentagon" | the tapers
    TString mat_string;      // sim token, e.g. "LaBr3"
    int     mat_int = 1;     // 1-based index into material_table
    int     shape_int = 1;   // 1-based index into shape_table
    double  inner_radius = 0.0; // inches
    double  outer_radius = 0.0; // inches
    double  length       = 0.0; // inches
    double  source_dis   = 0.0; // cm
    double  angle_deg    = 90.0;
    double  azimuth_deg  = 0.0;
    double  roll_deg     = 0.0;
    bool    al_cover_on  = false;
    double  al_curved_thickness = 0.0; // mm
    double  al_front_thickness  = 0.0; // mm
    // Sim tokens for the two pieces' materials: "Al" or "Pb" (see
    // cover_material_token()).
    TString al_curved_mat_string = "Al";
    TString al_front_mat_string  = "Al";
    int     al_curved_material_int = 1;
    int     al_front_material_int  = 1;
    double  al_gap       = 0.0; // mm
};

// The two casing materials, in the one place both the GUI captions and the
// tokens the sim executable is given come from. 1 = aluminium, 2 = lead.
static const int no_of_cover_materials = 2;
inline const char* cover_material_name(int id)  { return (id == 2) ? "Lead" : "Aluminium"; }
inline const char* cover_material_token(int id) { return (id == 2) ? "Pb" : "Al"; }
// The .gset spelling, and its inverse - lowercase names, like wall_material
// and target_ladder_material.
inline const char* cover_material_gset_name(int id) { return (id == 2) ? "lead" : "aluminium"; }
inline int cover_material_id_from_name(const TString& s)
{
    return (s == "lead" || s == "Pb" || s == "pb") ? 2 : 1;
}
