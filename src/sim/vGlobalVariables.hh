#ifndef VGLOBAL_HH
#define VGLOBAL_HH

#include "G4AnalysisManager.hh"
#include "G4ThreeVector.hh"
#include <vector>
#include <cmath>

// ===================== Detectors =====================================
// One entry per detector in the setup, in the order the GUI lists them
// (detector 1 first). Everything a detector owns lives here: where it sits,
// what it is made of, how big it is and whether it carries an aluminium
// casing - so two detectors can differ in every one of those.
//
// Everything the SOURCE owns (the plastic cover, the target ladder, the
// chamber wall, the emission solid angle) stays in the plain globals below:
// those pieces are fixed in the lab frame and shared by every detector. See
// the coordinate-convention block at the top of construction.cc.
//
// Lengths are in Geant4 internal units by the time they get here; sim.cc does
// the conversion when it reads the detector table (or the legacy argv
// arguments). Both angles are in radians.
//
// A detector's direction from the source is the usual (polar, azimuthal) pair
// about the beam:
//
//     angle   - polar, from the beam (+z) axis
//     azimuth - around the beam axis, from +x towards +y; 0 keeps the detector
//               in the zx plane, on the +x side, which is where every detector
//               was before there was an azimuth at all
//
//     direction = (sin(angle)*cos(azimuth),
//                  sin(angle)*sin(azimuth),
//                  cos(angle))
//
// i.e. the textbook spherical pair, so (90, 0) is +x, (90, 180) is -x - the
// opposite side of the source - and (90, 90) is +y, directly out of the old
// plane.
//
// Those two aim the detector but say nothing about how it is turned about its
// own axis, which for a round crystal is all there is to say. A polygonal one
// has flats, and an array of them only closes if each crystal's flats line up
// with its neighbours' - so there is a third angle:
//
//     roll    - about the detector's OWN axis, right-handed about it, applied
//               before the aiming above; 0 leaves the frame exactly as it was
//               before there was a roll at all
//
// See DetectorRotation() in construction.cc for what the three build.
struct DetectorSpec
{
    G4String shape;        // "cylinder" | "box" | "sphere" | "hexagon" | "pentagon"
                           // | "hexagon_taper" | "pentagon_taper"
    G4String material;     // "NaI" | "LaBr3" | "CeBr3" | "HPGe" | "BGO" | "LaCl3"
    G4double innerRadius;  // box: breadth (full extent, not a radius)
    G4double outerRadius;  // box: height  (full extent, not a radius)
    G4double length;       // along the detector axis; unused by "sphere"
    G4double sourceDis;    // source (origin) to CRYSTAL CENTRE
    G4double angle;        // polar, from the beam (+z) axis, radians
    G4double azimuth;      // around the beam axis, radians; 0 = the zx plane, towards +x
    G4double roll = 0.;    // about the detector's own axis, radians; 0 = the frame
                           // the polar angle and azimuth give on their own
    G4bool   alCover;      // casing (built for "cylinder" and the polygons)
    // The casing is two pieces, each with its own material and thickness: the
    // CURVED cover - the tube/shell around the crystal's sides, and the inner
    // tube lining a bore when there is one - and the FRONT disc closing it off
    // towards the source. Materials are "Al" or "Pb"; a command line, which
    // carries only one thickness and no material, gives both pieces that
    // thickness in aluminium.
    G4double alCurvedThickness;
    G4double alFrontThickness;
    G4String alCurvedMaterial = "Al";
    G4String alFrontMaterial  = "Al";
    G4double alGap;        // crystal-to-casing gap
};

// Unit vector from the source towards a detector at this (polar, azimuthal)
// pair - the textbook spherical e_r, and also local +z in DetectorRotation()
// (construction.cc). The one formula both sim.cc's emission-hemisphere logic
// and construction.cc's placement use, so a future change to the aiming
// convention cannot desync one from the other the way two independent copies
// of it could.
inline G4ThreeVector DetectorDirectionFromAngles(G4double angle, G4double azimuth)
{
    return G4ThreeVector(std::sin(angle)*std::cos(azimuth),
                          std::sin(angle)*std::sin(azimuth),
                          std::cos(angle));
}

// Every detector of the current run. Never empty: sim.cc fills it from the
// detector table file, or from the single-detector argv arguments when no
// table is given.
extern std::vector<DetectorSpec> gDetectors;

// Geometry summary recorded in the simulationInfo ntuple (run.cc), in cm; one
// entry per detector, filled by MyDetectorConstruction::Construct() from the
// geometry it actually builds.
extern std::vector<G4double> detDiameterCm;
extern std::vector<G4double> detHalfLengthZ;
extern std::vector<G4double> detDistance;   // source to crystal centre

// ===================== Run and source =================================
extern G4int noOfEvents_int;
extern G4double particleEnergy;
extern G4String particleName;
extern G4String rad_source_string;
extern G4String plastic_cover_status_string;
extern G4double plastic_cover_dia_double;
extern G4double plastic_cover_thickness_double;
extern G4String wall_disc_status_string;
extern G4String wall_material_string;
extern G4double wall_thickness_double;
extern G4double wall_radius_double;
extern G4double wall_distance_double;  // source to wall disc centre
extern G4String target_ladder_status_string;
extern G4String target_ladder_material_string;
extern G4double target_ladder_side_double;
extern G4double target_ladder_hole_dia_double;
extern G4double target_ladder_thickness_double;

// Wooden support table: a single slab under the whole setup, fixed in the lab
// frame like the pieces above. Its three dimensions are along the lab axes -
// length along the beam (z), breadth across it (x), height its own vertical
// thickness (y) - and table_position is the centre of the slab, measured from
// the source at the origin (so its y is normally negative).
extern G4String table_status_string;
extern G4double table_length_double;
extern G4double table_breadth_double;
extern G4double table_height_double;
extern G4ThreeVector table_position;

// Where the source itself sits, in the lab frame - the point GPS actually
// emits primaries from (see the GPS block in sim.cc's main()). Defaults to
// the origin (0,0,0), which is what every run before this existed used.
// Independent of every other placement in this file: a detector's own
// sourceDis (DetectorSpec) is still measured from the origin, not from here,
// so moving the source does not move the detectors, the chamber wall, the
// target ladder or the wooden table. The plastic cover is the one exception -
// it belongs to the source and is placed at source_position, so it moves
// with it (see construction.cc).
extern G4ThreeVector source_position;
#endif
