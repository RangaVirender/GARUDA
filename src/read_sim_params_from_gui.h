#pragma once
#include <string>
#include <random>
#include <chrono>
#include "class_declarations.h"

// Picks the seed for the run about to start and shows it in the Run setup
// frame. A positive value in the seed entry is used as given (to repeat a
// run); 0 means a new seed, drawn from the OS entropy source mixed with the
// clock, so every run - each step of a batch included - gets independent
// events. The seed is chosen here rather than left to the sim so the GUI
// always knows which one a run used. Kept in 1..2^31-1 so it fits a long on
// any platform and the entry can hold it.
static long choose_run_seed(long requested)
{
   if (requested > 0) return requested;
   std::random_device rd;
   const unsigned long long t = static_cast<unsigned long long>(
       std::chrono::high_resolution_clock::now().time_since_epoch().count());
   long seed = static_cast<long>(((static_cast<unsigned long long>(rd()) << 1) ^ t) & 0x7FFFFFFFULL);
   return (seed == 0) ? 1 : seed;
}

void MyMainFrame::reuse_seed_button_clicked()
{
   if (run_seed_long <= 0)
   {
       cout << "\033[33m" << "No run yet - there is no seed to reuse." << "\033[0m" << endl;
       return;
   }
   seed_entry->SetIntNumber(run_seed_long);
   cout << "\033[33m" << "Seed set to " << run_seed_long
        << " - the next run repeats it. Set the seed to 0 for a new one each run." << "\033[0m" << endl;
}

// Reads every widget relevant to a run into the *_int/*_double/*_string
// members (rad_source_string, det_shape_string, wall_distance_double, etc.) -
// build_spec_filename() and build_sim_exe_command() (run_sim_button_clicked()'s
// other two stages) both read those members back out. Invalid values are
// rejected earlier by validate_config() (run_single_sim()), so this always
// succeeds.
void MyMainFrame::read_sim_params_from_gui(bool batch_mode_on, double batch_value_double, int isotope_id, int material_id)
{
   no_of_events_int = no_of_events_entry->GetNumber();
   no_of_events_string = to_string(no_of_events_int);
   cout << "No of events: " << no_of_events_int << endl;

   // Visualisation is pointless during a batch (nobody is watching each run
   // and the viewer window would block/slow the loop), so batch runs always
   // switch it off regardless of the event count. batch_running covers every
   // batch kind (sweep and isotope batch), unlike the batch_mode_on argument.
   if(no_of_events_int > MAX_VIS_EVENTS || batch_running)
   {
        if (batch_running)
            cout << "\033[33m" << "Batch mode: switching OFF visualisation..." << "\033[0m" <<endl;
        else
        {
            cout << "\033[33m" << "No of events " << no_of_events_int << " is more than " << MAX_VIS_EVENTS << "..." << "\033[0m" <<endl;
            cout << "\033[33m" << "Switching OFF visualisation..." << "\033[0m" <<endl;
        }
        vis_mode_checkbox->SetState(kButtonUp); // Marks it as unticked
        update_vis_mode_ui_state(); // SetState() does not emit Clicked(), so grey out the axes box by hand
   }

    if(vis_mode_checkbox->GetState() == kButtonDown) //kButtonDown means the box is ticked
       {
           cout << "\033[33m" << "Visualisation ON..." << "\033[0m" << endl;
           vis_mode_string = " vis_mode_on ";
       }
    else
            {
                cout << "\033[33m" << "Visualisation OFF..." << "\033[0m" << endl;
                vis_mode_string = " vis_mode_off ";
            }

   rad_source_int = radio_group_selected(rad_source_rbtn, 4);
   switch(rad_source_int)
   {
        case 1: cout << "\033[33m" << "Selected radioactive nuclei " << "\033[0m" << endl;
           rad_source_string = "rad_nuclei";  break;
        case 2: cout << "\033[33m" << "Selected particle: Gamma " << "\033[0m" << endl;
           rad_source_string = "rad_gamma";  break;
        case 3: cout << "\033[33m" << "Selected particle: Proton " << "\033[0m" << endl;
           rad_source_string = "rad_proton";  break;
        case 4: cout << "\033[33m" << "Selected particle: Neutron " << "\033[0m" << endl;
           rad_source_string = "rad_neutron";  break;

   }

   if(rad_source_string=="rad_nuclei")
   {
        // Nuclei sources don't have a single "particle energy" (some emit
        // several gamma lines), so there is no meaningful gamma energy to
        // put here. Clear it explicitly rather than leaving whatever value
        // was left over from a previous gamma/proton/neutron run - that
        // stale value was silently used for the photopeak-bin lookup in
        // export_spec_button_clicked(), which is a bug in itself. Photopeak
        // efficiency for nuclei sources is left unset until a proper
        // per-isotope energy lookup is added.
        rad_particle_energy_double = 0.0;
        // The checkbox ids follow the array order (Cs137..Nb94) + 1, matching
        // the old combo-box entry ids the switch below expects. During an
        // isotope batch the caller passes the isotope id explicitly; a plain
        // single run (isotope_id = 0) uses the one ticked box.
        int rad_nuclei_int = isotope_id;
        if (rad_nuclei_int <= 0)
            for (int i = 0; i < no_of_isotopes; ++i)
                if (rad_nuclei_cbtn[i]->IsOn()) { rad_nuclei_int = i + 1; break; }
        if (rad_nuclei_int <= 0) rad_nuclei_int = 1;
        rad_source_data_string = isotope_table[rad_nuclei_int - 1].name;
        cout << "\033[33m" << "Selected radiative nuclei: " << rad_source_data_string << "\033[0m" << endl;
   }
   else if(rad_source_string=="rad_gamma" || rad_source_string=="rad_proton" || rad_source_string=="rad_neutron")
   {
        rad_particle_energy_double = (batch_mode_on && batch_quantity_int == 1) ? batch_value_double : particle_energy_entry->GetNumber();
        rad_source_data_string = to_string(rad_particle_energy_double);
   }

   // Half-sphere emission. Only ever applied to a beam source: for radioactive
   // nuclei the primary is the ion, which is generated at rest and decays on
   // the spot, so GPS's angular cut never reaches the gammas that are actually
   // detected (rad_source_selected() greys the tick out to say so, and
   // sim/sim.cc refuses it too). Everything downstream - the sim command line,
   // the run record and emitted_solid_angle_fraction(), which the exported
   // efficiencies divide by - reads this string, not the tick, so it is what
   // the run actually did.
   // A disabled TGButton reports kButtonDisabled and has forgotten its checked
   // flag, so only a live box may overwrite the durable preference.
   if (emit_2pi_checkbox->GetState() != kButtonDisabled)
       emit_2pi_on = (emit_2pi_checkbox->GetState() == kButtonDown);
   emit_2pi_status_string = (emit_2pi_on && rad_source_string != "rad_nuclei") ? "emit_2pi" : "emit_4pi";
   if (emit_2pi_status_string == "emit_2pi")
       cout << "\033[33m" << "Emission restricted to the 2pi half-space containing the detectors..." << "\033[0m" << endl;

   // Source position: the point GPS actually emits from, in mm - same
   // convention as the table's position. Unlike the table (and every other
   // optional piece) there is no "off means 0" fallback to apply: (0,0,0),
   // the default, already IS the origin every run used before this existed,
   // so the control is always in effect rather than gated by a checkbox. A
   // sweep of one coordinate (batch_quantity_int 4/5) drives that entry; the
   // other stays at its own value, same as a distance/length sweep leaves the
   // other detectors' entries alone.
   //
   // No X entry (see the comment on source_pos_y_entry's row in
   // class_definitions.h), so X stays fixed at the origin; build_sim_exe_
   // command() still passes it to the sim as the first of the three numbers.
   const double source_pos_unit_mm = unit_id_to_mm(source_unit_sel->GetSelected());
   source_pos_x_double = 0.0;
   source_pos_y_double = ((batch_mode_on && batch_quantity_int == 4) ? batch_value_double : source_pos_y_entry->GetNumber()) * source_pos_unit_mm;
   source_pos_z_double = ((batch_mode_on && batch_quantity_int == 5) ? batch_value_double : source_pos_z_entry->GetNumber()) * source_pos_unit_mm;
   source_pos_x_string = format_dim(source_pos_x_double);
   source_pos_y_string = format_dim(source_pos_y_double);
   source_pos_z_string = format_dim(source_pos_z_double);

   // ---- The detectors ---------------------------------------------------
   // The Detector column's widgets only ever describe the detector selected
   // there, so fold what is on screen back into that detector's record before
   // reading any of them.
   store_active_detector();

   // Each length/distance entry (and batch sweep value) is in the unit
   // selected next to it; resolve_detector() converts each detector into the
   // fixed units the sim expects - radii/length in inches, casing thickness/gap in
   // mm, source distance in cm - and applies the diameter-mode halving and the
   // batch sweep value where they belong.
   //
   // A numeric sweep (source distance, detector length) and a multi-material
   // batch drive the SELECTED detector and leave the others at their own
   // settings, which is what makes a sweep meaningful with several detectors:
   // one thing moves and the rest stay put as the reference. material_id is
   // therefore only passed to that detector.
   det_runs.clear();
   for (int i = 0; i < no_of_detectors_int; ++i)
       det_runs.push_back(resolve_detector(i, batch_mode_on, batch_value_double,
                                           ((i + 1) == active_det_int) ? material_id : 0));

   // Detector 1's values, in the members the filename, the parameter block and
   // the sim command line have always read. Everything multi-detector-aware
   // goes through det_runs instead; these stay because detector 1 is what the
   // single-detector command line arguments describe and what the spectrum
   // filename is named after.
   const DetectorRun& d1 = det_runs[0];
   det_shape_string        = d1.shape_string;
   det_inner_radius_double = d1.inner_radius;
   det_inner_radius_string = format_dim(det_inner_radius_double);
   det_outer_radius_double = d1.outer_radius;
   det_outer_radius_string = format_dim(det_outer_radius_double);
   det_length_double       = d1.length;
   det_length_string       = format_dim(det_length_double);
   det_source_dis_double   = d1.source_dis;
   det_source_dis_string   = format_dim(det_source_dis_double);
   det_angle_double        = d1.angle_deg;
   det_angle_string        = format_dim(det_angle_double);
   det_azimuth_double      = d1.azimuth_deg;
   det_azimuth_string      = format_dim(det_azimuth_double);
   det_roll_double         = d1.roll_deg;
   det_roll_string         = format_dim(det_roll_double);
   al_curved_thickness_double = d1.al_curved_thickness;
   al_curved_thickness_string = format_dim(al_curved_thickness_double);
   al_front_thickness_double  = d1.al_front_thickness;
   al_front_thickness_string  = format_dim(al_front_thickness_double);
   al_curved_material_string  = d1.al_curved_mat_string;
   al_front_material_string   = d1.al_front_mat_string;
   al_gap_double           = d1.al_gap;
   al_gap_string           = format_dim(al_gap_double);
   al_cover_status_string  = d1.al_cover_on ? "al_cover_ON" : "al_cover_OFF";
   det_mat_int             = d1.mat_int;
   det_mat_string          = d1.mat_string;

   cout << "\033[33m" << "Detectors: " << no_of_detectors_int << "\033[0m" << endl;
   for (int i = 0; i < no_of_detectors_int; ++i)
   {
       const DetectorRun& d = det_runs[i];
       cout << "\033[33m" << "  " << detector_label(i) << ": "
            << shape_table[d.shape_int - 1].name << ", " << material_table[d.mat_int - 1].name
            << ", " << d.source_dis << " cm at " << d.angle_deg << " deg"
            << (d.azimuth_deg != 0.0 ? TString::Format(", azimuth %g deg", d.azimuth_deg) : TString())
            << (d.roll_deg != 0.0 ? TString::Format(", roll %g deg", d.roll_deg) : TString())
            << (d.al_cover_on
                    ? TString::Format(", %s cover + %s front disc",
                                      cover_material_name(d.al_curved_material_int),
                                      cover_material_name(d.al_front_material_int))
                    : TString(", no casing")) << "\033[0m" << endl;
   }

   // Plastic disc dimensions are passed to the sim in mm.
   if (plastic_cover_on)
   {
       const double plastic_unit_mm = unit_id_to_mm(plastic_unit_sel->GetSelected());
       plastic_dia_double       = plastic_dia_entry->GetNumber() * plastic_unit_mm;
       plastic_thickness_double = plastic_thickness_entry->GetNumber() * plastic_unit_mm;
   }
   else
   {
       plastic_dia_double       = 0.0;
       plastic_thickness_double = 0.0;
   }
   plastic_dia_string = format_dim(plastic_dia_double);
   plastic_thickness_string = format_dim(plastic_thickness_double);

   // Target ladder: material + dimensions (mm), placed at the source position.
   target_ladder_material_int = radio_group_selected(target_ladder_material_rbtn, 3);
   target_ladder_material_string = (target_ladder_material_int == 1) ? "Cu"
                                  : (target_ladder_material_int == 2) ? "Al"
                                                                       : "Ta";

   if (target_ladder_on)
   {
       const double target_ladder_unit_mm = unit_id_to_mm(target_ladder_unit_sel->GetSelected());
       target_ladder_side_double      = target_ladder_side_entry->GetNumber()      * target_ladder_unit_mm;
       target_ladder_hole_dia_double  = target_ladder_hole_dia_entry->GetNumber()  * target_ladder_unit_mm;
       target_ladder_thickness_double = target_ladder_thickness_entry->GetNumber() * target_ladder_unit_mm;
   }
   else
   {
       target_ladder_side_double      = 0.0;
       target_ladder_hole_dia_double  = 0.0;
       target_ladder_thickness_double = 0.0;
   }
   target_ladder_side_string      = format_dim(target_ladder_side_double);
   target_ladder_hole_dia_string  = format_dim(target_ladder_hole_dia_double);
   target_ladder_thickness_string = format_dim(target_ladder_thickness_double);

   // Reaction-chamber wall discs, material + dimensions (mm), placed either
   // side of the source on the source-detector line by the sim executable.
   wall_material_int = radio_group_selected(wall_material_rbtn, 2);
   wall_material_string = (wall_material_int == 2) ? "Al" : "steel";

   if (wall_disc_on)
   {
       const double wall_unit_mm = unit_id_to_mm(wall_unit_sel->GetSelected());
       wall_thickness_double = wall_thickness_entry->GetNumber() * wall_unit_mm;
       wall_radius_double    = wall_radius_entry->GetNumber() * wall_unit_mm;
   }
   else
   {
       wall_thickness_double = 0.0;
       wall_radius_double    = 0.0;
   }
   wall_thickness_string = format_dim(wall_thickness_double);
   wall_radius_string = format_dim(wall_radius_double);

   // Wall distance from the source is passed to the sim in cm, same
   // convention as det_source_dis_string.
   if (wall_disc_on)
   {
       wall_distance_double = wall_distance_entry->GetNumber() * unit_id_to_cm(wall_unit_sel->GetSelected());
   }
   else
   {
       wall_distance_double = 0.0;
   }
   wall_distance_string = format_dim(wall_distance_double);

   // Wooden table: slab dimensions and the position of its centre, both
   // passed to the sim in mm. The two rows carry a unit selector each, so
   // they are converted separately. The position is the one geometry value
   // in the GUI that is legitimately negative or zero, so unlike the
   // dimensions it gets no "off means 0" treatment beyond the whole block
   // being ignored by the sim when the table is off.
   if (table_on)
   {
       const double table_unit_mm = unit_id_to_mm(table_unit_sel->GetSelected());
       table_length_double  = table_length_entry->GetNumber()  * table_unit_mm;
       table_breadth_double = table_breadth_entry->GetNumber() * table_unit_mm;
       table_height_double  = table_height_entry->GetNumber()  * table_unit_mm;

       const double table_pos_unit_mm = unit_id_to_mm(table_pos_unit_sel->GetSelected());
       table_pos_x_double = table_pos_x_entry->GetNumber() * table_pos_unit_mm;
       table_pos_y_double = table_pos_y_entry->GetNumber() * table_pos_unit_mm;
       table_pos_z_double = table_pos_z_entry->GetNumber() * table_pos_unit_mm;
   }
   else
   {
       table_length_double  = 0.0;
       table_breadth_double = 0.0;
       table_height_double  = 0.0;
       table_pos_x_double   = 0.0;
       table_pos_y_double   = 0.0;
       table_pos_z_double   = 0.0;
   }
   table_length_string  = format_dim(table_length_double);
   table_breadth_string = format_dim(table_breadth_double);
   table_height_string  = format_dim(table_height_double);
   table_pos_x_string   = format_dim(table_pos_x_double);
   table_pos_y_string   = format_dim(table_pos_y_double);
   table_pos_z_string   = format_dim(table_pos_z_double);

   // In 2pi mode the sim aims the emission half-space at the detectors rather
   // than nailing it to one axis (see the GPS block in sim/sim.cc), so the only
   // layout it cannot serve is one where the detectors are spread over more
   // than a hemisphere - detectors deliberately placed on opposite sides of
   // the source being the obvious case. Say so here rather than letting the
   // run get there and quietly fall back, since the fix (untick the box, or
   // accept a 4pi run) is the user's to choose.
   //
   // The mean direction is the best candidate axis: if any hemisphere holds
   // them all, that one does. Same test as emission_hemisphere_axis() in
   // sim.cc, so the two cannot disagree about whether a layout is workable.
   if (emit_2pi_status_string == "emit_2pi")
   {
       double sum_x = 0.0, sum_y = 0.0, sum_z = 0.0;
       for (int i = 0; i < no_of_detectors_int; ++i)
       {
           double dx, dy, dz;
           detector_direction(det_runs[i].angle_deg, det_runs[i].azimuth_deg, dx, dy, dz);
           sum_x += dx; sum_y += dy; sum_z += dz;
       }
       const double sum_mag = sqrt(sum_x*sum_x + sum_y*sum_y + sum_z*sum_z);

       bool one_hemisphere_holds_them_all = (sum_mag > 1e-9);
       if (one_hemisphere_holds_them_all)
           for (int i = 0; i < no_of_detectors_int; ++i)
           {
               double dx, dy, dz;
               detector_direction(det_runs[i].angle_deg, det_runs[i].azimuth_deg, dx, dy, dz);
               if ((dx*sum_x + dy*sum_y + dz*sum_z)/sum_mag <= 1e-6)
                   one_hemisphere_holds_them_all = false;
           }

       if (!one_hemisphere_holds_them_all)
           cout << "\033[31m" << "WARNING: the detectors are spread over more than a hemisphere, "
                << "so no 2pi emission direction reaches all of them - the simulation will fall "
                << "back to 4pi. Untick 'Emit into 2pi only' to silence this."
                << "\033[0m" << endl;
   }

   show_axes_status_string = (show_axes_checkbox->GetState() == kButtonDown) ? "axes_on" : "axes_off";

   no_of_threads_int = no_of_threads_entry->GetNumber();
   no_of_threads_string = to_string(no_of_threads_int);
   cout << "\033[33m" << "No of threads used for simulations:" << no_of_threads_int << "\033[0m"  << endl;

   const long requested_seed = (long)seed_entry->GetIntNumber();
   run_seed_long   = choose_run_seed(requested_seed);
   run_seed_string = TString::Format("%ld", run_seed_long);
   last_seed_label->SetText(TString::Format("Last seed: %ld%s", run_seed_long,
                                            requested_seed > 0 ? " (fixed)" : ""));
   last_seed_label->Resize(last_seed_label->GetDefaultSize());
   if (auto* row = dynamic_cast<TGCompositeFrame*>(const_cast<TGWindow*>(last_seed_label->GetParent())))
       row->Layout();
   cout << "\033[33m" << "Random seed: " << run_seed_long
        << (requested_seed > 0 ? " (fixed in Run setup)" : " (new for this run)") << "\033[0m" << endl;

   cout << "\033[33m" << "Now running simulation..." << "\033[0m" << endl;

   //text_output->AddLine("Running simulation..."); update_text_output();
}
