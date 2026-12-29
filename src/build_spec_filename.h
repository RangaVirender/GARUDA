#pragma once
#include <sstream>
#include "class_declarations.h"

// Assembles the spectrum output filename from the members
// read_sim_params_from_gui() populated.
//
// Only the five parameters a human scans a directory listing for go in the
// name - source, detector material, shape, crystal size, source distance -
// followed by param_hash_tag(), which covers EVERY parameter in six
// characters (see spec_run_record.h). The name is therefore ~45 characters and
// stays that length however many optional components get added later; the
// previous scheme spelled every parameter out and reached 197 characters with
// four of them, one component short of the 255-byte filename limit and already
// at the 260-character path limit Windows tools impose under /mnt/d.
//
// Nothing is lost by leaving parameters out of the name:
// export_spec_button_clicked() writes all of them into the .ascii itself as a
// "#| " block that lifts back out into a loadable .gset (write_param_block()).
//
// The hash tag is computed here, before the run, and kept in spec_hash_string
// so the export writes the same tag the filename carries - plot_spec_button_clicked()
// overwrites no_of_events_int from the simulation output in between.
//
// Filename values are truncated to 2 decimal places for readability - the
// full-precision *_string members are still what's passed to the sim
// executable's command line in build_sim_exe_command().
TString MyMainFrame::build_spec_filename()
{
    // Filename-only abbreviations: rad_source_string/det_shape_string
    // themselves stay as-is, since they're also passed verbatim to the sim
    // executable's command line (see build_sim_exe_command()) and it matches
    // against the full "rad_nuclei"/"cylinder"/etc. strings.
    TString short_source_tag = (rad_source_string == "rad_nuclei") ? "nuc"
                              : (rad_source_string == "rad_gamma")  ? "g"
                              : (rad_source_string == "rad_proton") ? "p"
                              : (rad_source_string == "rad_neutron")? "n"
                                                                    : rad_source_string;
    TString short_shape_tag  = find_shape(det_shape_string.Data())->short_tag; // "box" stays as-is

    auto fmt2 = [](double v) {
        ostringstream oss;
        oss << std::fixed << std::setprecision(2) << v;
        return TString(oss.str());
    };

    // A nuclei run is named by its isotope (Cs137, Co60, ...); a beam run by
    // its particle letter and energy in keV, which is already an integral unit
    // so the decimal places to_string() adds are dropped - full precision is
    // still what's passed to the sim exe (build_sim_exe_command()).
    TString source_tag = (rad_source_string == "rad_nuclei")
                        ? rad_source_data_string
                        : short_source_tag + TString::Format("%.0f", rad_particle_energy_double);

    // srcDis in the filename is the distance from the source to whatever
    // surface actually faces it, not the source-to-detector-CENTRE distance
    // stored in det_source_dis_double: the Al cover's outer surface when the
    // cover is on (closest surface to the source), else the crystal's own
    // face - except for an annular/hollow crystal (inner radius > 0), where
    // there's no single face across the hole, so the crystal centre is
    // reported instead. Radii/length are stored in inches, source distance
    // in cm, casing thicknesses/gap in mm; same face-offset formula as the
    // geometric-fraction calculation in export_spec_button_clicked().
    double t_face_offset_cm = (det_shape_string == "sphere")
                             ? det_outer_radius_double * CM_PER_INCH
                             : det_length_double * CM_PER_INCH * 0.5;
    double t_face_dis_cm = det_source_dis_double - t_face_offset_cm;

    // Detector 1's casing, not the selected detector's - al_cover_on is the
    // widget's flag and the widgets may be showing another detector.
    const bool t_det1_al_cover_on = !det_runs.empty() && det_runs[0].al_cover_on;

    double t_src_dis_for_name_cm;
    if (t_det1_al_cover_on)
        // The front disc's thickness, not the curved cover's: what the name
        // quotes is the distance to the outside of the casing along the line
        // from the source, and the disc is what that line crosses.
        t_src_dis_for_name_cm = t_face_dis_cm - (al_gap_double + al_front_thickness_double) / 10.0; // mm -> cm
    else if (det_inner_radius_double > 0.0)
        t_src_dis_for_name_cm = det_source_dis_double;
    else
        t_src_dis_for_name_cm = t_face_dis_cm;

    spec_hash_string = param_hash_tag(canonical_param_string());

    // With several detectors the five named slots describe detector 1, and a
    // "x<N>det" token says how many there are in total - there is no way to
    // spell four different crystals into a name that stays scannable, and the
    // hash covers every one of them regardless. Nothing is lost: each
    // detector's own file (export_spec_button_clicked() appends "_det<k>")
    // spells its geometry out in its header.
    TString detector_count_tag = (no_of_detectors_int > 1)
                                ? TString::Format("_x%ddet", no_of_detectors_int)
                                : TString();

    // Crystal size is "<outer radius>x<length>in"; the inner radius is left to
    // the hash and the parameter block, since annular crystals are the
    // exception and a leading "0.00x" on every other run buys nothing.
    return source_tag + "_"
         + det_mat_string + "_"
         + short_shape_tag + "_"
         + fmt2(det_outer_radius_double) + "x" + fmt2(det_length_double) + "in_"
         + fmt2(t_src_dis_for_name_cm) + "cm"
         + detector_count_tag + "_"
         + spec_hash_string;
}
