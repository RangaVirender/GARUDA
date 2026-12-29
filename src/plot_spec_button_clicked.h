#pragma once
#include "class_declarations.h"
#include "TTree.h"
#include "TLeaf.h"       // GetLeaf()->GetValue(); TTree.h only forward-declares it
#include "TStyle.h"      // gStyle
#include "TVirtualPad.h" // gPad
#include "TLegend.h"     // TLegend - names the two curves
#include "TLatex.h"      // TLatex - the run caption above it

// Size of the run caption on the spectrum, in pixels (TLatex font 43 is
// precision 3, so its size is a pixel count and does not follow the canvas).
// Shrunk from the first towards the second when the run description is too
// long for the width left of the right edge - a beam energy plus a compound
// material is a good deal wider than a bare isotope name.
static const double caption_size_px     = 22;
static const double caption_min_size_px = 12;
// The curve names below it, a step smaller than the caption.
static const double legend_size_px      = 18;

// One colour per detector for the overlaid spectra, in detector order. Matches
// the colours sim/sim.cc gives the crystals in the Geant4 visualisation, so a
// curve here and a crystal there are the same colour. Detector 1's raw
// spectrum stays black and its broadened one green, exactly as the
// single-detector plot has always drawn them - a one-detector plot is
// unchanged, and it is only from the second detector that colours are needed
// to tell curves apart.
static const Color_t detector_curve_colors[6] = { kBlack, kBlue, kGreen + 2, kMagenta, kCyan + 2, kOrange + 7 };

// Approximate energy resolution of a detector material, as the (a, b) pair
// spec2gauss() wants: sigma(E)^2 = a + b*E. See the same ~%FWHM@662keV figures
// quoted in the material info panel (material_table.h). Scintillators (NaI,
// LaBr3, CeBr3, BGO, LaCl3) are photostatistics-limited, so FWHM scales as
// sqrt(E) - i.e. sigma^2 is purely the b*E term. HPGe is dominated by
// electronic/charge-collection noise instead, which is roughly flat with
// energy, so its sigma^2 is purely the constant a term.
//
// Taken per detector rather than once for the run: with several detectors the
// materials generally differ, and broadening a BGO spectrum with LaBr3's
// resolution would be worse than not broadening it at all.
static void material_resolution(int mat_int, double& res_a, double& res_b)
{
    double fwhm_pct_662 = 7.0; // default/fallback: NaI
    bool flat_resolution = false;
    switch (mat_int)
    {
    case 1: fwhm_pct_662 = 7.0;  break; // NaI:Tl
    case 2: fwhm_pct_662 = 3.0;  break; // LaBr3:Ce
    case 3: fwhm_pct_662 = 4.0;  break; // CeBr3
    case 4: fwhm_pct_662 = 0.2;  flat_resolution = true; break; // HPGe
    case 5: fwhm_pct_662 = 10.0; break; // BGO
    case 6: fwhm_pct_662 = 4.0;  break; // LaCl3:Ce
    }
    const double sigma_662 = (fwhm_pct_662/100.0 * 662.0) / FWHM_TO_SIGMA;
    res_a = flat_resolution ? sigma_662*sigma_662 : 0.0;
    res_b = flat_resolution ? 0.0 : (sigma_662*sigma_662)/662.0;
}

void MyMainFrame::plot_spec_button_clicked()
{
   cout << "Checking root files..."<< endl;
   TString output_t0_root_file_exists = gSystem->GetFromPipe("cd src/build && ls | grep -x 'output_t0.root'");
    if (!output_t0_root_file_exists.IsNull())
    {
        cout << "Files found for merging! Now merging files..." << endl;  
        gSystem->Exec("cd src/build && hadd -fk404 output.root output_t*.root");
        // -f flag to overwrite the merged output file, for ZSTD compression(4), level 4
        cout << "ROOT files merged to output.root" << endl;
        
       TString remove_root_files_command = "cd src/build && rm -rf output_t*.root";   
       int remove_root_files_status = gSystem->Exec(remove_root_files_command);
        cout << "Removed files used for merging." << endl;
    } 
    else
    {
     cout << "No files found for merging." << endl;
    }
   
   cout << "Applying style..." << endl;

   gStyle->SetOptStat(0);             //dont display stats box in histogram
   gStyle->SetOptTitle(0);
   
   gStyle->SetTitleSize(0.055,"x");     //X-axis title size
   gStyle->SetTitleSize(0.055,"y");
  
   gStyle->SetLabelSize(0.055,"x");       //X-axis label size
   gStyle->SetLabelSize(0.055,"y"); 
  
   gStyle->SetTitleOffset(1.0,"x");     //X-axis title offset from axis
   gStyle->SetTitleOffset(1.1,"y");

   gStyle->SetPadTickX(1);           //ticks on both sides  
   gStyle->SetPadTickY(1);
  
   gStyle->SetLegendTextSize(0.05);    //legend text size
   gStyle->SetEndErrorSize(4);

   gStyle->SetPadLeftMargin(0.13);   //changing pad margin will alter legend boundaries
   gStyle->SetPadBottomMargin(0.13);
   gStyle->SetPadRightMargin(0.03);
   gStyle->SetPadTopMargin(0.03);

   cout << "Style applied..." << endl;

   // Free objects from any previous plot call.
   // c1 is deleted first (while histograms are still valid), then f1 which owns h1 and h1_gaus.
   if (c1)       { delete c1;         c1       = nullptr; }
   if (f1)       { f1->Close(); delete f1; f1  = nullptr; }
   h1.clear();
   h1_gaus.clear();
   h1_det_index.clear();
   // The fits belonged to the curves just dropped, and their TF1s went with
   // the canvas deleted above - so the panel must not go on showing their
   // numbers next to a different spectrum.
   last_peak_fits.clear();
   last_peak_fit_range_desc = "";
   last_peak_fit_model_desc = "";
   // No spectrum to export until the new one is built (the early returns
   // below on missing trees leave it disabled too).
   export_spec_button->SetState(kButtonDisabled);

   cout << "Now plotting spectrum..." << endl;
   f1 = new TFile("src/build/output.root","READ");
   if (!f1 || f1->IsZombie())
   {
       cout << "\033[31m" << "ERROR: Could not open src/build/output.root. Run a simulation first." << "\033[0m" << endl;
       if (f1) { delete f1; f1 = nullptr; }
       return;
   }
   // During a batch run no plot window is opened: the histograms are still
   // filled (option "goff": fill only, no graphics) because the exports need
   // them, but there is no canvas to look at between runs anyway.
   if (!batch_running)
   {
       c1 = new TCanvas("c1");
       c1->ToggleEventStatus();
   }
   TTree* t1 = (TTree*)f1->Get("Scoring");
   if (!t1)
   {
       cout << "\033[31m" << "ERROR: No simulation output found (Scoring tree missing). Run a simulation first." << "\033[0m" << endl;
       return;
   }

   TTree* t2 = (TTree*)f1->Get("simulationInfo");
   if (!t2)
   {
       cout << "\033[31m" << "ERROR: No simulation output found (simulationInfo tree missing). Run a simulation first." << "\033[0m" << endl;
       return;
   }
   t2->GetEntry(0);
   no_of_events_int = (int)t2->GetLeaf("fnoOfEvents")->GetValue();
   cout<<"no_of_events_int: "<<no_of_events_int<<endl;

   // How many detectors the FILE holds, which is what decides how many
   // spectra there are to plot - not no_of_detectors_int, which is whatever
   // the GUI currently shows and may already have been changed since the run.
   // A file written before the ntuple carried this column has no such leaf and
   // is a single-detector file.
   int no_of_detectors_in_file = 1;
   if (TLeaf* n_det_leaf = t2->GetLeaf("fnoOfDetectors"))
       no_of_detectors_in_file = (int)n_det_leaf->GetValue();
   if (no_of_detectors_in_file < 1) no_of_detectors_in_file = 1;
   if (no_of_detectors_in_file != no_of_detectors_int)
       cout << "\033[33m" << "Note: the simulation output holds " << no_of_detectors_in_file
            << " detector(s); the Detector column currently shows " << no_of_detectors_int
            << ". Plotting what the file holds." << "\033[0m" << endl;

   // How many gammas geometrically entered each detector's crystal over the
   // whole run - summed here (every detector the file holds, not just the
   // ones plotted, since the export can be asked for any of them) from the
   // sim's per-event fHit... columns (MyEventAction::AddHit(), sim/event.cc).
   // export_spec_button_clicked() divides by this instead of the old
   // on-axis solid-disc solid-angle formula to get the intrinsic efficiency -
   // a photon aimed through an annular crystal's centre bore, or at a crystal
   // that isn't square-on to the source, is counted (or not) by actually
   // simulating it rather than by a formula that could not see either.
   //
   // Branch status is toggled off/on around the read rather than left as
   // TTree::GetEntry()'s default (every branch, every entry) so this pass
   // over what can be a very large tree only touches the fHit columns - it is
   // switched back to "every branch active" immediately after, since the
   // coincidence cut and the per-detector Draw() calls below need the rest.
   last_hit_total_double.assign(no_of_detectors_in_file, 0.0);
   last_hit_data_valid = true;
   std::vector<TLeaf*> hit_leaves(no_of_detectors_in_file, nullptr);
   for (int k = 0; k < no_of_detectors_in_file && last_hit_data_valid; ++k)
   {
       hit_leaves[k] = t1->GetLeaf(hit_column_name(k));
       if (!hit_leaves[k]) last_hit_data_valid = false;
   }
   if (last_hit_data_valid)
   {
       t1->SetBranchStatus("*", 0);
       for (int k = 0; k < no_of_detectors_in_file; ++k)
           t1->SetBranchStatus(hit_column_name(k), 1);

       const Long64_t no_of_hit_entries = t1->GetEntries();
       // A multi-million-event run makes this loop take a real amount of
       // wall-clock time; without pumping the event loop periodically the
       // whole window would sit unresponsive ("Not Responding") until it
       // finishes, with no feedback that anything is happening.
       const Long64_t pump_every = 200000;
       for (Long64_t e = 0; e < no_of_hit_entries; ++e)
       {
           t1->GetEntry(e);
           for (int k = 0; k < no_of_detectors_in_file; ++k)
               last_hit_total_double[k] += hit_leaves[k]->GetValue();
           if (e % pump_every == 0) gClient->ProcessEventsFor(this);
       }
       t1->SetBranchStatus("*", 1);
   }
   else
       cout << "\033[33m" << "Note: the simulation output has no per-event hit-count columns "
            << "(fHit...) - rebuild src/build's sim executable to get intrinsic efficiencies "
            << "from simulated crystal hits; falling back to the analytic solid-angle formula "
            << "for this file." << "\033[0m" << endl;

   // Which of the file's detectors to draw, from the plot-detector boxes.
   // Empty boxes (0) are skipped and a detector named twice is drawn once, so
   // the row can be filled in any order and left half-empty. With no box set at
   // all - the default - the file's detectors are plotted.
   //
   // At most PLOT_DET_SLOTS (six) either way: there are only six boxes, and the
   // "all" fallback below is capped to the same six rather than drawing a
   // 32-detector file's worth of curves. Six is what the plot can distinguish
   // (see detector_curve_colors), and a limit the empty default walked past
   // would not be a limit.
   // A batch run ignores the boxes: it exports every detector of every step and
   // writes a summary row per detector, and a subset there would leave holes in
   // files nobody is watching being written.
   std::vector<int> detectors_to_plot; // zero-based, in the order the boxes give
   for (int slot = 0; slot < PLOT_DET_SLOTS && !batch_running; ++slot)
   {
       const int requested = (int)plot_det_entry[slot]->GetNumber();
       if (requested < 1) continue;
       if (requested > no_of_detectors_in_file)
       {
           cout << "\033[33m" << "Note: " << detector_label(requested - 1)
                << " was asked for, but the simulation output holds only "
                << no_of_detectors_in_file << " detector(s) - skipping it."
                << "\033[0m" << endl;
           continue;
       }
       const int index = requested - 1;
       if (std::find(detectors_to_plot.begin(), detectors_to_plot.end(), index) == detectors_to_plot.end())
           detectors_to_plot.push_back(index);
   }
   if (detectors_to_plot.empty())
   {
       // Either nothing was asked for, or everything asked for was out of
       // range; both mean there is no selection to honour, so plot the lot -
       // up to the six the canvas can tell apart. A file with more than that
       // says which six it took, since the rest are only a box away.
       for (int k = 0; k < no_of_detectors_in_file && k < PLOT_DET_SLOTS; ++k)
           detectors_to_plot.push_back(k);
       if (no_of_detectors_in_file > PLOT_DET_SLOTS)
           cout << "\033[33m" << "Note: the simulation output holds "
                << no_of_detectors_in_file << " detectors and at most " << PLOT_DET_SLOTS
                << " are plotted at a time - drawing the first " << PLOT_DET_SLOTS
                << ". Name the ones you want in the 'Plot detectors' boxes."
                << "\033[0m" << endl;
   }
   else if ((int)detectors_to_plot.size() < no_of_detectors_in_file)
   {
       TString chosen;
       for (size_t i = 0; i < detectors_to_plot.size(); ++i)
           chosen += (i ? ", " : "") + detector_label(detectors_to_plot[i]);
       cout << "Plotting " << chosen << " of " << no_of_detectors_in_file
            << " detector(s) in the file." << endl;
   }

   // The coincidence gate, from the row under the detector boxes. With a
   // partner detector named, every spectrum below is filled only from the
   // events in which that partner ALSO deposited energy - which is the whole
   // of what a coincidence measurement is here.
   //
   // The Scoring ntuple writes one row per event with one energy column per
   // detector, so an event's detectors are already side by side on one row and
   // "the partner fired" is a plain cut on that row. There is no window to
   // choose and none is offered: a Geant4 event is one primary and everything
   // it produced, so two detectors on one row were hit by the same photon, and
   // the event IS the coincidence window. The resolving time a real setup
   // needs exists to tell that case apart from two unrelated decays arriving
   // together, and that cannot arise in the file - independent decays are
   // separate events, never one row.
   //
   // A batch run ignores the gate for the same reason it ignores the detector
   // boxes: it exports every detector of every step and writes singles
   // efficiencies into its summary, and quietly turning those into
   // coincidence efficiencies would not be visible in files nobody is watching
   // being written.
   int    coinc_det           = 0;   // 1-based, as typed; 0 = no gate
   double coinc_thresh_mev    = 0.0;
   double coinc_thresh_hi_mev = 0.0; // 0 = no upper edge
   if (!batch_running)
   {
       coinc_det           = (int)coinc_det_entry->GetNumber();
       coinc_thresh_mev    = coinc_thresh_entry->GetNumber();
       coinc_thresh_hi_mev = coinc_thresh_hi_entry->GetNumber();
       if (coinc_thresh_mev < 0.0) coinc_thresh_mev = 0.0;
       if (coinc_thresh_hi_mev < 0.0) coinc_thresh_hi_mev = 0.0;

       // An upper edge at or below the lower one would accept no event at all,
       // and a spectrum that is empty for a reason nobody stated is worse than
       // one drawn without the limit that was typed by mistake - so the window
       // is opened again with the reason said out loud.
       if (coinc_thresh_hi_mev > 0.0 && coinc_thresh_hi_mev <= coinc_thresh_mev)
       {
           cout << "\033[33m" << "Note: the coincidence window's upper limit ("
                << coinc_thresh_hi_mev << " MeV) is not above its lower limit ("
                << coinc_thresh_mev << " MeV), which no deposit could satisfy - "
                << "ignoring the upper limit." << "\033[0m" << endl;
           coinc_thresh_hi_mev = 0.0;
       }

       if (coinc_det > no_of_detectors_in_file)
       {
           cout << "\033[33m" << "Note: a coincidence with " << detector_label(coinc_det - 1)
                << " was asked for, but the simulation output holds only "
                << no_of_detectors_in_file << " detector(s) - plotting singles instead."
                << "\033[0m" << endl;
           coinc_det = 0;
       }
       else if (coinc_det > 0 && !t1->GetBranch(edep_column_name(coinc_det - 1)))
       {
           cout << "\033[31m" << "ERROR: the simulation output has no column "
                << edep_column_name(coinc_det - 1) << " for " << detector_label(coinc_det - 1)
                << " - plotting singles instead." << "\033[0m" << endl;
           coinc_det = 0;
       }
   }

   // The cut, in the tree's own units, which the window is now typed in too:
   // the fEdep columns hold MeV (Geant4's internal energy unit, which is what
   // MySteppingAction books straight from the step), the spectrum's axis is
   // that same MeV, and the gate is a window on that axis - so there is no
   // conversion here any more and nothing to get a factor of a thousand wrong
   // between what is typed, what is drawn and what is cut on.
   // A threshold of 0 becomes "> 0", i.e. any deposit at all - the
   // ideal-electronics case, and the sensible default; a non-zero one stands
   // in for a discriminator level on the gating detector. An upper limit, when
   // one is given, closes the window from above and the cut becomes a band -
   // the gate on a peak rather than on everything above a level.
   TString coinc_cut;
   if (coinc_det > 0)
   {
       const TString column = edep_column_name(coinc_det - 1);
       coinc_cut = TString::Format("%s>%.9g", column.Data(), coinc_thresh_mev);
       if (coinc_thresh_hi_mev > 0.0)
           coinc_cut += TString::Format(" && %s<%.9g", column.Data(),
                                        coinc_thresh_hi_mev);

       cout << "Coincidence gate: events where " << detector_label(coinc_det - 1);
       if (coinc_thresh_hi_mev > 0.0)
           cout << " deposited between " << coinc_thresh_mev << " and "
                << coinc_thresh_hi_mev << " MeV." << endl;
       else
           cout << " deposited more than " << coinc_thresh_mev << " MeV." << endl;
   }
   // Recorded for the export, which names the gate in the file it writes and
   // in that file's name - see the members' declaration.
   last_coinc_det_int       = coinc_det;
   last_coinc_thresh_mev    = coinc_thresh_mev;
   last_coinc_thresh_hi_mev = coinc_thresh_hi_mev;

   const bool sum_dets_asked = !batch_running && sum_dets_checkbox->IsDown();

   // WHICH detectors the sum runs over: the ticks under the Sum checkbox, and
   // nothing else. The sum is its own selection - it does NOT follow the plot
   // boxes. A detector ticked here need not be one of the plotted ones:
   // summing a clover's leaves into one spectrum and drawing it beside a
   // different detector's singles spectrum is an ordinary thing to want, and
   // it is the ntuple's columns the sum reads, not the curves.
   //
   // With none of them ticked the sum runs over EVERY detector in the file,
   // which is the whole-array add-back and by far the commonest thing to ask
   // for - so it is what the Sum tick does on its own, with no further
   // clicking. (It used to fall back to the plotted detectors instead, which
   // tied the sum to a selection made for a different reason and, now that the
   // plot draws at most six, would have silently capped a 32-detector array's
   // add-back at six terms.)
   //
   // There is no separate "all in the file" tick any more: it meant exactly
   // what leaving these boxes empty now means.

   // The ticks: one per detector, so a box's own index IS the detector and
   // there is nothing to parse. A detector cannot be ticked twice and a number
   // no detector has cannot be typed, which is two of the three complaints the
   // typed boxes had to make; the third - a tick for a detector this
   // particular file does not hold - survives, since the ticks describe the
   // setup and the file is whatever was last run.
   std::vector<int> detectors_to_sum;
   for (int k = 0; k < SUM_DET_SLOTS && sum_dets_asked; ++k)
   {
       if (!sum_det_cbtn[k]->IsOn()) continue;
       if (k >= no_of_detectors_in_file || !t1->GetBranch(edep_column_name(k)))
       {
           cout << "\033[33m" << "Note: " << detector_label(k)
                << " is ticked for the sum, but the simulation output holds only "
                << no_of_detectors_in_file << " detector(s) - leaving it out of the sum."
                << "\033[0m" << endl;
           continue;
       }
       detectors_to_sum.push_back(k);
   }

   // Nothing ticked: every detector the file holds. Only the ones it really
   // has a column for - the same guard the per-detector plotting below
   // applies, since a column missing from an otherwise sound file would make
   // the whole sum expression fail rather than cost it one term.
   if (sum_dets_asked && detectors_to_sum.empty())
   {
       for (int k = 0; k < no_of_detectors_in_file; ++k)
           if (t1->GetBranch(edep_column_name(k))) detectors_to_sum.push_back(k);
       if (!detectors_to_sum.empty())
           cout << "Summing all " << detectors_to_sum.size()
                << " detector(s) in the file." << endl;
   }

   // Whether the plot is the summed spectrum ALONE. Resolved before the
   // detectors' own spectra are built, because it decides whether to build
   // them at all - a curve that is not wanted is cheaper not drawn than drawn
   // and hidden, and h1 is what the export writes, so a hidden curve would
   // still arrive as a file.
   //
   // It needs a sum to be alone with: asked for when there is nothing to sum
   // (the note above says so), it falls back to the ordinary plot rather than
   // leaving an empty canvas.
   const bool sum_will_be_drawn = sum_dets_asked && detectors_to_sum.size() >= 2;
   const bool sum_only = sum_will_be_drawn && sum_only_checkbox->IsDown();
   if (sum_only)
       cout << "Plotting the summed spectrum on its own - the detectors' own "
            << "spectra are not drawn, and the export will hold the sum alone." << endl;
   else if (sum_dets_asked && sum_only_checkbox->IsDown())
       cout << "\033[33m" << "Note: 'sum only' was asked for but there is no sum to "
            << "draw, so the detectors' own spectra are plotted." << "\033[0m" << endl;

   if (!sum_only)
   {
      // One raw spectrum per selected detector, all from the same tree - the
      // detectors share a row there, one energy column each (see sim/run.cc).
      for (int k : detectors_to_plot)
      {
          const TString column = edep_column_name(k);
          if (!t1->GetBranch(column))
          {
              cout << "\033[31m" << "ERROR: the simulation output has no column " << column
                   << " for " << detector_label(k) << "." << "\033[0m" << endl;
              return;
          }

          const TString hist_name = TString::Format("h1_det%d", k + 1);
          TH1D* hist = new TH1D(hist_name, hist_name, no_of_bins_h1, min_bin_h1, max_bin_h1);
          // A detector gated on itself would be asking no more than "this
          // detector fired", which its own spectrum already says - so it is drawn
          // ungated rather than silently reduced to its non-zero bins, and the
          // note says which curve on the plot is the odd one out.
          TString cut = coinc_cut;
          if (coinc_det > 0 && coinc_det - 1 == k)
          {
              cut = "";
              cout << "\033[33m" << "Note: " << detector_label(k)
                   << " is the gating detector, so its own curve is drawn ungated."
                   << "\033[0m" << endl;
          }

          // "goff" for every curve but the first while plotting: they are drawn
          // together further down, once they all exist and the axis range covers
          // all of them.
          t1->Draw(column + ">>" + hist_name, cut, "goff");
          hist->GetXaxis()->SetRange(2, no_of_bins_h1);
          hist->GetXaxis()->CenterTitle(true);
          hist->GetYaxis()->CenterTitle(true);
          hist->GetYaxis()->SetTitle("Counts");
          hist->GetXaxis()->SetTitle("Energy(MeV)");
          // Coloured by detector, not by position in the plot, so a detector keeps
          // the colour it has in the visualisation whichever slots it is plotted
          // with. A lone curve is black either way, as it always was.
          hist->SetLineColor(detectors_to_plot.size() == 1 ? kBlack : detector_curve_colors[k % 6]);
          h1.push_back(hist);
          h1_det_index.push_back(k);
      }
   }

   // "Det 1+Det 2" - built with the sum and read again by the legend and the
   // caption further down, so the three cannot name different detectors.
   // Empty when no sum was drawn.
   TString sum_label;
   last_sum_dets.clear();
   if (sum_dets_asked && detectors_to_sum.size() < 2)
   {
       cout << "\033[33m" << "Note: summing needs at least two detectors; "
            << "plotting the spectra on their own." << "\033[0m" << endl;
   }
   else if (sum_dets_asked)
   {
       TString sum_expr;
       for (size_t i = 0; i < detectors_to_sum.size(); ++i)
           sum_expr += (i ? "+" : "") + edep_column_name(detectors_to_sum[i]);
       // "Det 1-32" for a whole array rather than thirty-two terms - see
       // detector_set_label(), which the export's file and filename use too so
       // the curve and its file are named the same way.
       sum_label = detector_set_label(detectors_to_sum);

       TH1D* sum_hist = new TH1D("h1_sum", "h1_sum", no_of_bins_h1, min_bin_h1, max_bin_h1);
       // The gate applies to the sum unreduced, including when the gating
       // detector is one of the summed ones: this curve is not that detector's
       // own spectrum (which is why that exception exists), it is the array's,
       // and "the array's energy in the events detector 2 fired" is a
       // perfectly ordinary thing to ask for.
       t1->Draw(sum_expr + ">>h1_sum", coinc_cut, "goff");
       sum_hist->GetXaxis()->SetRange(2, no_of_bins_h1);
       sum_hist->GetXaxis()->CenterTitle(true);
       sum_hist->GetYaxis()->CenterTitle(true);
       sum_hist->GetYaxis()->SetTitle("Counts");
       sum_hist->GetXaxis()->SetTitle("Energy(MeV)");
       // Red, which no detector uses (see detector_curve_colors) - the sum is
       // not one of them and must not be mistaken for one on the plot.
       sum_hist->SetLineColor(kRed);
       h1.push_back(sum_hist);
       h1_det_index.push_back(SUM_SPECTRUM_INDEX);
       // Recorded for the export, which cannot read the summed set off h1: the
       // detectors summed and the detectors plotted are two selections now.
       last_sum_dets = detectors_to_sum;

       cout << "Summing " << sum_label << " event by event ("
            << sum_expr << ")." << endl;
   }

   if (!batch_running)
   {
       cout<<"Wait for the plot window to open..."<<endl;

       // Draw the broadened curves alone, leaving the raw ones off the canvas.
       // The raw spectra are still built above and still exported - the
       // broadening is computed from them, and Export writes them whether or
       // not they were drawn - so this is a question about the plot only,
       // unlike the sum-only tick, which decides which curves exist.
       const bool broadened_only = broadened_only_checkbox->IsDown();

       // Log y unless the tick asks for linear. The axis floor goes with it:
       // a log axis cannot show 0, hence the 0.1 counts it has always started
       // at, while a linear one should start at 0 - a linear plot whose axis
       // begins at 0.1 would be lying about where the baseline sits by exactly
       // the amount that is hardest to notice.
       const bool   linear_y = linear_scale_checkbox->IsDown();
       const double y_floor  = linear_y ? 0.0 : 0.1;
       if (broadened_only)
           cout << "Plotting the resolution-broadened spectra only - the raw "
                << "curves are not drawn (Export still writes them)." << endl;

       // Each detector's spectrum broadened with ITS OWN material's
       // resolution - with several detectors the materials generally differ.
       // The broadened curve is drawn dashed in the same colour as the raw
       // one it belongs to, so a pair reads as one detector; with a single
       // detector it keeps the solid green it has always been, and the plot
       // is unchanged.
       for (size_t k = 0; k < h1.size(); ++k)
       {
           const int det_index = h1_det_index[k];
           double resolution_a = 0.0, resolution_b = 0.0;
           if (det_index == SUM_SPECTRUM_INDEX)
           {
               // The summed curve is broadened with the resolution of the
               // detectors that went into it, combined the way the variances
               // combine: an event's energy is split between them, each part
               // is measured with its own crystal's sigma, and the sigmas of
               // independent measurements add in quadrature -
               // sigma^2(sum) = sum_i (a_i + b_i*E_i).
               //
               // How the energy divided between the crystals is not something
               // the histogram of the total can know, so the two terms are
               // taken at their worst: every a_i, which is the case where all
               // of them fired (a is zero for scintillators, so this only
               // moves an HPGe array), and the largest b_i, since
               // sum_i b_i*E_i <= max(b)*E_sum. Detectors of one material -
               // the usual array - make the b term exact.
               //
               // Over the detectors that were SUMMED, which are not
               // necessarily the ones plotted beside this curve.
               for (int det : detectors_to_sum)
               {
                   const int mat_int = (det < (int)det_runs.size()) ? det_runs[det].mat_int : det_mat_int;
                   double a_i = 0.0, b_i = 0.0;
                   material_resolution(mat_int, a_i, b_i);
                   resolution_a += a_i;
                   resolution_b = std::max(resolution_b, b_i);
               }
           }
           else
           {
               const size_t det = (size_t)det_index;
               const int mat_int = (det < det_runs.size()) ? det_runs[det].mat_int : det_mat_int;
               material_resolution(mat_int, resolution_a, resolution_b);
           }

           TH1D* broadened = spec2gauss(h1[k], resolution_a, resolution_b);
           // The lone DETECTOR curve keeps the solid green twin it has always
           // had; the sum drawn on its own does not - green against its red
           // would read as two different measurements rather than one spectrum
           // and its broadened self.
           if (broadened_only)
           {
               // No raw twin to be told apart from, so it takes that curve's
               // own colour and a solid line: dashes and a contrasting green
               // both exist to pair a curve with the one beside it, and there
               // is nothing beside it now. A one-detector plot is then the
               // black spectrum it has always been, only broadened.
               broadened->SetLineColor(h1[k]->GetLineColor());
           }
           else if (h1.size() == 1 && det_index != SUM_SPECTRUM_INDEX)
           {
               broadened->SetLineColor(kGreen);
           }
           else
           {
               // Each broadened curve in the colour of the raw one it belongs
               // to - the sum's red included, so the pair reads as one
               // spectrum whether it is a detector's or the array's.
               broadened->SetLineColor(h1[k]->GetLineColor());
               broadened->SetLineStyle(2); // dashed - same detector as the solid curve beside it
           }
           h1_gaus.push_back(broadened);
       }

       // Every curve on one pad, on a common vertical range: the detectors
       // differ in size and distance, so their peak heights can be orders of
       // magnitude apart and a range taken from the first curve alone would
       // push the others off the top or flatten them onto the axis.
       double y_max = 0.0;
       // Over the curves actually drawn: with the raw ones left out, a range
       // taken from their sharp photopeaks would leave the broadened spectra
       // sitting well below the top of a pad scaled for lines that are not
       // there.
       if (!broadened_only)
           for (TH1D* hist : h1)  y_max = std::max(y_max, hist->GetMaximum());
       for (TH1D* hist : h1_gaus) y_max = std::max(y_max, hist->GetMaximum());
       if (y_max <= 0.0) y_max = 1.0;

       if (broadened_only)
       {
           // The broadened curves carry the axes now. spec2gauss() returns a
           // bare histogram - the titles and the drawn range above were set on
           // the raw spectra, which no longer reach the pad - so the first
           // curve is given them here.
           for (size_t k = 0; k < h1_gaus.size(); ++k)
           {
               TH1D* hist = h1_gaus[k];
               hist->GetXaxis()->SetRange(2, no_of_bins_h1);
               hist->GetXaxis()->CenterTitle(true);
               hist->GetYaxis()->CenterTitle(true);
               hist->GetXaxis()->SetTitle("Energy(MeV)");
               hist->GetYaxis()->SetTitle("Counts");
               hist->GetYaxis()->SetRangeUser(y_floor, y_max*1.2);
               hist->Draw(k == 0 ? "" : "SAME");
           }
           gPad->SetLogy(linear_y ? 0 : 1);
       }
       else
       {
           for (size_t k = 0; k < h1.size(); ++k)
           {
               h1[k]->GetYaxis()->SetRangeUser(y_floor, y_max*1.2);
               h1[k]->Draw(k == 0 ? "" : "SAME");
           }
           gPad->SetLogy(linear_y ? 0 : 1);
           for (TH1D* hist : h1_gaus) hist->Draw("SAME");
       }

       // Say on the plot itself which run it is and which curve is which:
       // nothing on the canvas carried either before (the title is off, and
       // the green curve was unexplained), and a saved image or a screenshot
       // pasted into a logbook then stands on its own.
       //
       // The run is described by the same members the broadening above reads,
       // so the caption cannot disagree with the curve: they are set together
       // by read_sim_params_from_gui() when a simulation runs. Before the
       // session's first run there is no source recorded - the caption then
       // just leaves that part out rather than claiming a default.
       //
       // Spelled with the pickers' own LaTeX helpers (^{137}Cs, LaBr_{3}:Ce),
       // which is free here: a pad draws LaTeX natively.
       TString run_text;
       if (rad_source_string == "rad_nuclei")
           run_text = isotope_to_latex(rad_source_data_string);
       else if (rad_source_string == "rad_gamma")
           run_text = TString::Format("#gamma at %g keV", rad_particle_energy_double);
       else if (rad_source_string == "rad_proton")
           run_text = TString::Format("p at %g keV", rad_particle_energy_double);
       else if (rad_source_string == "rad_neutron")
           run_text = TString::Format("n at %g keV", rad_particle_energy_double);
       // With one detector the caption names its material, as it always has.
       // With several there is no single material to name and the legend gives
       // each curve its own, so the caption just says how many there are.
       //
       // The sum drawn on its own is neither: one curve, but no detector to
       // name a material for. It says what it is and which detectors made it,
       // which is the whole description of that plot.
       if (sum_only)
       {
           if (!run_text.IsNull()) run_text += ", ";
           run_text += "sum of " + sum_label;
       }
       else if (h1.size() == 1)
       {
           // The one detector's own material, which with a selection need not
           // be the column's current one; and when the file holds more than the
           // one plotted, its number too, so the caption cannot be mistaken for
           // the whole run.
           const size_t det = (size_t)h1_det_index[0];
           const int mat_int = (det < det_runs.size()) ? det_runs[det].mat_int : det_mat_int;
           if (!run_text.IsNull()) run_text += " in ";
           if (no_of_detectors_in_file > 1)
               run_text += detector_label((int)det) + ", ";
           run_text += material_to_latex(material_table[mat_int - 1].name);
       }
       else
       {
           if (!run_text.IsNull()) run_text += ", ";
           // "3 of 6 detectors" when only some are plotted - the curve count
           // alone would read as the size of the setup. Counted from the
           // detectors plotted, not from h1: the summed curve is an entry
           // there and would inflate the count by one detector that does not
           // exist.
           const int plotted = (int)detectors_to_plot.size();
           if (plotted < no_of_detectors_in_file)
               run_text += TString::Format("%d of %d detectors", plotted, no_of_detectors_in_file);
           else
               run_text += TString::Format("%d detectors", plotted);
           // What the extra red curve is. A sum spectrum has a photopeak the
           // singles spectra beside it do not, which is exactly the kind of
           // difference a caption exists to keep a saved image honest about.
           //
           // Named when the summed detectors are not the plotted ones: "sum
           // Det 3+Det 4" over curves for Det 1 and Det 2 is otherwise a red
           // line the caption does not account for. When the two sets agree
           // the legend already names them and "summed" is the whole of it.
           if (!sum_label.IsNull())
               run_text += (detectors_to_sum == detectors_to_plot)
                         ? TString(", summed")
                         : TString(", sum ") + sum_label;
       }
       // Said once for the whole plot, since every curve on it is broadened:
       // with several detectors the legend lines name detectors and materials
       // and nothing on the canvas would otherwise say that these are not the
       // raw deposit spectra - which is the one thing a saved image of this
       // plot must not leave ambiguous.
       if (broadened_only)
           run_text += ", with detector resolution";

       // Round powers of ten as 10^{n} - the usual statistics are 10^6, 10^7,
       // which are far easier to read that way than as a row of zeros.
       int decades = 0;
       for (int n = no_of_events_int; n >= 10 && n % 10 == 0; n /= 10) ++decades;
       if (no_of_events_int > 0 && decades >= 3)
           run_text += TString::Format(", 10^{%d} events", decades);
       else
           run_text += TString::Format(", %d events", no_of_events_int);

       // A gated spectrum looks nothing like the singles spectrum of the same
       // run, so the caption has to say which one this is - otherwise a saved
       // image or a screenshot in a logbook cannot be told apart from an
       // ordinary one, which is exactly what the caption exists to prevent.
       if (coinc_det > 0)
       {
           run_text += TString::Format(", coinc. %s", detector_label(coinc_det - 1).Data());
           if (coinc_thresh_hi_mev > 0.0)
               run_text += TString::Format(" %g-%g MeV", coinc_thresh_mev, coinc_thresh_hi_mev);
           else if (coinc_thresh_mev > 0.0)
               run_text += TString::Format(" > %g MeV", coinc_thresh_mev);
       }

       // Both go in the top right: the spectrum falls away with energy on a
       // log scale, so that corner is the empty one. Owned by the pad, and so
       // deleted with c1 at the top of the next call, along with the
       // histograms.
       //
       // The caption is its own TLatex rather than the legend's header: a
       // header is drawn at the legend's text size whatever its length, and
       // TLegend neither wraps it nor grows for it, so a long run description
       // (a beam energy and a compound material spell out to well over half
       // the pad) simply ran out past the box and off the frame. Standing on
       // its own it can be measured and shrunk to the width actually
       // available, which no fixed size can guarantee.
       TLatex* caption = new TLatex(0.96, 0.955, run_text);
       caption->SetNDC();
       caption->SetTextAlign(33);   // right-top: it grows leftwards into the empty corner
       caption->SetTextFont(43);    // precision 3, so the size below is in pixels
       caption->SetTextSize(caption_size_px);
       caption->Draw();
       // GetBoundingBox() reports pixels only once the pad has painted the
       // text, hence the update before measuring and the second one after any
       // resize.
       c1->Modified();
       c1->Update();
       UInt_t caption_w = 0, caption_h = 0;
       caption->GetBoundingBox(caption_w, caption_h);
       const double avail_px = (0.96 - gStyle->GetPadLeftMargin()) * c1->GetWw();
       if (caption_w > avail_px && avail_px > 0)
       {
           const double fitted = caption_size_px * avail_px / caption_w;
           caption->SetTextSize(fitted < caption_min_size_px ? caption_min_size_px : fitted);
       }

       // Wide enough for "With detector resolution" at the pixel size below,
       // which is the point of setting one: gStyle's legend text size is a
       // fraction of the pad, so the longer entry outgrew any box narrow
       // enough to sit in the corner and was cut off at the frame edge.
       //
       // Two entries per detector, laid out two to a line: the pair belongs to
       // one detector, so a detector reads as one row - raw on the left, its
       // broadened twin on the right - and six detectors take six lines rather
       // than twelve, which is the difference between a legend beside the
       // spectrum and a legend over it. The box grows downwards from the same
       // top edge, one legend_size_px row plus padding per detector, expressed
       // as a fraction of the pad height.
       const double legend_row_ndc = (legend_size_px + 6.0) / (double)c1->GetWh();
       const double legend_top     = 0.92;
       double legend_bottom = legend_top - legend_row_ndc*(double)h1.size();
       if (legend_bottom < 0.15) legend_bottom = 0.15; // never swallow the whole pad
       // Left edge further out than the single-column box needed: two columns
       // of "Det 1 (LaBr_{3}:Ce)" side by side want the width, and the top
       // right stays clear of the spectrum on a log-y axis either way.
       TLegend* legend = new TLegend(0.30, legend_bottom, 0.96, legend_top);
       // One detector per line either way: two curves side by side normally,
       // and a single column when only the broadened curve is drawn - a second
       // column there would be half a row of empty box.
       legend->SetNColumns(broadened_only ? 1 : 2);
       legend->SetTextFont(43);           // precision 3, size in pixels, like the caption
       legend->SetTextSize(legend_size_px);
       legend->SetBorderSize(0);
       legend->SetFillStyle(0); // transparent, so the grid/curves show through
       for (size_t k = 0; k < h1.size(); ++k)
       {
           // One detector keeps the original two unqualified entries; with
           // several, each line names its detector and material, since that is
           // the whole point of overlaying them. The summed curve is named for
           // the detectors behind it whether it is one of several or the only
           // one on the pad - "Energy deposited", unqualified, would be a fair
           // description of a detector's spectrum and a wrong one of an
           // array's.
           if (broadened_only)
           {
               // One entry per curve, naming what it is: every curve on the pad
               // is broadened, so "with resolution" on each line would be a
               // qualifier against nothing - the caption below says it once for
               // the whole plot.
               if (h1_det_index[k] == SUM_SPECTRUM_INDEX)
               {
                   legend->AddEntry(h1_gaus[k], "Sum " + sum_label, "l");
               }
               else if (h1.size() == 1)
               {
                   legend->AddEntry(h1_gaus[k], "With detector resolution", "l");
               }
               else
               {
                   const size_t det = (size_t)h1_det_index[k];
                   const int mat_int = (det < det_runs.size()) ? det_runs[det].mat_int : 1;
                   legend->AddEntry(h1_gaus[k], detector_label((int)det) + " ("
                                    + material_to_latex(material_table[mat_int - 1].name) + ")", "l");
               }
           }
           else if (h1_det_index[k] == SUM_SPECTRUM_INDEX)
           {
               // Named by the detectors it adds up rather than by a material -
               // it has no single one - and on its own line like the others.
               legend->AddEntry(h1[k], "Sum " + sum_label, "l");
               legend->AddEntry(h1_gaus[k], "with resolution", "l");
           }
           else if (h1.size() == 1)
           {
               legend->AddEntry(h1[k], "Energy deposited", "l");
               legend->AddEntry(h1_gaus[k], "With detector resolution", "l");
           }
           else
           {
               const size_t det = (size_t)h1_det_index[k];
               const int mat_int = (det < det_runs.size()) ? det_runs[det].mat_int : 1;
               const TString name = detector_label((int)det) + " ("
                                  + material_to_latex(material_table[mat_int - 1].name) + ")";
               legend->AddEntry(h1[k], name, "l");
               // The second column sits on the same line as the name that
               // precedes it, in the same colour, so it does not repeat it -
               // that repetition is what made the entries too wide to pair up.
               legend->AddEntry(h1_gaus[k], "with resolution", "l");
           }
       }
       legend->Draw();

       // The peak fit, last: it draws over the finished spectrum and reads the
       // broadened curves, so everything it needs exists by here.
       //
       // Every plotted spectrum is fitted in the same window - with several
       // detectors on one canvas, "the resolution at 662 keV" is a question
       // about each of them, and fitting only one would leave the others'
       // curves on the plot unexplained. The panel shows the selected
       // detector's; the terminal has them all.
       if (fit_peak_checkbox->IsDown())
       {
           const double fit_min_mev = fit_min_entry->GetNumber();
           const double fit_max_mev = fit_max_entry->GetNumber();
           if (fit_max_mev <= fit_min_mev)
           {
               // Same treatment as the gate's inverted window above: a fit over
               // an empty range is refused with the reason said out loud
               // rather than left to fail obscurely inside ROOT.
               cout << "\033[33m" << "Note: the fit range's upper edge ("
                    << fit_max_mev << " MeV) is not above its lower edge ("
                    << fit_min_mev << " MeV) - no fit." << "\033[0m" << endl;
           }
           else
           {
               const bool two_peaks = fit_two_peaks_checkbox->IsDown();
               const bool quad_base = fit_quad_baseline_checkbox->IsDown();
               for (size_t k = 0; k < h1_gaus.size(); ++k)
                   fit_peak_in_spectrum(h1_gaus[k], h1_det_index[k],
                                        fit_min_mev, fit_max_mev, two_peaks, quad_base);

               // What was fitted, for the panel - written whether or not any
               // fit succeeded, since it describes the request; the panel
               // shows it only when there are results under it.
               last_peak_fit_range_desc = TString::Format("%g-%g MeV", fit_min_mev, fit_max_mev);
               last_peak_fit_model_desc = TString::Format("%s, %s baseline",
                                                          two_peaks ? "2 peaks" : "1 peak",
                                                          quad_base ? "quadratic" : "linear");
           }
       }

       c1->Modified();
       c1->Update();

       // The fit's numbers live in the Information panel, which is only
       // rewritten when something asks it to.
       update_info_frame();
   }

   // Spectrum built from the merged output.root - exporting is now possible.
   export_spec_button->SetState(kButtonUp);

   return;
}