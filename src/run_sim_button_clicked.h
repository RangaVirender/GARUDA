#pragma once
#include <cmath>
#include <vector>
#include <utility>
#include <fstream>
#include "class_declarations.h"
#include "TDatime.h" // batch start timestamp

void MyMainFrame::run_sim_button_clicked()
{
   // While a run (single or one batch step) is in flight, this button is the
   // Stop button: kill the sim process directly rather than waiting for it
   // to finish, and additionally halt the sweep if a batch is running.
   if (sim_running)
   {
       if (batch_running)
       {
           batch_stop_requested = true;
           cout << "\033[33m" << "Stop requested... batch will halt after the current run." << "\033[0m" << endl;
       }
       stop_running_sim();
       return;
   }

   // Checked once here rather than per-run inside run_single_sim(): both
   // rules (inner<outer radius, batch min/max/step) are static across an
   // entire batch, and the step/range check specifically has to happen
   // before no_of_batch_steps below is computed from it.
   if (!validate_config()) return;

   bool batch_mode_on = (batch_mode_checkbox->GetState() == kButtonDown);

   // The isotope and material pickers are multi-select: with two or more
   // ticked boxes in either, Run does one simulation per ticked combination
   // (a "selection batch" over isotopes x materials). The sweep-batch
   // checkbox is disabled by rad_source_selected() in that case, so the two
   // batch kinds never mix. Isotopes only vary for the nuclei source; for
   // beam sources the isotope id is 0 (unused).
   std::vector<int> ticked_isotope_ids;
   if (radio_group_selected(rad_source_rbtn, 4) == 1)
       for (int i = 0; i < no_of_isotopes; ++i)
           if (rad_nuclei_cbtn[i]->IsOn()) ticked_isotope_ids.push_back(i + 1);
   if (ticked_isotope_ids.empty()) ticked_isotope_ids.push_back(0);

   std::vector<int> ticked_material_ids;
   for (int i = 0; i < no_of_materials; ++i)
       if (det_mat_cbtn[i]->IsOn()) ticked_material_ids.push_back(i + 1);
   if (ticked_material_ids.empty()) ticked_material_ids.push_back(1);

   bool material_batch = (ticked_material_ids.size() > 1);

   // One (isotope id, material id) pair per run, materials as the outer loop.
   std::vector<std::pair<int,int>> batch_combo_ids;
   for (size_t m = 0; m < ticked_material_ids.size(); ++m)
       for (size_t i = 0; i < ticked_isotope_ids.size(); ++i)
           batch_combo_ids.push_back(std::make_pair(ticked_isotope_ids[i], ticked_material_ids[m]));

   bool selection_batch = (batch_combo_ids.size() > 1);

   if (!batch_mode_on && !selection_batch)
   {
       run_single_sim(false, 0.0);
       return;
   }

   bool batch_sweep_isotope = selection_batch;
   const BatchQuantityDef* swept_quantity = (batch_mode_on && !selection_batch)
                                           ? find_batch_quantity(batch_quantity_int)
                                           : nullptr;
   // Which numeric quantity is being swept no longer needs unpacking into a
   // flag each: the batch-summary filename and hash take the swept quantity's
   // own canonical_key/short_tag straight from the batch_quantities table
   // (build_batch_summary_stem()).

   // How many gamma-line column triples (Energy/Absolute/Intrinsic
   // efficiency) the summary needs: a radioactive source can emit several
   // lines, and a selection batch can tick several isotopes with different
   // line counts, so the widest one sets the column count for every row -
   // rows from a narrower isotope just pad the extra triples with zeroes
   // (find_isotope() below matches export_spec_button_clicked()'s per-run
   // lookup). A beam source (or an isotope with no table entry) is one line.
   bool nuclei_selected = (radio_group_selected(rad_source_rbtn, 4) == 1);
   int max_peak_columns = 1;
   if (nuclei_selected)
   {
       max_peak_columns = 0;
       for (int iso_id : ticked_isotope_ids)
           max_peak_columns = std::max(max_peak_columns,
               (iso_id >= 1 && iso_id <= no_of_isotopes_table)
                   ? (int)isotope_table[iso_id - 1].peaks.size() : 1);
       if (max_peak_columns == 0) max_peak_columns = 1;
   }

   // Sweep values are entered in the unit selected next to the swept field.
   TString batch_unit_string   = swept_quantity ? batch_quantity_unit(*swept_quantity) : "";
   TString batch_quantity_name = swept_quantity ? swept_quantity->log_name : "isotope";

   double batch_min_double  = 0.0;
   double batch_max_double  = 0.0;
   double batch_step_double = 0.0;
   int no_of_batch_steps    = 0;

   if (batch_sweep_isotope)
   {
       // One run per ticked isotope x material combination; the ids are taken
       // from batch_combo_ids. Min/max/step don't apply.
       no_of_batch_steps = (int)batch_combo_ids.size();

       cout << "\033[33m" << "Batch mode: running " << no_of_batch_steps
            << " simulation(s), one per selected isotope/material combination" << "\033[0m" << endl;
   }
   else
   {
       // The same min/max/step entries are reused for the three numeric
       // sweepable quantities (see update_batch_ui_state()), so just read
       // them directly.
       batch_min_double  = batch_min_entry->GetNumber();
       batch_max_double  = batch_max_entry->GetNumber();
       batch_step_double = batch_step_entry->GetNumber();

       // step > 0 and min <= max already verified by validate_config() above.
       no_of_batch_steps = (int)std::floor((batch_max_double - batch_min_double) / batch_step_double + 1e-9) + 1;

       cout << "\033[33m" << "Batch mode: running " << no_of_batch_steps << " simulation(s), sweeping "
            << batch_quantity_name << " from " << batch_min_double << " to " << batch_max_double
            << " " << batch_unit_string << " in steps of " << batch_step_double << " " << batch_unit_string
            << "\033[0m" << endl;
   }

   batch_stop_requested = false;
   batch_running = true;
   update_run_sim_button_mode(); // run_sim_button becomes "Stop Batch" for the sweep
   batch_summary_file_name_string = "";

   // Per-line rows, buffered while the batch runs and written out as
   // separate tables (one per gamma line) once it finishes - see the
   // comment above max_peak_columns for why the line count can be more than
   // one. Keeping them out of the main table (written live, per step, below)
   // is what keeps that table's width fixed regardless of how many lines the
   // isotopes involved carry.
   std::vector<std::vector<TString>> batch_line_rows(max_peak_columns);
   // Each line's own energy, so its table can be labeled by the gamma energy
   // itself (e.g. "661.7 keV") rather than an opaque line index - taken from
   // the first row filed under that line (a selection batch mixing isotopes
   // with different energies at the same line position is the one case
   // this label is only representative, not exact for every row; the
   // per-row Energy(keV) column is exact regardless).
   std::vector<double> batch_line_energy_kev(max_peak_columns, 0.0);

   for (int batch_step_index = 0; batch_step_index < no_of_batch_steps; ++batch_step_index)
   {
       if (batch_stop_requested)
       {
           cout << "\033[33m" << "Batch stopped by user before run " << (batch_step_index + 1)
                << "/" << no_of_batch_steps << "." << "\033[0m" << endl;
           break;
       }

       double batch_value_double = batch_sweep_isotope
                                 ? (double)(batch_step_index + 1)
                                 : batch_min_double + batch_step_index * batch_step_double;

       if (batch_sweep_isotope)
           cout << "\033[33m" << "Batch run " << (batch_step_index + 1) << "/" << no_of_batch_steps
                << " -- isotope/material combination" << "\033[0m" << endl;
       else
           cout << "\033[33m" << "Batch run " << (batch_step_index + 1) << "/" << no_of_batch_steps
                << " -- " << batch_quantity_name << " = " << batch_value_double << " " << batch_unit_string
                << "\033[0m" << endl;

       // For a selection batch the isotope/material ids are passed explicitly
       // and the numeric batch_mode_on flag stays off - otherwise
       // run_single_sim would feed the batch value into whatever numeric
       // quantity batch_quantity_int happens to point at.
       if (!run_single_sim(!batch_sweep_isotope, batch_value_double,
                           batch_sweep_isotope ? batch_combo_ids[batch_step_index].first : 0,
                           batch_sweep_isotope ? batch_combo_ids[batch_step_index].second : 0))
       {
           cout << "\033[31m" << "ERROR: Batch run failed at " << batch_quantity_name << " " << batch_value_double
                << " " << batch_unit_string << ". Stopping batch." << "\033[0m" << endl;
           break;
       }

       if (batch_stop_requested)
       {
           cout << "\033[33m" << "Batch stopped by user after run " << (batch_step_index + 1)
                << "/" << no_of_batch_steps << "." << "\033[0m" << endl;
           break;
       }

       plot_spec_button_clicked();
       export_spec_button_clicked();

       if (batch_summary_file_name_string == "")
       {
           // The parameters this batch varies across its runs, named by their
           // canonical_param_string() keys. They are masked out of the summary's
           // hash and stood in for in its filename (build_batch_summary_stem()),
           // so the name describes the sweep rather than this first step - and
           // so a run's own value stays where it belongs, in the columns below.
           // A selection batch varies the isotope and/or the material picker;
           // the sweep batches vary one numeric quantity from batch_quantities.
           TString swept_keys;
           if (batch_sweep_isotope)
           {
               if (ticked_isotope_ids.size() > 1) swept_keys = "srcdata";
               if (material_batch) swept_keys += (swept_keys.IsNull() ? "" : ",") + TString("mat");
           }
           else
               swept_keys = swept_quantity->canonical_key;

           // Two sweeps over the same geometry but different ranges are
           // different batches, so the range goes into the hash alongside the
           // masked parameters.
           TString sweep_def = batch_sweep_isotope
                             ? TString::Format("sweep=selection|runs=%d", no_of_batch_steps)
                             : TString::Format("sweep=%s|min=%.4f|max=%.4f|step=%.4f|runs=%d",
                                               swept_quantity->gset_id, batch_min_double,
                                               batch_max_double, batch_step_double, no_of_batch_steps);

           // Never overwrite an earlier batch's summary either: an identical
           // sweep re-run gets _002, _003, ... - same reason as the spectra
           // (see unique_export_stem()).
           const TString export_dir = "exported_spectra/";
           gSystem->mkdir(export_dir.Data(), kTRUE); // no-op if it already exists
           batch_summary_file_name_string =
               unique_export_stem(export_dir, build_batch_summary_stem(swept_keys, sweep_def), ".txt") + ".txt";

           ofstream summaryHeaderFile((export_dir + batch_summary_file_name_string).Data());
           if (summaryHeaderFile.is_open())
           {
               TDatime batch_start_time;
               summaryHeaderFile << "# ==== GARUDA batch summary ====" << endl;
               summaryHeaderFile << "# Started: " << batch_start_time.AsSQLString() << endl;
               summaryHeaderFile << "# File: " << batch_summary_file_name_string << endl;
               summaryHeaderFile << "# Runs: " << no_of_batch_steps << endl;
               summaryHeaderFile << "# Sweeping: " << batch_quantity_name;
               if (!batch_sweep_isotope)
                   summaryHeaderFile << " from " << batch_min_double << " to " << batch_max_double
                                     << " " << batch_unit_string << " in steps of " << batch_step_double
                                     << " " << batch_unit_string;
               summaryHeaderFile << endl;
               summaryHeaderFile << "#" << endl;

               // Every parameter, from the batch's FIRST run - the swept ones
               // change row by row and are reported in the columns below. Same
               // "#| " block as the exported spectra, so it lifts back out into
               // a loadable settings file:
               //   sed -n 's/^#| //p' <this file> > run.gset
               summaryHeaderFile << "# ---- Full parameter block (first run of the batch) ----" << endl;
               summaryHeaderFile << "# The swept parameter(s) below vary row by row - see the columns." << endl;
               summaryHeaderFile << "# Recover a loadable .gset from it with:" << endl;
               summaryHeaderFile << "#   sed -n 's/^#| //p' <this file> > run.gset" << endl;
               write_param_block(summaryHeaderFile);
               summaryHeaderFile << "#" << endl;

               // One row per detector per run, hence the Detector column: with
               // several detectors a run has several sets of efficiencies, and
               // they belong in separate rows rather than in ever more columns
               // (which would change the column count with the detector count
               // and break any script reading the file).
               //
               // Both the absolute efficiencies (per decay) and the intrinsic
               // ones (absolute divided by the detector's geometric fraction,
               // i.e. per photon that reached the face) are reported, the same
               // pair the .ascii headers and the Information panel carry. The
               // geometric fraction they were divided by is reported too, so a
               // reader can convert either way without re-deriving the solid
               // angle from the geometry columns.
               //
               // Swept_... names and carries whatever quantity this batch
               // actually varies, with its unit in the header - the fixed
               // columns to its left (source distance, detector length) only
               // cover three of the five sweepable quantities, so a source
               // Y/Z sweep would otherwise leave no column showing what
               // changed row by row. A selection batch's "quantity" is the
               // ticked isotope/material combination itself, already named by
               // the Energy_keV_or_Isotope/Material columns, so this just
               // carries each row's 1-based combination number.
               //
               // A radioactive source can emit several gamma lines; rather
               // than widen this table with one Energy/Absolute/Intrinsic
               // triple per line (LineN_...), each line gets its own table,
               // appended after the batch finishes (see batch_line_rows and
               // the writing loop below the main batch loop).
               TString swept_col_header = batch_sweep_isotope
                   ? TString("Swept_selection_index")
                   : TString::Format("Swept_%s(%s)", swept_quantity->gset_id, batch_unit_string.Data());

               summaryHeaderFile << "# Detector\tEnergy_keV_or_Isotope\tMaterial\tSourceDistance(cm)\tDetectorLength(in)"
                                    "\t" << swept_col_header <<
                                    "\tGeometric_fraction(Omega/4pi)"
                                    "\tAbsolute_total_efficiency(%)\tIntrinsic_total_efficiency(%)";
               summaryHeaderFile << endl;
               summaryHeaderFile.close();
           }
       }

       // One row per detector. rad_source_data_string is the run's, and each
       // detector's own material/distance/length are reported alongside its
       // efficiencies - so all the columns stay meaningful whichever quantity
       // was swept (length is fixed but still reported during an energy sweep)
       // and whichever detector the sweep drove.
       ofstream summaryFile((TString("exported_spectra/") + batch_summary_file_name_string).Data(), ios::app);
       if (summaryFile.is_open())
       {
           for (size_t k = 0; k < det_runs.size(); ++k)
           {
               // The efficiencies come from the export that just ran; if it
               // wrote fewer entries than there are detectors (a failed file),
               // report zeroes rather than reading past the end.
               const double total_eff     = (k < last_absolute_det_eff_double.size())
                                          ? last_absolute_det_eff_double[k] : 0.0;
               const double int_total_eff     = (k < last_intrinsic_det_eff_double.size())
                                              ? last_intrinsic_det_eff_double[k] : 0.0;
               const double geom_frac         = (k < last_geom_frac_double.size())
                                              ? last_geom_frac_double[k] : 0.0;
               // This detector's per-gamma-line efficiencies, in the same
               // order as last_run_peaks.
               const std::vector<double> peak_abs_eff = (k < last_absolute_peak_eff_double.size())
                                                       ? last_absolute_peak_eff_double[k] : std::vector<double>();
               const std::vector<double> peak_int_eff = (k < last_intrinsic_peak_eff_double.size())
                                                       ? last_intrinsic_peak_eff_double[k] : std::vector<double>();

               summaryFile << (k + 1) << "\t"
                           << rad_source_data_string << "\t"
                           << det_runs[k].mat_string << "\t"
                           << det_runs[k].source_dis << "\t"
                           << det_runs[k].length << "\t"
                           << batch_value_double << "\t"
                           << geom_frac << "\t"
                           << total_eff << "\t"
                           << int_total_eff << endl;

               // This detector's own lines only - an isotope with fewer
               // lines than the batch's widest one just doesn't add a row to
               // that line's table, rather than padding one with zeroes.
               const int this_run_lines = (int)last_run_peaks.size();
               for (int p = 0; p < this_run_lines && p < max_peak_columns; ++p)
               {
                   const double e_kev   = last_run_peaks[p].e_kev;
                   const double abs_eff = (p < (int)peak_abs_eff.size()) ? peak_abs_eff[p] : 0.0;
                   const double int_eff = (p < (int)peak_int_eff.size()) ? peak_int_eff[p] : 0.0;
                   if (batch_line_rows[p].empty()) batch_line_energy_kev[p] = e_kev;
                   batch_line_rows[p].push_back(TString::Format(
                       "%d\t%s\t%s\t%g\t%g\t%g\t%g\t%g\t%g",
                       (int)(k + 1), rad_source_data_string.Data(), det_runs[k].mat_string.Data(),
                       det_runs[k].source_dis, det_runs[k].length, batch_value_double,
                       e_kev, abs_eff, int_eff));
               }
           }
           summaryFile.close();
       }
   }

   // One table per gamma line, appended after the main (fixed-width) table
   // above - avoids a table that widens with every extra line an isotope in
   // the batch happens to carry.
   if (batch_summary_file_name_string != "")
   {
       ofstream summaryFile((TString("exported_spectra/") + batch_summary_file_name_string).Data(), ios::app);
       if (summaryFile.is_open())
       {
           for (int p = 0; p < max_peak_columns; ++p)
           {
               if (batch_line_rows[p].empty()) continue;

               summaryFile << "#" << endl;
               summaryFile << "# ---- " << batch_line_energy_kev[p] << " keV ----" << endl;
               summaryFile << "# Detector\tEnergy_keV_or_Isotope\tMaterial\tSourceDistance(cm)\tDetectorLength(in)"
                              "\tSwept_value\tEnergy(keV)\tAbsolute_efficiency(%)\tIntrinsic_efficiency(%)" << endl;
               for (const TString &row : batch_line_rows[p])
                   summaryFile << row << endl;
           }
           summaryFile.close();
       }
   }

   batch_running = false;
   batch_stop_requested = false;
   update_run_sim_button_mode(); // back to "Run Simulation"

   cout << "\033[33m" << "Batch mode finished..." << "\033[0m" << endl;

   return;
}

// Runs a single simulation (one standalone run, or one step of a batch): read
// the GUI into params, assemble the spectrum filename and sim command line
// from them, then launch and wait for the sim executable. See
// read_sim_params_from_gui.h/build_spec_filename.h/build_sim_exe_command.h/
// launch_and_wait_for_sim.h for the four stages in order.
bool MyMainFrame::run_single_sim(bool batch_mode_on, double batch_value_double, int isotope_id, int material_id)
{
   gSystem->Exec("cd src/build && rm -rf *.root");

   // Set before disable_everything() (same reason batch_running already is
   // by this point during a batch step): that function only leaves
   // run_sim_button clickable when sim_running is already true, so it has
   // to be set first or the Stop button would be disabled the instant it
   // was needed.
   sim_running = true;
   sim_stop_requested = false;

   status_label->SetText("  Working...  ");
   status_label->SetTextColor(kOrange + 7);

   disable_everything();
   update_run_sim_button_mode(); // run_sim_button becomes the Stop button

   // Flush pending GUI updates so the "Working..." label and Stop button
   // are actually painted before the sim launches below.
   gClient->ProcessEventsFor(this);

   read_sim_params_from_gui(batch_mode_on, batch_value_double, isotope_id, material_id);

   spec_file_name_string = build_spec_filename();
   TString exe_command = build_sim_exe_command();

   // Empty is build_sim_exe_command()'s sentinel for "refused to build an
   // unsafe command" (see has_unsafe_shell_chars() there) - mirror
   // launch_and_wait_for_sim()'s own exit paths rather than handing an empty
   // command to it.
   if (exe_command.IsNull())
   {
       sim_running = false;
       status_label->SetText("ERROR!");
       enable_everything();
       update_run_sim_button_mode();
       return false;
   }

   return launch_and_wait_for_sim(exe_command);
}
