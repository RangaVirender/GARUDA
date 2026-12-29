#pragma once
#include <ostream>
#include <sstream>
#include <iomanip> // std::fixed/std::setprecision
#include <cstdint>
#include "class_declarations.h"
#include "TDatime.h" // export timestamp

// Identity and provenance of one exported run, split from the filename itself.
//
// The spectrum filename used to spell out every parameter, which grew by
// 40-60 characters with each optional component added and was one feature away
// from the 255-byte filename limit (and already at the 260-character path
// limit Windows tools impose on files under /mnt/d). The split is:
//
//   canonical_param_string()  every run parameter, one deterministic string
//   param_hash_tag()          6 hex characters of that string - the filename's
//                             uniqueness comes from here, and it stays 6
//                             characters no matter how many parameters exist
//   write_param_block()       the same parameters spelled out inside the
//                             exported .ascii, so the file stays self-describing
//   unique_export_stem()      never overwrite: append _002, _003, ... instead
//
// build_spec_filename() then only has to carry the handful of parameters a
// human scans for, and its length is fixed for good.
// run_sim_button_clicked()'s batch-summary filename is built the same way, via
// build_batch_summary_stem() at the bottom of this file.

// True when key is listed in swept_keys, a comma-separated list of
// canonical_param_string() keys ("srcDis", "srcdata,mat", ...). Matching is on
// whole entries, so "len" does not match "ladderSide" or a future "length".
static bool param_key_is_swept(const TString& swept_keys, const char* key)
{
    if (swept_keys.IsNull()) return false;
    return (TString(",") + swept_keys + ",").Contains(TString(",") + key + ",");
}

// Every run parameter as one "key=value|" string, in a fixed order. This is
// what gets hashed, so it must be deterministic and must not include anything
// that varies between two otherwise identical runs (the export timestamp, the
// thread count - which changes speed, not physics). Optional components
// contribute their on/off flag plus their values, and read_sim_params_from_gui()
// zeroes the values of a switched-off component, so a plain run always hashes
// the same way regardless of what was typed in the greyed-out entries.
// Dimensions are in the units the members hold: radii/length in inches,
// Al/plastic/ladder/wall dimensions in mm, source and wall distance in cm.
//
// swept_keys names the parameters a batch varies across its runs (see
// param_key_is_swept()); their values are written as "*" instead of this run's
// number, so every run of one sweep produces the same string - that is what
// lets build_batch_summary_stem() hash a whole batch rather than its first run.
// It is empty for a single run.
//
// With several detectors, detector 1 keeps exactly the keys it always had and
// the rest follow in a "|ndet=N|d2shape=..." block. A single-detector run
// therefore produces the byte-identical string it produced before there was
// any such thing as a second detector - so its hash, and the filename built
// from it, still come out the same, and a run repeated from an old .gset file
// is still recognisable as a repeat.
TString MyMainFrame::canonical_param_string(const TString& swept_keys) const
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(4);

    // "<key>=<value>", or "<key>=*" when the batch sweeps this key.
    auto num = [&](const char* key, double v) {
        s << "|" << key << "=";
        if (param_key_is_swept(swept_keys, key)) s << "*"; else s << v;
    };
    auto str = [&](const char* key, const TString& v) {
        s << "|" << key << "=";
        if (param_key_is_swept(swept_keys, key)) s << "*"; else s << v;
    };

    // The per-detector counterparts. A detector's key is its prefix plus the
    // base key ("d2len"), but swept_keys always names the BASE key ("len") -
    // it comes from the batch_quantities table, which knows nothing about
    // detectors - so the masking test is on the base key while the prefix goes
    // into the output. Detector 1 has an empty prefix, which is what keeps its
    // keys identical to the single-detector ones.
    //
    // A numeric sweep or a material batch varies ONE detector - the selected
    // one (see read_sim_params_from_gui()) - so only that detector's slots may
    // be masked. Masking every detector's would make two batches sweeping
    // different detectors hash alike.
    auto num_det = [&](const std::string& prefix, const char* base_key, double v, int detector_index) {
        const bool sweeps_this_detector = (detector_index + 1) == active_det_int;
        s << "|" << prefix << base_key << "=";
        if (sweeps_this_detector && param_key_is_swept(swept_keys, base_key)) s << "*"; else s << v;
    };
    auto str_det = [&](const std::string& prefix, const char* base_key, const TString& v, int detector_index) {
        const bool sweeps_this_detector = (detector_index + 1) == active_det_int;
        s << "|" << prefix << base_key << "=";
        if (sweeps_this_detector && param_key_is_swept(swept_keys, base_key)) s << "*"; else s << v;
    };

    s << "src=" << rad_source_string;
    str("srcdata", rad_source_data_string);
    num("E", rad_particle_energy_double);
    // The effective mode for this run, not the tick: it is forced to 4pi for a
    // nuclei source, and two runs that emitted over the same solid angle must
    // hash alike (see read_sim_params_from_gui()).
    s << "|emit=" << emit_2pi_status_string;
    // srcPosX is not here: it has no control of its own and is always 0 (see
    // source_pos_x_double), so it would only ever contribute a constant.
    num("srcPosY", source_pos_y_double);
    num("srcPosZ", source_pos_z_double);
    s << "|evts=" << no_of_events_string;

    // Detector 1 under the original key names (empty prefix), then 2..N with
    // theirs. The count is written only when there is more than one detector,
    // which is what keeps a single-detector string unchanged.
    if (det_runs.size() > 1) s << "|ndet=" << det_runs.size();

    for (size_t i = 0; i < det_runs.size(); ++i)
    {
        const DetectorRun& d = det_runs[i];
        const std::string p = (i == 0) ? std::string() : "d" + std::to_string(i + 1); // "", "d2", "d3", ...

        s << "|" << p << "shape=" << d.shape_string;
        str_det(p, "mat", d.mat_string, (int)i);
        s << "|" << p << "innR=" << d.inner_radius
          << "|" << p << "outR=" << d.outer_radius;
        num_det(p, "len", d.length, (int)i);
        num_det(p, "srcDis", d.source_dis, (int)i);
        s << "|" << p << "ang=" << d.angle_deg;
        // Written only when non-zero, so a run entirely in the old zx plane
        // hashes exactly as it did before there was an azimuth at all.
        if (d.azimuth_deg != 0.0) s << "|" << p << "azi=" << d.azimuth_deg;
        // Same for the roll, and for the same reason.
        if (d.roll_deg != 0.0) s << "|" << p << "roll=" << d.roll_deg;
        s << "|" << p << "al=" << (d.al_cover_on ? 1 : 0)
          << "|" << p << "alThick=" << d.al_curved_thickness
          << "|" << p << "alGap=" << d.al_gap;
        // Written only when they differ from the casing this program could
        // describe before - one aluminium thickness throughout - so a run set
        // up the old way hashes exactly as it did then.
        if (d.al_front_thickness != d.al_curved_thickness)
            s << "|" << p << "alFrontThick=" << d.al_front_thickness;
        if (d.al_curved_material_int != 1) s << "|" << p << "alCurvedMat=" << d.al_curved_mat_string;
        if (d.al_front_material_int  != 1) s << "|" << p << "alFrontMat="  << d.al_front_mat_string;
    }

    s << "|plst=" << (plastic_cover_on ? 1 : 0)
      << "|plstDia=" << plastic_dia_double
      << "|plstThick=" << plastic_thickness_double;

    s << "|ladder=" << (target_ladder_on ? 1 : 0)
      << "|ladderMat=" << target_ladder_material_string
      << "|ladderSide=" << target_ladder_side_double
      << "|ladderHole=" << target_ladder_hole_dia_double
      << "|ladderThick=" << target_ladder_thickness_double;

    s << "|wall=" << (wall_disc_on ? 1 : 0)
      << "|wallMat=" << wall_material_string
      << "|wallThick=" << wall_thickness_double
      << "|wallRad=" << wall_radius_double
      << "|wallDist=" << wall_distance_double;

    s << "|table=" << (table_on ? 1 : 0)
      << "|tableLen=" << table_length_double
      << "|tableBrd=" << table_breadth_double
      << "|tableHt=" << table_height_double
      << "|tableX=" << table_pos_x_double
      << "|tableY=" << table_pos_y_double
      << "|tableZ=" << table_pos_z_double;

    return TString(s.str());
}

// 6 hex characters of an FNV-1a hash of a canonical string (from
// canonical_param_string() for one run, or that plus the sweep definition for a
// batch). Plain FNV-1a rather than a ROOT/system hash so the tag is
// reproducible across ROOT versions and machines - the same parameters always
// give the same tag, which is what makes it useful for spotting a repeat of an
// earlier run.
//
// 24 bits is ~16.7 million values: at a few thousand exported spectra the odds
// of two different configurations colliding are ~1e-4, and a collision is
// harmless anyway - the _002 suffix from unique_export_stem() keeps the files
// apart, and the parameter block inside each file is the authoritative record.
TString MyMainFrame::param_hash_tag(const TString& canonical) const
{
    uint64_t h = 14695981039346656037ULL; // FNV offset basis
    for (Ssiz_t i = 0; i < canonical.Length(); ++i)
    {
        h ^= (uint64_t)(unsigned char)canonical[i];
        h *= 1099511628211ULL; // FNV prime
    }

    return TString::Format("%06x", (unsigned int)(h & 0xFFFFFFULL));
}

// The full parameter set written into the exported .ascii, as ".gset" key =
// value lines behind a "#| " marker. Every line starts with '#' so gnuplot,
// numpy.loadtxt and ROOT all skip the block as a comment, and the distinct
// "#| " (rather than plain "# ") means the block can be lifted back out into a
// loadable settings file without dragging the surrounding prose with it:
//
//   sed -n 's/^#| //p' spectrum.ascii > run.gset     # then use Load Settings
//
// Values come from the *_double/*_string members, not from the widgets, which
// matters during a batch: the swept quantity only ever exists in the members,
// the GUI entry still shows the value the user typed. Since the members hold
// fixed units, the unit keys are written to match them (in/cm/mm) rather than
// whatever the GUI selectors were on, and det_diameter_mode is written as 0
// because the radii here are already radii. wall_distance is converted cm->mm
// because it shares wall_unit with wall_radius, which is in mm.
void MyMainFrame::write_param_block(std::ostream& out) const
{
    const char* p = "#| "; // marker; see the sed recipe above

    out << p << "[Run settings]" << endl;
    out << p << "no_of_events = " << no_of_events_string << endl;
    out << p << "no_of_threads = " << no_of_threads_int << endl;
    // The seed this run used. Written under a different key from the
    // .gset's random_seed on purpose: loading the block back must not pin
    // every later run to this one seed. Type it into the Seed entry to
    // repeat the run.
    out << p << "random_seed_used = " << run_seed_string << endl;
    out << p << endl;

    out << p << "[Radiation source]" << endl;
    out << p << "rad_source = " << rad_source_string << endl;
    // One run means one isotope even when several were ticked (a selection
    // batch runs them one at a time), so this lists exactly the one used.
    out << p << "isotopes = " << (rad_source_string == "rad_nuclei" ? rad_source_data_string : TString("")) << endl;
    out << p << "particle_energy_keV = " << rad_particle_energy_double << endl;
    out << p << "emit_2pi = " << (emit_2pi_status_string == "emit_2pi" ? 1 : 0) << endl;
    out << p << "source_pos_y = " << source_pos_y_double << endl;
    out << p << "source_pos_z = " << source_pos_z_double << endl;
    out << p << "source_pos_unit = mm" << endl;
    out << p << endl;

    // One section per detector. Detector 1 writes the unprefixed keys the
    // single-detector file has always used, so an old reader (and a hand-eye
    // scan) finds what it expects and a one-detector block is unchanged;
    // detectors 2..N use the "det<k>_" keys load_settings_button_clicked()
    // reads back. Its own aluminium casing goes in the same section as the
    // rest of its geometry - there is one casing per detector, so a single
    // [Aluminium casing] section could only describe the first.
    out << p << "[Detector]" << endl;
    out << p << "no_of_detectors = " << det_runs.size() << endl;
    out << p << endl;

    for (size_t i = 0; i < det_runs.size(); ++i)
    {
        const DetectorRun& d = det_runs[i];
        const TString k = (i == 0) ? TString() : TString::Format("det%d_", (int)i + 1);

        out << p << "[Detector " << (i + 1) << "]" << endl;
        out << p << k << "det_shape = " << d.shape_string << endl;
        out << p << k << "det_materials = " << material_table[d.mat_int - 1].name << endl;
        // The radii here are already radii, whatever the entry was showing.
        out << p << k << "det_diameter_mode = 0" << endl;
        out << p << k << "det_inner_radius = " << d.inner_radius << endl;
        out << p << k << "det_outer_radius = " << d.outer_radius << endl;
        out << p << k << "det_radius_unit = in" << endl;
        out << p << k << "det_length = " << d.length << endl;
        out << p << k << "det_source_distance = " << d.source_dis << endl;
        out << p << k << "det_source_distance_unit = cm" << endl;
        out << p << k << "det_angle_deg = " << d.angle_deg << endl;
        out << p << k << "det_azimuth_deg = " << d.azimuth_deg << endl;
        out << p << k << "det_roll_deg = " << d.roll_deg << endl;
        out << p << k << "al_cover = " << (d.al_cover_on ? 1 : 0) << endl;
        out << p << k << "al_curved_material = " << cover_material_gset_name(d.al_curved_material_int) << endl;
        out << p << k << "al_curved_thickness = " << d.al_curved_thickness << endl;
        out << p << k << "al_front_material = " << cover_material_gset_name(d.al_front_material_int) << endl;
        out << p << k << "al_front_thickness = " << d.al_front_thickness << endl;
        out << p << k << "al_gap = " << d.al_gap << endl;
        out << p << k << "al_unit = mm" << endl;
        out << p << endl;
    }

    out << p << "[Plastic cover]" << endl;
    out << p << "plastic_cover = " << (plastic_cover_on ? 1 : 0) << endl;
    out << p << "plastic_diameter = " << plastic_dia_double << endl;
    out << p << "plastic_thickness = " << plastic_thickness_double << endl;
    out << p << "plastic_unit = mm" << endl;
    out << p << endl;

    const char* target_ladder_material_ids[3] = {"copper", "aluminium", "tantalum"};
    out << p << "[Target ladder]" << endl;
    out << p << "target_ladder = " << (target_ladder_on ? 1 : 0) << endl;
    out << p << "target_ladder_material = " << target_ladder_material_ids[target_ladder_material_int - 1] << endl;
    out << p << "target_ladder_side = " << target_ladder_side_double << endl;
    out << p << "target_ladder_hole_dia = " << target_ladder_hole_dia_double << endl;
    out << p << "target_ladder_thickness = " << target_ladder_thickness_double << endl;
    out << p << "target_ladder_unit = mm" << endl;
    out << p << endl;

    out << p << "[Chamber wall]" << endl;
    out << p << "wall_disc = " << (wall_disc_on ? 1 : 0) << endl;
    out << p << "wall_material = " << (wall_material_int == 2 ? "aluminium" : "steel") << endl;
    out << p << "wall_thickness = " << wall_thickness_double << endl;
    out << p << "wall_radius = " << wall_radius_double << endl;
    out << p << "wall_unit = mm" << endl;
    out << p << "wall_distance = " << wall_distance_double * 10.0 << endl; // cm -> mm, shares wall_unit with wall_radius
    out << p << endl;

    // The table's six lengths are already in mm (read_sim_params_from_gui()
    // converts both of its rows there), so unlike wall_distance above neither
    // of the two unit lines needs the values rescaling to match it.
    out << p << "[Wooden table]" << endl;
    out << p << "table = " << (table_on ? 1 : 0) << endl;
    out << p << "table_length = " << table_length_double << endl;
    out << p << "table_breadth = " << table_breadth_double << endl;
    out << p << "table_height = " << table_height_double << endl;
    out << p << "table_unit = mm" << endl;
    out << p << "table_pos_x = " << table_pos_x_double << endl;
    out << p << "table_pos_y = " << table_pos_y_double << endl;
    out << p << "table_pos_z = " << table_pos_z_double << endl;
    out << p << "table_pos_unit = mm" << endl;
    out << p << endl;

    // A single exported spectrum is one concrete run, so it loads back as a
    // plain (non-batch) configuration whatever produced it.
    out << p << "[Batch mode]" << endl;
    out << p << "batch_mode = 0" << endl;
}

// First free "<stem>", "<stem>_002", "<stem>_003", ... in dir - an existing
// file is never overwritten. Same parameters give the same stem (the hash tag
// is a function of them), so the suffix is what separates a deliberate repeat
// of an identical run from the original: same physics, different statistics.
// After _999 the stem falls back to a timestamp suffix, which cannot collide
// short of two exports inside the same second.
TString MyMainFrame::unique_export_stem(const TString& dir, const TString& stem, const TString& ext) const
{
    // AccessPathName returns kTRUE (nonzero) when the path does NOT exist.
    if (gSystem->AccessPathName((dir + stem + ext).Data()))
        return stem;

    for (int n = 2; n <= 999; ++n)
    {
        TString candidate = stem + TString::Format("_%03d", n);
        if (gSystem->AccessPathName((dir + candidate + ext).Data()))
            return candidate;
    }

    TDatime now; // GetDate() is YYYYMMDD, GetTime() HHMMSS - no spaces or colons
    return stem + TString::Format("_%d_%06d", now.GetDate(), now.GetTime()); // last resort, see above
}

// The batch summary's filename stem, built on the same five-parameters-plus-hash
// plan as build_spec_filename() - it had the same problem, spelling every
// parameter out and reaching ~200 characters.
//
// A summary describes a whole sweep rather than one run, so each slot whose
// quantity the batch varies carries that quantity's short tag instead of the
// first run's value: "Esweep"/"Dsweep"/"Lsweep" from the batch_quantities table,
// or "isoBatch"/"matBatch" for a selection batch over the isotope and material
// pickers. swept_keys drives both that substitution and the masking inside
// canonical_param_string(), so every run of one sweep hashes identically and
// the tag identifies the batch, not its first step. sweep_def (the quantity,
// range and run count) goes into the hash too - the same geometry swept over
// two different ranges is two different batches.
//
// Called from run_sim_button_clicked() on the first run of a batch, off the
// members read_sim_params_from_gui() populated for that run.
TString MyMainFrame::build_batch_summary_stem(const TString& swept_keys, const TString& sweep_def) const
{
    TString short_source_tag = (rad_source_string == "rad_nuclei") ? "nuc"
                              : (rad_source_string == "rad_gamma")  ? "g"
                              : (rad_source_string == "rad_proton") ? "p"
                              : (rad_source_string == "rad_neutron")? "n"
                                                                    : rad_source_string;
    TString short_shape_tag  = find_shape(det_shape_string.Data())->short_tag;

    auto fmt2 = [](double v) {
        ostringstream oss;
        oss << std::fixed << std::setprecision(2) << v;
        return TString(oss.str());
    };

    // Same slots, in the same order, as build_spec_filename().
    TString source_tag = param_key_is_swept(swept_keys, "srcdata")  ? TString("isoBatch")
                       : param_key_is_swept(swept_keys, "E")        ? TString("Esweep")
                       : param_key_is_swept(swept_keys, "srcPosY")  ? TString("SYsweep")
                       : param_key_is_swept(swept_keys, "srcPosZ")  ? TString("SZsweep")
                       : (rad_source_string == "rad_nuclei")        ? rad_source_data_string
                       : short_source_tag + TString::Format("%.0f", rad_particle_energy_double);

    TString mat_tag = param_key_is_swept(swept_keys, "mat") ? TString("matBatch") : det_mat_string;

    TString size_tag = fmt2(det_outer_radius_double) + "x"
                     + (param_key_is_swept(swept_keys, "len") ? TString("Lsweep") : fmt2(det_length_double) + "in");

    // Unlike the per-spectrum name this is the plain source-to-detector-CENTRE
    // distance: a sweep's rows are keyed by exactly that value (it is what the
    // summary's SourceDistance column reports), so a face-corrected number in
    // the filename would not match the table underneath it.
    TString dist_tag = param_key_is_swept(swept_keys, "srcDis")
                      ? TString("Dsweep")
                      : fmt2(det_source_dis_double) + "cm";

    // Same reason as build_spec_filename(): the named slots describe detector
    // 1, and the count says how many there were in total.
    TString detector_count_tag = (no_of_detectors_int > 1)
                                ? TString::Format("_x%ddet", no_of_detectors_int)
                                : TString();

    return source_tag + "_"
         + mat_tag + "_"
         + short_shape_tag + "_"
         + size_tag + "_"
         + dist_tag
         + detector_count_tag + "_"
         + param_hash_tag(canonical_param_string(swept_keys) + "|" + sweep_def)
         + "_batch";
}
