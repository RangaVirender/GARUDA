#pragma once
#include <fstream>
#include <ctime> // strftime(), for the export timestamp format
#include "class_declarations.h"
#include "TDatime.h" // export timestamp
#include "TMath.h"   // Pi(), for the solid angle

// Fallback ANALYTIC fraction of an isotropic point source's emissions that
// geometrically hit one detector: on-axis disc of its outer radius at the
// face-to-source distance, Omega/4pi = (1 - d/sqrt(d^2 + r^2))/2. The GUI
// distance is source to detector CENTRE (the source sits at the world
// origin), so the front face is closer by half the detector length
// (cylinder/box) or by the outer radius (sphere). Radii and length are
// stored in inches, source distance in cm.
//
// This is a solid DISC - it has no idea a crystal can be annular (inner_
// radius > 0, a bore straight through the middle a photon can sail through
// untouched), let alone tilted off-axis, tapered or polygonal, so it
// overstates the true geometric fraction for any of those and understates
// the intrinsic efficiency that divides by it. detector_hit_geom_frac()
// below is what actually gets used whenever the simulation output has the
// data for it; this analytic formula only stands in for an older file that
// does not (see last_hit_data_valid).
//
// A function rather than the few lines it used to be inline, because the
// summed spectrum needs it once per contributing detector - its own geometric
// fraction is theirs added up - and the two must not drift apart.
static double detector_geom_frac(const DetectorRun& d, double& face_dis_cm, double& radius_cm)
{
    radius_cm = d.outer_radius * CM_PER_INCH;
    const double face_offset_cm = (d.shape_string == "sphere") ? radius_cm
                                                               : d.length * CM_PER_INCH * 0.5;
    face_dis_cm = d.source_dis - face_offset_cm;
    return (face_dis_cm > 0.0)
         ? 0.5*(1.0 - face_dis_cm/sqrt(face_dis_cm*face_dis_cm + radius_cm*radius_cm))
         : 0.5; // source at/inside the face: cap at 2pi
}

// Writes one .ascii per detector: each has its own crystal, its own distance
// from the source and therefore its own solid angle and efficiencies, so there
// is no single set of numbers that would describe them all. With one detector
// the file is exactly what it always was, name included.
void MyMainFrame::export_spec_button_clicked()
{
   if (h1.empty())
   {
       cout << "\033[31m" << "ERROR: No spectrum plotted yet. Click 'Plot spectrum' first." << "\033[0m" << endl;
       return;
   }

   const TString export_dir = "exported_spectra/";
   gSystem->mkdir(export_dir.Data(), kTRUE); // no-op if it already exists

   // The efficiencies the Information panel and the batch summary read, sized
   // up front so a detector whose export fails still leaves a defined (zero)
   // entry rather than a short vector.
   // One entry per DETECTOR, not per exported spectrum: the Information panel
   // looks its detector's entry up by number and the batch summary writes a row
   // per detector, and the plot may hold only some of them (see the
   // plot-detector boxes). The detectors left out keep their zero entry.
   const int no_of_spectra = (int)h1.size();
   size_t eff_slots = det_runs.size();
   for (size_t k = 0; k < h1_det_index.size(); ++k)
       eff_slots = std::max(eff_slots, (size_t)h1_det_index[k] + 1);
   last_absolute_det_eff_double.assign(eff_slots, 0.0);
   last_absolute_photopeak_eff_double.assign(eff_slots, 0.0);
   last_solid_angle_sr_double.assign(eff_slots, 0.0);
   last_geom_frac_double.assign(eff_slots, 0.0);
   last_face_dis_cm_double.assign(eff_slots, 0.0);
   last_intrinsic_det_eff_double.assign(eff_slots, 0.0);
   last_intrinsic_photopeak_eff_double.assign(eff_slots, 0.0);
   last_absolute_peak_eff_double.assign(eff_slots, std::vector<double>());
   last_intrinsic_peak_eff_double.assign(eff_slots, std::vector<double>());

   // build_spec_filename() named this run before it started; each detector's
   // file adds its own suffix. A single detector keeps the bare name, so
   // one-detector exports are named exactly as they have always been.
   const TString run_stem = spec_file_name_string;

   // The detectors the plot summed, if it summed any (see SUM_SPECTRUM_INDEX).
   // Taken from what the plot recorded rather than from h1: the summed set and
   // the plotted set are two selections, and a sum over detectors that were not
   // themselves drawn is an ordinary use of the Sum boxes. The summed spectrum
   // is one more entry of h1 and gets its own file, but it is not a detector's
   // - so its geometry, and its efficiencies, are those of all of these
   // together.
   const std::vector<int>& summed_dets = last_sum_dets;
   // "Det 1+Det 2", or "Det 1-32" for a whole array - the same name the plot's
   // legend gave the curve, from the same helper.
   const TString sum_label = detector_set_label(summed_dets);

   for (int k = 0; k < no_of_spectra; ++k)
   {
        // Which detector this spectrum is - the plot may have been narrowed to
        // some of them, so it is not the loop counter (see h1_det_index).
        // Its geometry comes from det_runs, what the run was actually built
        // from; if that is somehow shorter than the file's spectra (a .root
        // left over from an earlier, wider setup), fall back to detector 1
        // rather than reading past the end.
        const int det = (k < (int)h1_det_index.size()) ? h1_det_index[k] : k;
        // The summed spectrum belongs to no detector: everything below that
        // reads one - a crystal, a distance, an efficiency slot - takes the
        // contributing detectors together instead, and everything that only
        // reads the histogram is the same for it as for any other spectrum.
        const bool is_sum = (det == SUM_SPECTRUM_INDEX);
        const DetectorRun& d = det_runs[(det > 0 && det < (int)det_runs.size()) ? det : 0];
        TH1D* spectrum = h1[k];

        // build_spec_filename() names identical configurations identically (the
        // hash tag is a function of the parameters), so re-running the same setup
        // would otherwise silently overwrite the earlier spectrum. Take the next
        // free _002/_003/... instead.
        TString stem = run_stem;
        // The suffix names the detector, so exporting Det 3 alone still says
        // det3 - the file has to be identifiable on its own. A single-detector
        // run (one spectrum, Det 1) keeps the bare name it always had.
        //
        // The sum is named for the detectors that went into it - "_sum_det1+2"
        // - so it cannot be mistaken for any of their singles files, which sit
        // in the same directory under the same run name.
        if (is_sum)
        {
            // "_sum_det1+2", and "_sum_det1-32" for a whole array: a filename
            // with thirty-two detector numbers in it is not one anybody can
            // read, or type.
            stem += "_sum_det" + detector_set_tag(summed_dets);
        }
        else if (no_of_spectra > 1 || det > 0)
        {
            stem += TString::Format("_det%d", det + 1);
        }
        // Whether the spectrum being written is the gated one. The gating
        // detector's own curve is drawn ungated (see
        // plot_spec_button_clicked()), so this is per spectrum, not per run.
        //
        // The gate goes in the NAME as well as in the file: the singles and
        // coincidence spectra of one run come from the same output.root and
        // hash to the same parameters, so without it the second export would
        // differ from the first only by an _002 suffix that says nothing about
        // why there are two.
        const bool gated = (last_coinc_det_int > 0 && last_coinc_det_int - 1 != det);
        if (gated) stem += TString::Format("_coinc%d", last_coinc_det_int);
        stem = unique_export_stem(export_dir, stem, ".ascii");

        cout << "Exporting " << (is_sum ? "summed " + sum_label : detector_label(det))
             << " spectrum to " << stem << ".ascii file..."<< endl;

        ofstream outFile((export_dir + stem + ".ascii").Data());
        if(!outFile.is_open())
        {
            cout << "Error: Unable to open file for writing." << endl;
            continue;
        }

        // When this spectrum was written, and the hash tying it to the exact
        // parameter set below - the filename only carries five of them.
        TDatime export_time;
        time_t export_epoch = export_time.Convert();
        char export_stamp[64];
        strftime(export_stamp, sizeof(export_stamp), "%d %b %Y %I:%M:%S %p",
                 localtime(&export_epoch));
        outFile << "# ==== GARUDA spectrum export ====" << endl;
        outFile << "# Exported: " << export_stamp << endl;
        outFile << "# Config hash: " << spec_hash_string << endl;
        outFile << "# File: " << stem << ".ascii" << endl;
        // Counted against the run's detectors, not the exported spectra: with
        // the plot narrowed to two of six, "2 of 6" is the true description and
        // "2 of 2" would not be.
        const int no_of_detectors_in_run = det_runs.empty() ? no_of_spectra : (int)det_runs.size();
        if (is_sum)
        {
            outFile << "# Spectrum: the energy " << sum_label << " deposited TOGETHER in each" << endl;
            outFile << "#   event (add-back), not any one detector's spectrum - their own are in" << endl;
            outFile << "#   the companion files. A photon that scattered out of one crystal into" << endl;
            outFile << "#   another leaves a partial deposit in each and none of them a full-energy" << endl;
            outFile << "#   one; summing the event's deposits puts it back in the photopeak, which" << endl;
            outFile << "#   is why this spectrum has counts there that the singles ones do not." << endl;
        }
        else if (no_of_detectors_in_run > 1 || det > 0)
            outFile << "# Detector: " << (det + 1) << " of " << no_of_detectors_in_run
                    << " (the other detectors' spectra are in the companion files)" << endl;
        outFile << "#" << endl;

        // Every parameter, as "#| key = value" lines that lift back out into a
        // settings file loadable with 'Load Settings' (see write_param_block()):
        //   sed -n 's/^#| //p' <this file> > run.gset
        outFile << "# ---- Full parameter block ----" << endl;
        outFile << "# Recover a loadable .gset from it with:" << endl;
        outFile << "#   sed -n 's/^#| //p' <this file> > run.gset" << endl;
        write_param_block(outFile);
        outFile << "#" << endl;

        // The same parameters again in prose, with lengths in cm regardless of
        // the unit the GUI entry used - the block above reports them in the
        // units the members hold (inches for the crystal, mm for the casing
        // and covers), which is not what you want to read at a glance. The cm
        // values match the geometric-fraction calculation below.
        outFile << "# ---- Simulation parameters ----" << endl;
        outFile << "# Source: " << rad_source_string
                << (rad_source_string == "rad_nuclei" ? (TString(" (") + rad_source_data_string + ")").Data() : "") << endl;
        if (rad_source_string != "rad_nuclei")
            outFile << "# Particle energy: " << rad_particle_energy_double << " keV" << endl;
        // The summed file describes every detector that went into it - it is
        // the only file those detectors' arrangement can be read from as one
        // thing, and an add-back spectrum is meaningless without it, since
        // what a pair of crystals catches between them is a matter of how they
        // sit next to each other.
        if (is_sum)
        {
            for (int sdet : summed_dets)
            {
                const DetectorRun& sd = det_runs[(sdet < (int)det_runs.size()) ? sdet : 0];
                outFile << "# " << detector_label(sdet) << ": " << sd.shape_string
                        << ", material " << sd.mat_string << endl;
                outFile << "#   Inner radius: " << sd.inner_radius*CM_PER_INCH << " cm" << endl;
                outFile << "#   Outer radius: " << sd.outer_radius*CM_PER_INCH << " cm" << endl;
                outFile << "#   Length: " << sd.length*CM_PER_INCH << " cm" << endl;
                outFile << "#   Source to detector center: " << sd.source_dis << " cm" << endl;
                outFile << "#   Angle from beam (+z) axis: " << sd.angle_deg << " deg" << endl;
                outFile << "#   Azimuth about the beam axis: " << sd.azimuth_deg
                        << " deg (0 = the zx plane towards +x, 180 = the far side of the source)" << endl;
                if (sd.roll_deg != 0.0)
                    outFile << "#   Roll about its own axis: " << sd.roll_deg << " deg" << endl;
                outFile << "#   Casing: " << (sd.al_cover_on ? "ON" : "OFF");
                if (sd.al_cover_on)
                    outFile << " (curved cover " << cover_material_name(sd.al_curved_material_int)
                            << " " << sd.al_curved_thickness << " mm, front disc "
                            << cover_material_name(sd.al_front_material_int)
                            << " " << sd.al_front_thickness << " mm, crystal gap "
                            << sd.al_gap << " mm)";
                outFile << endl;
            }
        }
        else
        {
        outFile << "# Detector: " << d.shape_string << ", material " << d.mat_string << endl;
        outFile << "#   Inner radius: " << d.inner_radius*CM_PER_INCH << " cm" << endl;
        outFile << "#   Outer radius: " << d.outer_radius*CM_PER_INCH << " cm" << endl;
        outFile << "#   Length: " << d.length*CM_PER_INCH << " cm" << endl;
        outFile << "# Source to detector center: " << d.source_dis << " cm" << endl;
        outFile << "# Detector angle from beam (+z) axis: " << d.angle_deg << " deg" << endl;
        outFile << "# Detector azimuth about the beam axis: " << d.azimuth_deg
                << " deg (0 = the zx plane towards +x, 180 = the far side of the source)" << endl;
        if (d.roll_deg != 0.0)
            outFile << "# Detector roll about its own axis: " << d.roll_deg << " deg" << endl;
        }
        outFile << "# No of events: " << no_of_events_int << endl;
        // What this spectrum actually is. Written before the efficiencies
        // below because it changes what every one of them means.
        if (gated)
        {
            outFile << "# Coincidence gate: " << detector_label(last_coinc_det_int - 1);
            if (last_coinc_thresh_hi_mev > 0.0)
                outFile << " deposited between " << last_coinc_thresh_mev << " and "
                        << last_coinc_thresh_hi_mev << " MeV in the same event" << endl;
            else
                outFile << " deposited more than " << last_coinc_thresh_mev
                        << " MeV in the same event" << endl;
            outFile << "#   A Geant4 event is one primary particle and everything it produced," << endl;
            outFile << "#   so this counts only the events in which one photon reached both" << endl;
            outFile << "#   detectors. The event is the coincidence window: no resolving time," << endl;
            outFile << "#   detector timing or accidental coincidences are folded in." << endl;
        }
        else
        {
            outFile << "# Coincidence gate: none ("
                    << (is_sum ? "ungated sum spectrum" : "singles spectrum") << ")" << endl;
        }
        outFile << "# Emission solid angle: "
                << (emit_2pi_status_string == "emit_2pi"
                        ? "2pi (hemisphere facing the detector)"
                        : "4pi (all directions)") << endl;

        // The sum's casings were written above, one line per detector with the
        // rest of that detector's geometry - there is no single one here.
        if (!is_sum)
        {
            outFile << "# Casing: " << (d.al_cover_on ? "ON" : "OFF") << endl;
            if (d.al_cover_on)
            {
                outFile << "#   Curved cover: " << cover_material_name(d.al_curved_material_int)
                        << ", " << d.al_curved_thickness << " mm" << endl;
                outFile << "#   Front disc: " << cover_material_name(d.al_front_material_int)
                        << ", " << d.al_front_thickness << " mm" << endl;
                outFile << "#   Crystal gap: " << d.al_gap << " mm" << endl;
            }
        }

        // The remaining pieces belong to the source, not to this detector, so
        // they read the same in every detector's file.
        outFile << "# Plastic cover: " << (plastic_cover_on ? "ON" : "OFF") << endl;
        if (plastic_cover_on)
        {
            outFile << "#   Diameter: " << plastic_dia_double << " mm" << endl;
            outFile << "#   Thickness: " << plastic_thickness_double << " mm" << endl;
        }

        outFile << "# Target ladder: " << (target_ladder_on ? "ON" : "OFF") << endl;
        if (target_ladder_on)
        {
            outFile << "#   Material: " << target_ladder_material_string << endl;
            outFile << "#   Side: " << target_ladder_side_double << " mm" << endl;
            outFile << "#   Hole diameter: " << target_ladder_hole_dia_double << " mm" << endl;
            outFile << "#   Thickness: " << target_ladder_thickness_double << " mm" << endl;
        }

        outFile << "# Chamber wall: " << (wall_disc_on ? "ON" : "OFF") << endl;
        if (wall_disc_on)
        {
            outFile << "#   Material: " << wall_material_string << endl;
            outFile << "#   Thickness: " << wall_thickness_double << " mm" << endl;
            outFile << "#   Radius: " << wall_radius_double << " mm" << endl;
            outFile << "#   Distance from source: " << wall_distance_double << " cm  (one disc either side of it, on +x and -x)" << endl;
        }

        outFile << "# Wooden table: " << (table_on ? "ON" : "OFF") << endl;
        if (table_on)
        {
            outFile << "#   Length (along the beam, z): " << table_length_double << " mm" << endl;
            outFile << "#   Breadth (across it, x): " << table_breadth_double << " mm" << endl;
            outFile << "#   Height (slab thickness, y): " << table_height_double << " mm" << endl;
            outFile << "#   Centre from source: (" << table_pos_x_double << ", "
                    << table_pos_y_double << ", " << table_pos_z_double << ") mm" << endl;
        }
        outFile << "# --------------------------------" << endl;

        // Counts in the spectrum, and how many of them are real deposits.
        double t_spectrum_entries = spectrum->Integral(0, no_of_bins_h1+1);
        double t_nonzero_energy_events = t_spectrum_entries - spectrum->GetBinContent(1);

        // The denominator every efficiency below is taken against: the number
        // of primaries THROWN, not the number of entries in the histogram.
        //
        // Ungated the two are the same - every event contributes a row, and a
        // row with no deposit lands in bin 1. Gated they are not: the
        // histogram then holds only the coincident events, and dividing by
        // that would ask "of the events that were already a coincidence, how
        // many deposited energy here" - which is ~100% by construction and
        // says nothing. Dividing by the thrown count instead makes the number
        // an honest coincidence efficiency per decay, directly comparable with
        // the singles efficiency in the ungated export of the same run.
        double t_no_of_events = gated ? (double)no_of_events_int : t_spectrum_entries;

        // Every efficiency below is per DECAY of an isotropic source, so a 2pi
        // run - which spends all its events on the half-sphere the detector is
        // in - has to be scaled back to what those events represent: N events
        // emitted into a fraction f of the sphere are the detectable half of
        // N/f decays. Without this a 2pi run would report exactly twice the
        // efficiency of the identical 4pi run. f = 1 in 4pi mode, so nothing
        // changes there.
        double t_emitted_frac = emitted_solid_angle_fraction();
        double t_equivalent_decays = t_no_of_events / t_emitted_frac;

        double t_absolute_det_eff = t_nonzero_energy_events/t_equivalent_decays*100.0;

        // Per-detector slot, so only a detector's own spectrum fills it - the
        // sum has no slot, and writing it into one would put an array's
        // efficiency where the Information panel and the batch summary expect
        // a crystal's.
        if (!is_sum) last_absolute_det_eff_double[det] = t_absolute_det_eff;

        outFile << "# No of events: " << t_no_of_events << endl;
        if (gated)
        {
            outFile << "# No of coincident events in this spectrum: " << t_spectrum_entries << endl;
            outFile << "# (every efficiency below is per decay - counts divided by the events" << endl;
            outFile << "#  thrown, not by the coincident ones - so it is the coincidence" << endl;
            outFile << "#  efficiency, comparable with the singles export of the same run.)" << endl;
        }
        if (t_emitted_frac < 1.0)
            outFile << "# Equivalent no of 4pi decays (events / " << t_emitted_frac
                    << ", the emitted solid-angle fraction): " << t_equivalent_decays << endl;
        outFile << "# No of non-zero energy deposition events: " << t_nonzero_energy_events << endl;
        outFile << "# Absolute detection efficiency: " << t_absolute_det_eff << " %" << endl;

        // The fraction of an isotropic point source's emissions that
        // geometrically reach the detector's crystal, which the intrinsic
        // efficiency below divides the absolute one by. Taken from what this
        // run's simulation actually saw hit that crystal (last_hit_total_
        // double, summed from the sim's fHit... columns by plot_spec_button_
        // clicked() - see MyEventAction::AddHit() in sim/event.cc) rather
        // than the analytic on-axis solid-disc formula, detector_geom_frac()
        // above: that formula has no notion of a bore through an annular
        // crystal, or of a crystal that is tilted, tapered or polygonal, and
        // overstates the true fraction (understating the intrinsic
        // efficiency) for any of them. It is still what runs when the file
        // has no hit data (last_hit_data_valid false - an old .root, or a
        // sim executable that has not been rebuilt with the fHit columns
        // yet), so an export never simply fails for want of them. The
        // "Use analytic formula for geometric fraction" checkbox overrides
        // this in the other direction, forcing the analytic formula even
        // when hit data is available - see INFO_GEOM_FRAC_METHOD.
        //
        // For the sum it is the contributing detectors' fractions ADDED: the
        // photons this spectrum can hold are those that entered any one of
        // them, and each detector's face covers a different part of the sky.
        // Two detectors sharing a line of sight to the source would be
        // double-counted, but they would also be inside one another, which no
        // arrangement of crystals is.
        const bool force_analytic_geom_frac = geom_frac_analytic_checkbox->IsDown();
        const bool use_mc_geom_frac = last_hit_data_valid && !force_analytic_geom_frac;
        auto one_detector_geom_frac = [&](int sdet, double& out_face_dis_cm, double& out_radius_cm) -> double
        {
            const DetectorRun& sd = det_runs[(sdet >= 0 && sdet < (int)det_runs.size()) ? sdet : 0];
            const double analytic_frac = detector_geom_frac(sd, out_face_dis_cm, out_radius_cm);
            if (use_mc_geom_frac && sdet >= 0 && sdet < (int)last_hit_total_double.size()
                && t_equivalent_decays > 0.0)
                return last_hit_total_double[sdet]/t_equivalent_decays;
            return analytic_frac;
        };

        double t_d_cm = 0.0, t_r_cm = 0.0;
        double t_geom_frac = 0.0;
        if (is_sum)
        {
            for (int sdet : summed_dets)
            {
                double sd_d_cm = 0.0, sd_r_cm = 0.0;
                t_geom_frac += one_detector_geom_frac(sdet, sd_d_cm, sd_r_cm);
            }
            // A real photon cannot be caught twice, so the measured sum is
            // physically bounded by 1.0 (every decay's photon(s) accounted
            // for); the analytic formula keeps its own, tighter 0.5 clamp,
            // since a single on-axis disc's own formula never exceeds it.
            const double geom_frac_cap = use_mc_geom_frac ? 1.0 : 0.5;
            if (t_geom_frac > geom_frac_cap) t_geom_frac = geom_frac_cap;
            outFile << "# Geometric fraction (Omega/4pi, the summed detectors' faces added, "
                    << (use_mc_geom_frac ? "from simulated photon hits on the crystal"
                       : force_analytic_geom_frac ? "disc approximation forced by user setting"
                                                   : "disc approximation at detector face")
                    << "): " << t_geom_frac << endl;
            outFile << "#   Each detector's own face distance and fraction are in its own file." << endl;
        }
        else
        {
            t_geom_frac = one_detector_geom_frac(det, t_d_cm, t_r_cm);
            outFile << "# Face-to-source distance: " << t_d_cm << " cm" << endl;
            outFile << "# Geometric fraction (Omega/4pi, "
                    << (use_mc_geom_frac ? "from simulated photon hits on the crystal"
                       : force_analytic_geom_frac ? "disc approximation forced by user setting"
                                                   : "disc approximation at detector face")
                    << "): " << t_geom_frac << endl;
        }
        // The same fraction as the solid angle itself: Omega = 4pi * (Omega/4pi).
        double t_solid_angle_sr = 4.0*TMath::Pi()*t_geom_frac;
        outFile << "# Solid angle subtended by the detector face"
                << (is_sum ? "s" : "") << " at the source: " << t_solid_angle_sr << " sr" << endl;

        // Mirror of what the Information panel shows after this export - see
        // the members' declaration comment. The photopeak half is filled in
        // below, once the primary line is known. Detectors only: the panel
        // shows the selected detector's numbers, and the sum is not one.
        if (!is_sum)
        {
        last_eff_valid                   = true;
        last_solid_angle_sr_double[det]    = t_solid_angle_sr;
        last_geom_frac_double[det]         = t_geom_frac;
        last_face_dis_cm_double[det]       = t_d_cm;
        last_intrinsic_det_eff_double[det] = (t_geom_frac > 0.0) ? t_absolute_det_eff/t_geom_frac : 0.0;
        }

        // Sums counts in the bin containing e_kev plus/minus one bin and
        // writes absolute (counts/decays) and intrinsic (absolute divided by
        // geometric fraction) photopeak efficiencies for that line, both raw
        // (per decay) and corrected by the gamma branching ratio br (emission
        // probability per decay), i.e. counts per emitted photon. For sum
        // peaks br is the coincident-emission probability of the cascade.
        auto write_peak_eff = [&](double e_kev, double br, const char* peak_label) -> double
        {
            // Where a line's counts actually land can be a bin off from
            // FindBin(e_kev/1000.0)'s naive guess: isotope_table.h's e_kev is
            // a nominal line energy (511 keV for annihilation, say, against
            // the electron rest mass's actual 510.999 keV), and even the
            // true energy sitting exactly on a bin's [low,high) edge is a
            // convention call a fixed formula has to guess rather than one
            // it can check. So take the guess only as a seed and use
            // whichever bin within +/-3 of it actually holds the most
            // counts - these are essentially single-bin spikes (no energy-
            // resolution smearing broadens them across neighbours), so the
            // true peak bin stands out unambiguously once you look.
            int t_bin = spectrum->GetXaxis()->FindBin(e_kev/1000.0);
            for (int b = t_bin - 3; b <= t_bin + 3; ++b)
                if (spectrum->GetBinContent(b) > spectrum->GetBinContent(t_bin)) t_bin = b;
            double t_counts = spectrum->GetBinContent(t_bin-1)
                            + spectrum->GetBinContent(t_bin)
                            + spectrum->GetBinContent(t_bin+1);
            double t_abs_eff = t_counts/t_equivalent_decays*100.0; // per decay - see t_equivalent_decays above
            double t_int_eff = (t_geom_frac > 0.0) ? t_abs_eff/t_geom_frac : 0.0;
            double t_abs_eff_br = (br > 0.0) ? t_abs_eff/br : 0.0;
            double t_int_eff_br = (br > 0.0) ? t_int_eff/br : 0.0;
            outFile << "# " << peak_label << " (" << e_kev << " keV, BR = " << br
                    << ", peak bin +/- 1 bin):" << endl;
            outFile << "#   Counts: " << t_counts << endl;
            outFile << "#   Absolute eff (per decay): " << t_abs_eff << " %" << endl;
            outFile << "#   Absolute eff (BR-corrected, per emitted photon): " << t_abs_eff_br << " %" << endl;
            outFile << "#   Intrinsic eff (per decay): " << t_int_eff << " %" << endl;
            outFile << "#   Intrinsic eff (BR-corrected): " << t_int_eff_br << " %" << endl;
            return t_abs_eff;
        };

        // The isotope's primary line, or the beam's energy: the one figure the
        // Information panel carries per detector. Held in a local first
        // because the sum spectrum has no per-detector slot to put it in, and
        // its add-back photopeak efficiency - higher than any one crystal's,
        // which is the point of summing - must not be filed under a detector
        // that did not achieve it.
        //
        // t_all_peaks/t_all_abs_eff collect EVERY line's own efficiency, not
        // just the primary one - a radioactive source can emit several gamma
        // rays, and the batch summary reports one Energy/Absolute/Intrinsic
        // column triple per line (see last_run_peaks in class_declarations.h)
        // rather than only the isotope's first line.
        double primary_peak_eff = 0.0;
        std::vector<IsotopePeak> t_all_peaks;
        std::vector<double> t_all_abs_eff;

        if (rad_source_string == "rad_nuclei")
        {
            // Gamma-line/BR table for the selected isotope, from isotope_table.h
            // (the same table the info panel in rad_source_selected.h reads).
            std::vector<IsotopePeak> t_peaks;
            if (const IsotopeDef* isotope = find_isotope(rad_source_data_string.Data()))
                t_peaks.assign(isotope->peaks.begin(), isotope->peaks.end());

            if (t_peaks.empty())
            {
                primary_peak_eff = 0.0;
                last_eff_peak_kev_double = 0.0;
                last_eff_peak_label_string = "";
                outFile << "# Absolute photopeak efficiency: no gamma-line table for source "
                        << rad_source_data_string << endl;
            }
            else
            {
                outFile << "# Source: " << rad_source_data_string << endl;
                // The panel keeps reading the isotope's primary line (the
                // first entry of its table); every line gets its own
                // efficiency below for the batch summary.
                for (const IsotopePeak& peak : t_peaks)
                {
                    t_all_peaks.push_back(peak);
                    t_all_abs_eff.push_back(write_peak_eff(peak.e_kev, peak.br, peak.label));
                }
                primary_peak_eff = t_all_abs_eff[0];
                last_eff_peak_kev_double = t_peaks[0].e_kev;
                last_eff_peak_label_string = t_peaks[0].label;
            }
        }
        else
        {
            // Single-energy beam: every event is one emitted photon, BR = 1.
            primary_peak_eff = write_peak_eff(rad_particle_energy_double, 1.0, "Photopeak");
            last_eff_peak_kev_double = rad_particle_energy_double;
            last_eff_peak_label_string = "Photopeak";
            t_all_peaks.push_back(IsotopePeak{rad_particle_energy_double, 1.0, "Photopeak"});
            t_all_abs_eff.push_back(primary_peak_eff);
        }
        // Photopeak half of the panel mirror; the total/geometry half was
        // filled in above. Detectors only, like that half.
        if (!is_sum)
        {
            last_absolute_photopeak_eff_double[det]  = primary_peak_eff;
            last_intrinsic_photopeak_eff_double[det] = (t_geom_frac > 0.0)
                                                     ? primary_peak_eff/t_geom_frac : 0.0;

            last_run_peaks = t_all_peaks;
            last_absolute_peak_eff_double[det] = t_all_abs_eff;
            last_intrinsic_peak_eff_double[det].clear();
            for (double abs_eff : t_all_abs_eff)
                last_intrinsic_peak_eff_double[det].push_back((t_geom_frac > 0.0) ? abs_eff/t_geom_frac : 0.0);
        }
        outFile << "# Energy(keV)\tCounts" << endl;
        for(int i = 0; i <= no_of_bins_h1+1; ++i)
           {
            outFile << i << "\t" << spectrum->GetBinContent(i) << '\n';
           }
        outFile.close();
        cout << "\033[32m" << " " << stem << ".ascii exported successfully!" << "\033[0m" << endl;

        // The one-detector case keeps reporting the resolved name in
        // spec_file_name_string, as the log lines and the caller expect.
        if (no_of_spectra == 1) spec_file_name_string = stem;
   }

   // Put the solid angle and the four efficiencies just written on screen too
   // - the Information panel is the one place they can be read without opening
   // the file. It shows the selected detector's.
   update_info_frame();

   return;
}
