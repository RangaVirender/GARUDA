#pragma once
#include <sstream>
#include <fstream>
#include <iomanip>
#include <cstring>
#include "class_declarations.h"

// Name of the detector table, relative to src/build - which is where the sim
// executable runs from, so it is both where this writes the file and what gets
// passed on the command line.
static const char* const detector_table_name = "detectors.dat";

// Assembles the "./sim ..." command line from the members
// read_sim_params_from_gui() populated.
//
// Arguments 1-33 describe the run and the source, and are unchanged. The
// detectors do NOT go on the command line: ten values each would have taken it
// past seventy arguments for two detectors and made the run log unreadable.
// They go into a small table file instead (write_detector_table() below),
// whose path is argument 34. The sim executable still accepts a command line
// without it and builds a single detector from arguments 6-14 and 32, so
// anything that drove the old executable by hand still works.
//
// Arguments 35-41 are the wooden table (on/off, its three dimensions, and the
// position of its centre - all six lengths in mm). They go after the detector
// table's path rather than beside the other source-side pieces so that a
// command line written before the table existed still parses unchanged.
//
// Arguments 42-44 are the source's own position (X/Y/Z, in mm) - the point
// GPS actually emits from, defaulting to (0,0,0), the origin every run used
// before this control existed. They go after the table's seven arguments for
// the same reason those come after the detector table's path: a command line
// written before this existed still parses unchanged.
//
// Argument 12 is still ONE casing thickness, and there is no casing-material
// argument: the command line's single detector is the fallback the sim uses
// when no table is given, and a casing whose two pieces differ is described in
// the table (see write_detector_table()) rather than by growing the argument
// list again. The thickness passed is the curved cover's, and the fallback
// gives the front disc the same one in aluminium - exactly the casing this
// command line has always meant.
// Every value interpolated into exe_command below comes from a fixed
// enum/table string (rad_source_string, det_shape_string, det_mat_string,
// the on/off status strings, ...) or from a number formatted by
// format_dim()/to_string(), so nothing currently reaching this function can
// contain shell metacharacters. There is, however, no escaping/quoting
// anywhere in the pipeline (exe_command is later re-wrapped in a "bash -c
// \"...\"" by launch_and_wait_for_sim()), so that safety currently rests
// entirely on every field staying numeric/enum - a future free-text field
// (a custom output path, "run notes", ...) wired in the same way would be a
// straight shell/command-injection vector. Rather than rely on that holding
// forever, check for it explicitly and refuse to build the command if it
// ever doesn't.
static bool has_unsafe_shell_chars(const TString& s)
{
   static const char* const unsafe = "\"'`$;&|<>(){}\\\n";
   for (const char* p = unsafe; *p; ++p)
       if (s.First(*p) != kNPOS) return true;
   return false;
}

TString MyMainFrame::build_sim_exe_command()
{
   write_detector_table();

   TString det_vis_style_string     = (det_wireframe_checkbox->GetState()     == kButtonDown) ? "wireframe" : "solid";
   TString al_vis_style_string      = (al_wireframe_checkbox->GetState()      == kButtonDown) ? "wireframe" : "solid";
   TString plastic_vis_style_string = (plastic_wireframe_checkbox->GetState() == kButtonDown) ? "wireframe" : "solid";

   // Hadronic-run environment (src/envHadronic.sh - it unsets the NeutronHP
   // and Bertini-cascade overrides, so a run starts from Geant4's defaults
   // whatever the shell GARUDA was started from happened to export). Only the
   // proton and neutron sources register hadronic physics (see physics.cc);
   // for gamma and radioactive-nuclei runs there is nothing for those
   // variables to affect, so the script is not sourced at all there.
   //
   // Sourced with "." rather than "source" (the bash-only spelling) since the
   // command may be handed to a plain /bin/sh, and from ../ because the
   // command's first act is "cd src/build". A missing script must not stop the
   // run, hence the "||:" - which also keeps the "&& ./sim " that
   // launch_and_wait_for_sim() rewrites to "&& exec ./sim " intact.
   TString hadronic_env_string = (rad_source_string == "rad_proton" || rad_source_string == "rad_neutron")
                               ? " && { . ../envHadronic.sh || :; }"
                               : "";

   // Construct a shell command using the extracted executable name
   TString exe_command = "cd src/build" + hadronic_env_string + " && ./sim " + vis_mode_string
                         + no_of_threads_string + " "
                         + no_of_events_string + " "
                         + rad_source_string + " "
                         + rad_source_data_string + " "
                         + det_shape_string + " "
                         + det_inner_radius_string + " "
                         + det_outer_radius_string + " "
                         + det_source_dis_string + " "
                         + det_length_string + " "
                         + al_cover_status_string + " "
                         + al_curved_thickness_string + " "
                         + al_gap_string + " "
                         + det_mat_string + " "
                         + plastic_cover_status_string + " "
                         + show_axes_status_string + " "
                         + det_vis_style_string + " "
                         + al_vis_style_string + " "
                         + plastic_vis_style_string + " "
                         + plastic_dia_string + " "
                         + plastic_thickness_string + " "
                         + wall_disc_status_string + " "
                         + wall_material_string + " "
                         + wall_thickness_string + " "
                         + wall_radius_string + " "
                         + wall_distance_string + " "
                         + target_ladder_status_string + " "
                         + target_ladder_material_string + " "
                         + target_ladder_side_string + " "
                         + target_ladder_hole_dia_string + " "
                         + target_ladder_thickness_string + " "
                         + det_angle_string + " "
                         + emit_2pi_status_string + " "
                         + detector_table_name + " "
                         + table_status_string + " "
                         + table_length_string + " "
                         + table_breadth_string + " "
                         + table_height_string + " "
                         + table_pos_x_string + " "
                         + table_pos_y_string + " "
                         + table_pos_z_string + " "
                         + source_pos_x_string + " "
                         + source_pos_y_string + " "
                         + source_pos_z_string + " "
                         + run_seed_string   // argument 45, see read_sim_params_from_gui()
                         ;
                         //+ " 2>&1 >> ../../log.txt
                         //+ " ' ";
                         // + " ' & ";

   // Everything after "&& ./sim " is the sim's own argument list - the part
   // that must stay plain tokens (see has_unsafe_shell_chars() above).
   // Everything before it (the "cd src/build" and hadronic_env_string glue)
   // is deliberately shell syntax and is exempt.
   Ssiz_t args_start = exe_command.Index("&& ./sim ");
   TString sim_args = (args_start != kNPOS)
                     ? exe_command(args_start + strlen("&& ./sim "), exe_command.Length())
                     : exe_command;
   if (has_unsafe_shell_chars(sim_args))
   {
       cout << "\033[31m" << "ERROR: a simulation parameter contains a character "
            << "that is not safe to pass to the shell - refusing to run. This should "
            << "never happen with GUI-driven values; please report it." << "\033[0m" << endl;
       return "";
   }

   return exe_command;
}

// Writes the run's detectors to src/build/detectors.dat, one per line, in the
// order the GUI lists them. The units are the ones DetectorRun already holds -
// radii and length in inches, distance in cm, casing thicknesses/gap in mm,
// angle in degrees - which are exactly the units load_detector_table()
// (sim/sim.cc) reads, so neither side converts. The casing's two pieces go out
// as three extra fields at the end of the line, so a table this writes is
// still read by a sim built before they could differ.
//
// Written fresh on every run rather than kept in step incrementally: it is a
// derived file, and a stale one would silently simulate the previous geometry.
void MyMainFrame::write_detector_table()
{
   const TString path = TString("src/build/") + detector_table_name;

   ofstream out(path.Data());
   if (!out.is_open())
   {
       cout << "\033[31m" << "ERROR: cannot write the detector table " << path
            << " - the simulation would fall back to a single detector built from "
            << "the command line." << "\033[0m" << endl;
       return;
   }

   out << std::fixed << std::setprecision(6);
   out << "# GARUDA detector table - written by build_sim_exe_command()." << endl;
   out << "# One detector per line, in the order the GUI lists them:" << endl;
   out << "#   shape material innerR outerR length distance angle alCover alThick alGap azimuth roll"
       << " frontThick curvedMat frontMat" << endl;
   out << "# radii/length in inches, distance in cm, angles in degrees, casing in mm." << endl;
   out << "# azimuth is about the beam axis (+z): 0 = the zx plane towards +x, 180 = the far side." << endl;
   out << "# roll is about the detector's own axis: 0 = the frame the other two angles give on their own." << endl;
   out << "# alThick is the CURVED cover's thickness and frontThick the front disc's; the two" << endl;
   out << "# materials are Al or Pb. A line ending at roll (the layout before the casing's two" << endl;
   out << "# pieces could differ) is read as one aluminium casing of thickness alThick throughout." << endl;

   for (size_t i = 0; i < det_runs.size(); ++i)
   {
       const DetectorRun& d = det_runs[i];
       out << d.shape_string << " "
           << d.mat_string   << " "
           << d.inner_radius << " "
           << d.outer_radius << " "
           << d.length       << " "
           << d.source_dis   << " "
           << d.angle_deg    << " "
           << (d.al_cover_on ? 1 : 0) << " "
           << d.al_curved_thickness << " "
           << d.al_gap       << " "
           << d.azimuth_deg  << " "
           << d.roll_deg     << " "
           << d.al_front_thickness << " "
           << d.al_curved_mat_string << " "
           << d.al_front_mat_string  << endl;
   }

   out.close();
}
