//
// ********************************************************************
// * License and Disclaimer                                           *
// *                                                                  *
// * The  Geant4 software  is  copyright of the Copyright Holders  of *
// * the Geant4 Collaboration.  It is provided  under  the terms  and *
// * conditions of the Geant4 Software License,  included in the file *
// * LICENSE and available at  http://cern.ch/geant4/license .  These *
// * include a list of copyright holders.                             *
// *                                                                  *
// * Neither the authors of this software system, nor their employing *
// * institutes,nor the agencies providing financial support for this *
// * work  make  any representation or  warranty, express or implied, *
// * regarding  this  software system or assume any liability for its *
// * use.  Please see the license in the file  LICENSE  and URL above *
// * for the full disclaimer and the limitation of liability.         *
// *                                                                  *
// * This  code  implementation is the result of  the  scientific and *
// * technical work of the GEANT4 collaboration.                      *
// * By using,  copying,  modifying or  distributing the software (or *
// * any work based  on the software)  you  agree  to acknowledge its *
// * use  in  resulting  scientific  publications,  and indicate your *
// * acceptance of all terms of the Geant4 Software license.          *
// ********************************************************************
//

#include "Shielding.hh"
#include "G4RunManager.hh"
#include "G4MTRunManager.hh"
#include "G4UImanager.hh"
#include "G4VisManager.hh"
#include "G4VisExecutive.hh"
#include "G4UIExecutive.hh"
#include "QGSP_BERT.hh"
#include "G4ParticleHPManager.hh"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <random>
#include <chrono>
#include "Randomize.hh"

#include "construction.hh"
#include "physics.hh"
#include "action.hh"
#include "vGlobalVariables.hh"
//Global variables
G4int noOfEvents_int;
G4String noOfEvents_string;
G4String visualisation_flag;
G4double particleEnergy;
G4String solid_volume;
G4String no_of_threads_string;
G4String rad_source_string;
G4String rad_source_data_string;
G4double particle_energy_double;
G4String plastic_cover_status_string;
G4String show_axes_status_string;
G4String det_vis_style_string;
G4String al_vis_style_string;
G4String plastic_vis_style_string;

// Every detector of this run; see DetectorSpec in vGlobalVariables.hh. Filled
// either from the detector table file (argv[34]) or, when there is none, from
// the single-detector arguments argv 6..14 and 32 - see load_detector_table()
// and the fallback right after it.
std::vector<DetectorSpec> gDetectors;
G4double plastic_cover_dia_double;
G4double plastic_cover_thickness_double;
G4String wall_disc_status_string;
G4String wall_material_string;
G4double wall_thickness_double;
G4double wall_radius_double;
G4double wall_distance_double;
G4String target_ladder_status_string;
G4String target_ladder_material_string;
G4double target_ladder_side_double;
G4double target_ladder_hole_dia_double;
G4double target_ladder_thickness_double;
G4String table_status_string;
G4double table_length_double;
G4double table_breadth_double;
G4double table_height_double;
G4ThreeVector table_position;
G4ThreeVector source_position; // see the comment in vGlobalVariables.hh

// "emit_4pi" (the default) or "emit_2pi": see the GPS block near the bottom of
// main(). 2pi throws every primary into the hemisphere aimed at the detectors,
// which halves the events needed for the same statistics - at the cost of the
// spectrum no longer being "per decay" (the GUI's export divides by the
// emitted fraction to compensate, see export_spec_button_clicked.h).
G4String emission_mode_string;

// Reads the detector table written by the GUI (build_sim_exe_command.h) into
// gDetectors. One detector per line, blank lines and '#' comments skipped:
//
//   shape material innerR outerR length distance angle alCover alThick alGap
//       [azimuth [roll [frontThick [curvedMat [frontMat]]]]]
//
// with the same units the single-detector command line has always used:
// innerR/outerR/length in INCHES, distance in CM, alThick/alGap in MM, angles
// in DEGREES, alCover as 0/1. Values are converted to Geant4 internal units
// here, so nothing downstream has to know about inches again.
//
// The trailing azimuth and roll are optional and default to 0 - the zx plane,
// where every detector was before there was an azimuth, and the frame the two
// aiming angles give on their own - so a table written by an older version, or
// by hand, still reads. They are read in that order, so a ten- or eleven-field
// line is the same geometry it always was.
//
// So are the three after them, which split the casing into its two pieces:
// alThick is the CURVED cover's thickness, frontThick the front disc's, and
// curvedMat/frontMat are "Al" or "Pb" each. A line that stops at roll gets one
// aluminium casing of thickness alThick throughout - what a twelve-field line
// has always meant.
//
// Returns false (leaving gDetectors untouched) if the file cannot be read or
// holds no usable line, so main() can fall back to the single-detector
// arguments.
static G4bool load_detector_table(const G4String& path)
{
    std::ifstream in(path.c_str());
    if (!in.is_open())
    {
        G4cout << "\033[31m" << "WARNING: cannot open detector table '" << path
               << "' - falling back to the single-detector arguments." << "\033[0m" << G4endl;
        return false;
    }

    std::vector<DetectorSpec> parsed;
    std::string line;
    G4int line_no = 0;
    while (std::getline(in, line))
    {
        ++line_no;
        // Trim, then skip blanks and comments.
        const size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos || line[first] == '#') continue;

        std::istringstream fields(line);
        DetectorSpec d;
        std::string shape, material;
        double innerR = 0., outerR = 0., length = 0., distance = 0., angle = 0.;
        int alCover = 0;
        double alThick = 0., alGap = 0.;

        if (!(fields >> shape >> material >> innerR >> outerR >> length
                     >> distance >> angle >> alCover >> alThick >> alGap))
        {
            G4cout << "\033[31m" << "WARNING: detector table '" << path << "' line " << line_no
                   << " has fewer than the 10 required fields - skipping it." << "\033[0m" << G4endl;
            continue;
        }

        // Optional 11th and 12th fields; absent means the zx plane and no roll,
        // as before.
        double azimuth = 0.;
        if (!(fields >> azimuth)) azimuth = 0.;
        double roll = 0.;
        if (!(fields >> roll)) roll = 0.;

        // Optional 13th to 15th fields: the front disc's own thickness and the
        // two pieces' materials. A line that stops before them is one
        // aluminium casing of thickness alThick throughout - the only casing
        // there was when a twelve-field line was the whole layout.
        double frontThick = alThick;
        if (!(fields >> frontThick)) frontThick = alThick;
        std::string curvedMat, frontMat;
        if (!(fields >> curvedMat)) curvedMat = "Al";
        if (!(fields >> frontMat))  frontMat  = "Al";

        d.shape        = shape;
        d.material     = material;
        d.innerRadius  = innerR*cm*2.54;   // inches
        d.outerRadius  = outerR*cm*2.54;
        d.length       = length*cm*2.54;
        d.sourceDis    = distance*cm;
        d.angle        = angle*deg;
        d.azimuth      = azimuth*deg;
        d.roll         = roll*deg;
        d.alCover      = (alCover != 0);
        d.alCurvedThickness = alThick*mm;
        d.alFrontThickness  = frontThick*mm;
        d.alCurvedMaterial  = curvedMat;
        d.alFrontMaterial   = frontMat;
        d.alGap        = alGap*mm;
        parsed.push_back(d);
    }

    if (parsed.empty())
    {
        G4cout << "\033[31m" << "WARNING: detector table '" << path
               << "' holds no detector - falling back to the single-detector arguments."
               << "\033[0m" << G4endl;
        return false;
    }

    gDetectors = parsed;
    G4cout << "Read " << gDetectors.size() << " detector(s) from " << path << G4endl;
    return true;
}


// Unit vector from the source towards detector i - shares
// DetectorDirectionFromAngles() (vGlobalVariables.hh) with
// MyDetectorConstruction::DetectorRotation()'s local +z, since the emission
// block below runs before any geometry object is to hand and needs its own
// call site for the same formula.
static G4ThreeVector DetectorDirection(size_t i)
{
    return DetectorDirectionFromAngles(gDetectors[i].angle, gDetectors[i].azimuth);
}

// The axis of a half-space containing every detector, if one exists.
//
// The mean of the detector directions is the natural candidate: it is the
// direction that maximises the total of the cosines to them, so if any
// hemisphere holds them all, this one does. It is then verified against every
// detector rather than assumed, and rejected if any of them falls outside -
// which is exactly what happens with detectors deliberately placed on opposite
// sides of the source.
//
// With a single detector this returns its own direction; with several in the
// old zx plane on the +x side it returns something close to +x, so the
// familiar setups are unaffected in spirit and unchanged in the one-detector
// case that matters most.
static G4bool emission_hemisphere_axis(G4ThreeVector& axis)
{
    if (gDetectors.empty()) return false;

    G4ThreeVector sum(0., 0., 0.);
    for (size_t i = 0; i < gDetectors.size(); ++i) sum += DetectorDirection(i);

    // Directions cancelling out (two detectors exactly opposite) leave nothing
    // to point at, which is itself the answer: no hemisphere holds both.
    if (sum.mag() < 1e-9) return false;

    axis = sum.unit();

    // Strictly inside, not merely on the boundary: a detector at exactly 90 deg
    // to the axis sees half the flux it should, which is a wrong efficiency
    // rather than a slow run. The margin is small enough to accept the ordinary
    // all-on-one-side layouts and large enough to reject a genuine straddle.
    for (size_t i = 0; i < gDetectors.size(); ++i)
        if (DetectorDirection(i).dot(axis) <= 1e-6) return false;

    return true;
}

int main(int argc, char** argv) //number of arguments including ./sim, argument array
{    
    
    //    ./sim vis    1    10000 shape LaBr3
    //argv  0    1     2     3     4      5
    // Argument list (built by build_sim_exe_command.h in the GUI):
    //  1 vis mode          2 threads            3 events
    //  4 source type       5 source data        6 det shape
    //  7 det inner radius  8 det outer radius   9 source-to-det-centre distance
    // 10 det length       11 al cover on/off   12 al thickness
    // 13 al gap           14 det material      15 plastic cover on/off
    // 16 axes on/off      17 det vis style     18 al vis style
    // 19 plastic style    20 plastic diameter  21 plastic thickness
    // 22 wall on/off      23 wall material     24 wall thickness
    // 25 wall radius      26 wall distance from source
    // 27 ladder on/off    28 ladder material   29 ladder side
    // 30 ladder hole dia  31 ladder thickness
    // 32 detector angle from the beam (+z) axis, in degrees (90 = on +x)
    // 33 emission solid angle: emit_4pi (all directions) or emit_2pi
    //    (forward hemisphere, centred on the detector direction)
    // 34 detector table file (optional). Describes EVERY detector of the run,
    //    one per line, and when present it supersedes arguments 6-14 and 32,
    //    which can only describe one - see load_detector_table(). Without it
    //    the executable behaves exactly as it always did, so older command
    //    lines and hand-written scripts keep working.
    // 35 wooden support table: table_ON or table_OFF
    // 36 table length, along the beam (z), in mm
    // 37 table breadth, across the beam (x), in mm
    // 38 table height - the slab's own thickness, vertical (y) - in mm
    // 39-41 centre of the slab (x, y, z) from the source, in mm; y is
    //    normally negative, the table being below the setup
    // 42-44 source position (x, y, z) in mm
    // 45 random seed (optional): absent or 0 = a fresh seed every run

        visualisation_flag = argv[1];  // vis for visualisation no_vis for no visualisation
      no_of_threads_string = argv[2];
         noOfEvents_string = argv[3];  //convert string to integer
            noOfEvents_int = stoi(noOfEvents_string);  //convert string to integer
         rad_source_string = argv[4];
    rad_source_data_string = argv[5];
    // Arguments 6-14 and 32 describe a single detector; they are only used
    // when no detector table is given (see the bottom of this block).
    G4String det_shape                 = argv[6];
    G4String det_inner_radius_string   = argv[7];
    G4String det_outer_radius_string   = argv[8];
    G4String det_source_dis_string     = argv[9];
    G4String det_length_string         = argv[10];
    G4String al_cover_status_string    = argv[11];
    G4String front_al_thickness_string = argv[12];
    G4String front_al_gap_string       = argv[13];
    G4String detector_material         = argv[14];
plastic_cover_status_string = argv[15];
    // Optional arguments; defaults keep the executable usable with older
    // command lines: axes shown, all volumes drawn solid.
    show_axes_status_string  = (argc > 16) ? argv[16] : "axes_on";
    det_vis_style_string     = (argc > 17) ? argv[17] : "solid"; // solid/wireframe
    al_vis_style_string      = (argc > 18) ? argv[18] : "solid";
    plastic_vis_style_string = (argc > 19) ? argv[19] : "solid";
    // Plastic disc around the source, entered in mm; defaults match the
    // previously hardcoded 30 mm diameter / 4 mm thickness.
    plastic_cover_dia_double       = ((argc > 20) ? std::stod(argv[20]) : 30.0)*mm;
    plastic_cover_thickness_double = ((argc > 21) ? std::stod(argv[21]) : 4.0)*mm;
    if (plastic_cover_dia_double       <= 0.) plastic_cover_dia_double       = 30.0*mm;
    if (plastic_cover_thickness_double <= 0.) plastic_cover_thickness_double = 4.0*mm;

    // Reaction-chamber wall: optional steel/Al discs between source and
    // detector. Thickness/radius entered in mm; defaults are 5 mm / 5 cm.
    wall_disc_status_string = (argc > 22) ? argv[22] : "wall_disc_OFF";
    wall_material_string    = (argc > 23) ? argv[23] : "steel";
    wall_thickness_double   = ((argc > 24) ? std::stod(argv[24]) : 5.0)*mm;
    wall_radius_double      = ((argc > 25) ? std::stod(argv[25]) : 50.0)*mm;
    if (wall_thickness_double <= 0.) wall_thickness_double = 5.0*mm;
    if (wall_radius_double    <= 0.) wall_radius_double    = 50.0*mm;
    // Distance of the wall from the SOURCE, entered in cm (same convention as
    // det_source_dis_string). A non-positive/absent value (older command
    // lines) falls back to the source/detector midpoint, computed below once
    // det_source_dis_double is known. The wall face is always parallel to the
    // detector face, so there is no tilt parameter.
    G4double wall_distance_arg_double = (argc > 26) ? std::stod(argv[26]) : -1.0;

    // Target ladder: a square plate with a central hole, placed at the
    // source position (see construction.cc). Material + dimensions in mm;
    // defaults are 25 mm side / 20 mm hole diameter / 2 mm thickness.
    target_ladder_status_string   = (argc > 27) ? argv[27] : "target_ladder_OFF";
    target_ladder_material_string = (argc > 28) ? argv[28] : "Ta";
    target_ladder_side_double      = ((argc > 29) ? std::stod(argv[29]) : 25.0)*mm;
    target_ladder_hole_dia_double  = ((argc > 30) ? std::stod(argv[30]) : 20.0)*mm;
    target_ladder_thickness_double = ((argc > 31) ? std::stod(argv[31]) : 2.0)*mm;

    // Detector angle from the beam (+z) axis, in degrees, in the zx plane:
    // 90 (the default, and what older command lines without this argument
    // produce) puts the detector on +x facing the chamber wall, 0 puts it
    // downstream along the beam itself, 135 at a backward angle.
    G4double det_angle_double = ((argc > 32) ? std::stod(argv[32]) : 90.0)*deg;

    // Emission solid angle; older command lines without this argument keep the
    // full-4pi behaviour they always had.
    emission_mode_string = (argc > 33) ? argv[33] : "emit_4pi";
    if (emission_mode_string != "emit_2pi") emission_mode_string = "emit_4pi";

    // Wooden support table: the bench the whole setup stands on, as one solid
    // slab (see construction.cc). Dimensions and the position of its centre
    // are all entered in mm; defaults are a 100 x 60 cm top 5 cm thick,
    // centred 30 cm below the source. These come after the detector table's
    // path rather than before it so that a command line written before the
    // table existed still parses unchanged.
    table_status_string  = (argc > 35) ? argv[35] : "table_OFF";
    table_length_double  = ((argc > 36) ? std::stod(argv[36]) : 1000.0)*mm;
    table_breadth_double = ((argc > 37) ? std::stod(argv[37]) : 600.0)*mm;
    table_height_double  = ((argc > 38) ? std::stod(argv[38]) : 50.0)*mm;
    if (table_length_double  <= 0.) table_length_double  = 1000.0*mm;
    if (table_breadth_double <= 0.) table_breadth_double = 600.0*mm;
    if (table_height_double  <= 0.) table_height_double  = 50.0*mm;
    // No positive-value fallback on the position: it is measured from the
    // source, so 0 is a perfectly good coordinate and the y is meant to be
    // negative. Only a command line that omits the arguments entirely gets
    // the default, which is why these read argc rather than the value.
    table_position = G4ThreeVector(((argc > 39) ? std::stod(argv[39]) : 0.0)*mm,
                                   ((argc > 40) ? std::stod(argv[40]) : -300.0)*mm,
                                   ((argc > 41) ? std::stod(argv[41]) : 0.0)*mm);

    // Source position: the point GPS actually emits from (see the GPS block
    // below), entered in mm. No positive-value fallback here either, for the
    // same reason as the table's position above - 0 is a perfectly good
    // coordinate, and only a command line that omits the arguments entirely
    // (older than this control) gets the default, the origin every run used
    // before it existed.
    source_position = G4ThreeVector(((argc > 42) ? std::stod(argv[42]) : 0.0)*mm,
                                    ((argc > 43) ? std::stod(argv[43]) : 0.0)*mm,
                                    ((argc > 44) ? std::stod(argv[44]) : 0.0)*mm);

    if (target_ladder_side_double      <= 0.) target_ladder_side_double      = 25.0*mm;
    if (target_ladder_hole_dia_double  <= 0.) target_ladder_hole_dia_double  = 20.0*mm;
    if (target_ladder_thickness_double <= 0.) target_ladder_thickness_double = 2.0*mm;

     //convert string to number
       G4cout << " string to number " << G4endl;

    // The detectors of this run. A table file (argument 34) describes all of
    // them; without one, arguments 6-14 and 32 describe the single detector
    // this executable used to be limited to, which is what keeps older command
    // lines working unchanged.
    if (!(argc > 34 && load_detector_table(argv[34])))
    {
        DetectorSpec d;
        d.shape       = det_shape;
        d.material    = detector_material;
        d.innerRadius = std::stod(det_inner_radius_string)*cm*2.54 ; // entered in inches
        d.outerRadius = std::stod(det_outer_radius_string)*cm*2.54 ;
        d.length      = std::stod(det_length_string)*cm*2.54 ;
        d.sourceDis   = std::stod(det_source_dis_string)*cm ;
        d.angle       = det_angle_double;
        d.azimuth     = 0.; // the zx plane - a command line has no azimuth argument
        d.roll        = 0.; // nor a roll
        d.alCover     = (al_cover_status_string == "al_cover_ON");
        // One thickness, in aluminium, for both pieces of the casing: the
        // command line describes the casing as it was before the curved cover
        // and the front disc could differ, and a detector table is what
        // carries the two apart (see load_detector_table()).
        d.alCurvedThickness = std::stod(front_al_thickness_string)*mm ; // mm means number is already in mm, so no conversion mm=1
        d.alFrontThickness  = d.alCurvedThickness;
        d.alCurvedMaterial  = "Al";
        d.alFrontMaterial   = "Al";
        d.alGap       = std::stod(front_al_gap_string)*mm ;
        gDetectors.assign(1, d);
        G4cout << "No detector table given - built one detector from the command line" << G4endl;
    }

    // Measured from the source; the fallback is still the midpoint between the
    // source and the FIRST detector.
           wall_distance_double = (wall_distance_arg_double > 0.0) ? wall_distance_arg_double*cm : 0.5*gDetectors[0].sourceDis;




    G4UIExecutive* ui = 0;

    #ifdef G4MULTITHREADED
      G4MTRunManager* runManager = new G4MTRunManager;
    #else
      G4RunManager* runManager = new G4RunManager;
    #endif
    
    runManager->SetVerboseLevel(0);

    // Random seed. Without this Geant4 starts its engine from the same built-in
    // seed every time, so two runs with identical settings produce identical
    // events. Argument 45 (optional) fixes the seed to reproduce a run; absent
    // or 0 means a fresh seed from the OS entropy source mixed with the clock.
    // In MT mode the master engine seeded here generates every worker's
    // per-event seeds, so seeding it once covers all threads.
    {
        long seed = (argc > 45) ? std::stol(argv[45]) : 0L;
        if (seed <= 0)
        {
            std::random_device rd;
            const unsigned long long t = static_cast<unsigned long long>(
                std::chrono::high_resolution_clock::now().time_since_epoch().count());
            seed = static_cast<long>(((static_cast<unsigned long long>(rd()) << 1) ^ t) & 0x7FFFFFFFUL);
            if (seed == 0) seed = 1;
        }
        G4Random::setTheSeed(seed);
        G4cout << "Random seed: " << seed
               << " (pass it as argument 45 to reproduce this run)" << G4endl;
    }

    runManager->SetUserInitialization(new MyDetectorConstruction());
    runManager->SetUserInitialization(new MyPhysicsList());
   
   //  runManager->SetUserInitialization(new Shielding());

    runManager->SetUserInitialization(new MyActionInitialization());
  
   // G4ParticleHPManager::GetInstance()->SetUseOnlyPhotoEvaporation(true);
   
    G4VisManager *visManager = new G4VisExecutive();
    visManager->Initialize(); // to show the actual visualisation graphics
    
    G4UImanager *UImanager = G4UImanager::GetUIpointer(); //to apply commands   
    //universal commands
        
    #ifdef G4MULTITHREADED
        G4String set_no_of_threads_command = "/run/numberOfThreads ";
        UImanager->ApplyCommand(set_no_of_threads_command+no_of_threads_string);
      //  UImanager->ApplyCommand("/run/numberOfThreads 1");//before initialisation
    #endif

        UImanager->ApplyCommand("/run/setCut 0.1 mm");

        
    if (visualisation_flag == "vis_mode_on")
    {   
        G4cout << "Import started:1" << G4endl;
        ui = new G4UIExecutive(argc, argv);//for extra UI with visualisation graphics
        //UImanager->ApplyCommand("/control/execute vis.mac");
        UImanager->ApplyCommand("/run/initialize");
        G4cout << "Import started:2" << G4endl;

        UImanager->ApplyCommand("/vis/open OGL");
        G4cout << "Import started:3" << G4endl;

        UImanager->ApplyCommand("/vis/viewer/set/viewpointVector 1 1 1");
        UImanager->ApplyCommand("/vis/drawVolume");
        UImanager->ApplyCommand("/vis/viewer/set/autoRefresh true");
        UImanager->ApplyCommand("/vis/modeling/trajectories/create/drawByCharge");
        UImanager->ApplyCommand("/vis/scene/endOfEventAction accumulate");
        UImanager->ApplyCommand("/vis/scene/add/trajectories smooth");
        if (show_axes_status_string == "axes_on")
        {
            // Size the axes and scale bar to the largest geometry dimension
            // so they double as a ruler for verifying the detector setup.
            // The axes are drawn at the origin, which is now the source.
            G4double axes_length = 0.;
            for (const DetectorSpec& d : gDetectors)
                axes_length = std::max(axes_length,
                                       std::max(d.outerRadius, std::max(d.length, d.sourceDis)));
            if (axes_length <= 0.) axes_length = 10*cm;
            G4String axes_length_str = to_string(axes_length/cm) + " cm";
            UImanager->ApplyCommand("/vis/scene/add/scale " + axes_length_str);
            UImanager->ApplyCommand("/vis/scene/add/axes 0 0 0 " + axes_length_str);
        }
        //UImanager->ApplyCommand("/vis/viewer/set/style surface");//sets globally for all volumes
        UImanager->ApplyCommand("/vis/geometry/set/forceWireframe logicWorld 1");//world is always wireframe

        // Per-volume solid/wireframe style chosen in the GUI.
        G4String det_style_cmd     = (det_vis_style_string     == "wireframe") ? "/vis/geometry/set/forceWireframe " : "/vis/geometry/set/forceSolid ";
        G4String al_style_cmd      = (al_vis_style_string      == "wireframe") ? "/vis/geometry/set/forceWireframe " : "/vis/geometry/set/forceSolid ";
        G4String plastic_style_cmd = (plastic_vis_style_string == "wireframe") ? "/vis/geometry/set/forceWireframe " : "/vis/geometry/set/forceSolid ";
        // Every detector-side volume carries its detector's number
        // (DetectorVolumeName), so the style and colour commands are issued
        // once per detector. Only the shape a given detector actually has
        // exists as a volume; a command naming one of the others is a
        // harmless no-op, which is why all of them are still sent.
        //
        // Each detector gets its own colour from the cycle below rather than
        // the red every crystal used to be - with several of them on screen
        // the point is telling one from another. Detector 1 stays red, so a
        // single-detector picture looks exactly as it did.
        const char* det_colours[6] = {"1 0 0",  // red
                                      "0 0 1",  // blue
                                      "0 1 0",  // green
                                      "1 0 1",  // magenta
                                      "0 1 1",  // cyan
                                      "1 0.5 0"};// orange
        // The polygonal prisms (hexagon, pentagon) share one volume base name
        // and the tapers another - the number of sides is a parameter of the
        // solid, not a different volume.
        const char* det_shape_bases[5] = {"cylinder_det_logic", "box_det_logic",
                                          "sphere_det_logic", "polygon_det_logic",
                                          "taper_det_logic"};
        for (size_t i = 0; i < gDetectors.size(); ++i)
        {
            const G4String colour = det_colours[i % 6];
            for (const char* base : det_shape_bases)
            {
                const G4String name = MyDetectorConstruction::DetectorVolumeName(base, i);
                UImanager->ApplyCommand(det_style_cmd + name + " 1");
                UImanager->ApplyCommand("/vis/geometry/set/colour " + name + " 0 " + colour);// 0 R G B
            }
            for (const char* base : {"front_logicAl", "inner_logicAl", "outer_logicAl"})
                UImanager->ApplyCommand(al_style_cmd + MyDetectorConstruction::DetectorVolumeName(base, i) + " 1");
        }
        UImanager->ApplyCommand(plastic_style_cmd + "plastic_cover_logic 1");
        UImanager->ApplyCommand("/vis/geometry/set/forceSolid front_logic_neutron_container 1");
        // Both chamber walls share one logical volume, so this covers the pair.
        UImanager->ApplyCommand("/vis/geometry/set/forceSolid wall_disc_logic 1");
        UImanager->ApplyCommand("/vis/geometry/set/forceSolid target_ladder_logic 1");
        // Solid, like every other source-side piece, and brown so it reads as
        // wood next to the coloured crystals. It is the largest volume in the
        // scene, so from below it hides what stands on it - rotate the view
        // above the table top, or set /vis/geometry/set/forceWireframe
        // table_logic 1 by hand, to see through it.
        UImanager->ApplyCommand("/vis/geometry/set/forceSolid table_logic 1");
        UImanager->ApplyCommand("/vis/geometry/set/colour table_logic 0 0.55 0.35 0.15");
        UImanager->ApplyCommand("/vis/viewer/zoom 5");
        UImanager->ApplyCommand("/vis/scene/add/eventID");        
    }
    else if(visualisation_flag == "vis_mode_off")
    {
        UImanager->ApplyCommand("/run/initialize");
    }

    if(rad_source_string=="rad_nuclei")
    {   G4cout << " rad_nuclei selected " << G4endl;
        UImanager->ApplyCommand("/gps/particle ion");
        UImanager->ApplyCommand("/process/had/rdm/thresholdForVeryLongDecayTime 10000000 year");
        if(rad_source_data_string == "Cs137") { UImanager->ApplyCommand("/gps/ion 55 137");}// #for Cs137 662
        if(rad_source_data_string == "Co60")  { UImanager->ApplyCommand("/gps/ion 27 60");}// #for Co60 1173 1332 2505
        if(rad_source_data_string == "Na22")  { UImanager->ApplyCommand("/gps/ion 11 22");}// #for Na22 511 1274 1785
        if(rad_source_data_string == "Na24")  { UImanager->ApplyCommand("/gps/ion 11 24");}// #for Na24 511 1274 1785
        if(rad_source_data_string == "Ba133") { UImanager->ApplyCommand("/gps/ion 56 133");}// 
        if(rad_source_data_string == "Sc44")  { UImanager->ApplyCommand("/gps/ion 21 44");}// 
        if(rad_source_data_string == "Sc46")  { UImanager->ApplyCommand("/gps/ion 21 46");}// 
        if(rad_source_data_string == "O14")   { UImanager->ApplyCommand("/gps/ion 8 14");}// 
        if(rad_source_data_string == "Nb94")  { UImanager->ApplyCommand("/gps/ion 41 94");}//
        if(rad_source_data_string == "Y88")   { UImanager->ApplyCommand("/gps/ion 39 88");}// #for Y88 898 1836
        if(rad_source_data_string == "Cl38")  { UImanager->ApplyCommand("/gps/ion 17 38");}// #for Cl38 1643 2167
        if(rad_source_data_string == "Cs134") { UImanager->ApplyCommand("/gps/ion 55 134");}// #for Cs134 605 796
        if(rad_source_data_string == "Sb124") { UImanager->ApplyCommand("/gps/ion 51 124");}// #for Sb124 603 1691
        if(rad_source_data_string == "Hf181") { UImanager->ApplyCommand("/gps/ion 72 181");}// #for Hf181 482
        UImanager->ApplyCommand("/gps/energy 0 keV");// #kinetic energy of ion
    }    
    else if(rad_source_string=="rad_gamma")    
    {   G4cout << " rad_gamma selected " << G4endl;
        UImanager->ApplyCommand("/gps/particle gamma");
        particle_energy_double = std::stod(rad_source_data_string);
        G4String particle_energy_command = "/gps/energy " + to_string(particle_energy_double) + " keV";
        UImanager->ApplyCommand(particle_energy_command); 
    }
    else if(rad_source_string=="rad_proton")    
    {   G4cout << " rad_proton selected " << G4endl;
        UImanager->ApplyCommand("/gps/particle proton");
        particle_energy_double = std::stod(rad_source_data_string);
        G4String particle_energy_command = "/gps/energy " + to_string(particle_energy_double) + " keV";
        UImanager->ApplyCommand(particle_energy_command); 
    }
    else if(rad_source_string=="rad_neutron")    
    {   G4cout << " rad_neutron selected " << G4endl;
        UImanager->ApplyCommand("/gps/particle neutron");
        particle_energy_double = std::stod(rad_source_data_string);
        G4String particle_energy_command = "/gps/energy " + to_string(particle_energy_double) + " keV";
        UImanager->ApplyCommand(particle_energy_command); 
      
       // UImanager->ApplyCommand("/gps/ene/type Arb");
      //  UImanager->ApplyCommand("/gps/ene/diffspec true");
      //  UImanager->ApplyCommand("/gps/hist/type arb");
      //  UImanager->ApplyCommand("/gps/hist/file /mnt/d/root_scripts/root_gui/geant4_gui_v7/src/ambe-1995-marsh.ascii");
       // UImanager->ApplyCommand("/gps/hist/inter Lin");
    
    }
    
        UImanager->ApplyCommand("/gps/pos/type Point");
        // The world's origin is still where every OTHER placement in
        // construction.cc is measured from (a detector's own sourceDis,
        // the chamber wall, the target ladder, the wooden table), so moving
        // the source alone does not move any of them - only where the
        // primaries themselves come from. source_position defaults to
        // (0,0,0), i.e. the origin every run used before this control
        // existed.
        {
            std::ostringstream pos_cmd;
            pos_cmd << "/gps/pos/centre " << std::fixed << std::setprecision(6)
                     << source_position.x()/mm << " " << source_position.y()/mm << " "
                     << source_position.z()/mm << " mm";
            UImanager->ApplyCommand(pos_cmd.str().c_str());
        }
        UImanager->ApplyCommand("/gps/ang/type iso");

        // Half-sphere emission. The detector covers a small solid angle on one
        // side of the source, so in the default 4pi mode most primaries are
        // thrown away from it and cost tracking time for nothing. Restricting
        // the isotropic distribution to one half-space leaves the physics of
        // the accepted directions untouched (it is the same isotropic
        // distribution, just sampled over half the sphere) and doubles the
        // useful statistics per event.
        //
        // The half-space is AIMED at the detectors: its axis is the direction
        // that best covers all of them (see emission_hemisphere_axis() above).
        // With every detector in the zx plane on the +x side - the only setups
        // there used to be - that axis comes out as +x and the emission is
        // exactly what it always was. Once a detector can sit on the far side
        // of the source or out of the plane, a hemisphere nailed to one axis would
        // simply not contain it, and the run would report an efficiency near
        // zero for a detector that is physically fine; so the axis follows the
        // detectors instead, and 2pi is refused outright when no hemisphere
        // holds them all.
        //
        // Runs stay comparable across this: the distribution inside the
        // hemisphere is the same isotropic one whichever way it points, and
        // the exported efficiencies are divided by the emitted fraction (0.5)
        // either way. What differs between two differently-aimed runs is only
        // which material behind the source can backscatter into a detector,
        // which 2pi mode already gives up on.
        //
        // GPS angular convention (G4SPSAngDistribution::GenerateIsotropicFlux):
        // theta is measured from the NEGATIVE z' axis, i.e. theta = 0 emits
        // along -z', where z' = rot1 x rot2. So aiming the theta = 0..90 cap at
        // a direction d needs z' = -d, i.e. rot1 x rot2 = -d.
        //
        // A radioactive-nuclei source is the one case this cannot help: GPS
        // aims the ION, which is generated at rest (0 keV, see above) and
        // decays on the spot, and the decay gammas are emitted isotropically
        // by the radioactive-decay process itself - out of GPS's reach. The
        // GUI greys the option out for that source; this guard covers a
        // hand-written command line.
        if (emission_mode_string == "emit_2pi" && rad_source_string == "rad_nuclei")
        {
            G4cout << "\033[33m" << "WARNING: 2pi emission requested but the source is a "
                   << "radioactive nucleus, whose decay gammas GPS cannot aim - "
                   << "falling back to 4pi." << "\033[0m" << G4endl;
            emission_mode_string = "emit_4pi";
        }

        if (emission_mode_string == "emit_2pi")
        {
            G4ThreeVector emit_axis;
            if (!emission_hemisphere_axis(emit_axis))
            {
                // No half-space holds every detector - the usual reason being
                // detectors deliberately placed on opposite sides of the
                // source. There is no 2pi choice that would not starve one of
                // them, and a wrong efficiency is worse than a slower run.
                G4cout << "\033[31m"
                       << "WARNING: the detectors are spread over more than a hemisphere, "
                       << "so no 2pi emission direction reaches all of them - falling back "
                       << "to 4pi. Untick 'Emit into 2pi only' to silence this."
                       << "\033[0m" << G4endl;
                emission_mode_string = "emit_4pi";
            }
            else
            {
                // Need rot1 x rot2 = -emit_axis (see the convention above).
                // Build any orthonormal pair around it: rot1 perpendicular to
                // the axis, rot2 = axis x rot1, which gives
                // rot1 x rot2 = rot1 x (axis x rot1) = axis - so use -axis as
                // the "axis" in that construction.
                const G4ThreeVector minus_axis = -emit_axis;
                G4ThreeVector rot1 = minus_axis.orthogonal().unit();
                G4ThreeVector rot2 = minus_axis.cross(rot1).unit();

                auto vec_cmd = [](const char* name, const G4ThreeVector& v) {
                    return G4String(name) + " " + std::to_string(v.x()) + " "
                                                + std::to_string(v.y()) + " "
                                                + std::to_string(v.z());
                };
                UImanager->ApplyCommand(vec_cmd("/gps/ang/rot1", rot1));
                UImanager->ApplyCommand(vec_cmd("/gps/ang/rot2", rot2));
                UImanager->ApplyCommand("/gps/ang/mintheta 0 deg");
                UImanager->ApplyCommand("/gps/ang/maxtheta 90 deg");
                G4cout << "Emission restricted to 2pi about " << emit_axis
                       << " - the half-space containing every detector" << G4endl;

                // A detector whose crystal straddles the boundary still loses
                // part of its flux even though its centre is inside, so report
                // how much margin each one has.
                for (size_t i = 0; i < gDetectors.size(); ++i)
                {
                    const G4double cos_to_axis = DetectorDirection(i).dot(emit_axis);
                    if (cos_to_axis < 0.05)
                        G4cout << "\033[33m"
                               << "WARNING: detector " << (i+1) << " sits "
                               << std::acos(std::max(-1., std::min(1., cos_to_axis)))/deg
                               << " deg from the emission axis, i.e. right on the edge of the "
                               << "2pi half-space - part of its face sees no primaries and its "
                               << "efficiencies will be low. Use 4pi for this layout."
                               << "\033[0m" << G4endl;
                }
            }
        }

        if (emission_mode_string != "emit_2pi")
        {
            G4cout << "Emission over the full 4pi" << G4endl;
        }
       // UImanager->ApplyCommand("/tracking/verbose 1");
       // UImanager->ApplyCommand("/process/verbose 1");
        
        if(noOfEvents_int > 50)
        {
        G4double print_prog_no_double = noOfEvents_int/50.0;
        int print_prog_no_int = std::round(print_prog_no_double); // Rounds to the nearest integer
        G4String print_prog_no_string = to_string(print_prog_no_int);
        G4String print_prog_no_command = "/run/printProgress ";
        //UImanager->ApplyCommand(print_prog_no_command+print_prog_no_string);
        }
        G4String run_beam_on_command = "/run/beamOn ";
  G4cout << "Now beam on with total events: " << noOfEvents_int << G4endl;
    
        UImanager->ApplyCommand(run_beam_on_command + noOfEvents_string );

if (visualisation_flag == "vis_mode_on")
{   
        ui->SessionStart();
        delete ui;
}

  G4cout << "Now deleting: vismanager" << G4endl;
  delete visManager;
  delete runManager;
    return 0;
}
