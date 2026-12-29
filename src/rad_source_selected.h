#pragma once
#include "class_declarations.h"

Int_t MyMainFrame::selected_isotope_count() const
{
    Int_t count = 0;
    for (Int_t i = 0; i < no_of_isotopes; ++i)
        if (rad_nuclei_cbtn[i]->IsOn()) ++count;
    return count;
}

Int_t MyMainFrame::selected_material_count() const
{
    Int_t count = 0;
    for (Int_t i = 0; i < no_of_materials; ++i)
        if (det_mat_cbtn[i]->IsOn()) ++count;
    return count;
}

// Slot for the material checkboxes: same rules as the isotope ones - at
// least one material stays ticked, and the batch-mode lock is refreshed.
void MyMainFrame::det_mat_checkbox_clicked(Int_t id)
{
    if (selected_material_count() == 0)
        det_mat_cbtn[id - 1]->SetState(kButtonDown, kFALSE);

    rad_source_selected(rad_source_int);
}

// Slot for the isotope checkboxes. Unlike a radio group any combination may
// be ticked, but at least one isotope is required - unticking the last box
// just re-ticks it. The ticks are mirrored into rad_nuclei_on[] (the durable
// record - disabled buttons forget their checked flag).
void MyMainFrame::rad_nuclei_checkbox_clicked(Int_t id)
{
    if (selected_isotope_count() == 0)
        rad_nuclei_cbtn[id - 1]->SetState(kButtonDown, kFALSE);

    for (Int_t i = 0; i < no_of_isotopes; ++i)
        rad_nuclei_on[i] = rad_nuclei_cbtn[i]->IsOn();

    // Re-run the source handler: it owns the "sweep batch vs isotope batch"
    // lock on the batch-mode checkbox.
    rad_source_selected(rad_source_int);
}

void MyMainFrame::rad_source_selected(Int_t selected_item_id)
{
    switch(selected_item_id)
    {
    case 1: //radioactive nuclei selected
            set_check_group_enabled(rad_nuclei_cbtn, no_of_isotopes, kTRUE, rad_nuclei_on);
            particle_energy_entry->SetState(kFALSE);
            break;
    case 2: //gamma
    case 3: //proton
    case 4: //neutron
            set_check_group_enabled(rad_nuclei_cbtn, no_of_isotopes, kFALSE, rad_nuclei_on);
            break;

    }

    // Half-sphere emission works by aiming the primary GPS throws, and for a
    // nuclei source that primary is the ion itself: it is generated at rest
    // and decays where it stands, and its decay gammas leave isotropically
    // whatever GPS was told. Grey the tick out there rather than let it look
    // like it does something. emit_2pi_on keeps the user's choice across the
    // disable (SetState(kButtonDisabled) wipes the checked flag), so switching
    // back to a beam source restores the box as it was left.
    emit_2pi_checkbox->SetState(selected_item_id == 1 ? kButtonDisabled
                                : emit_2pi_on         ? kButtonDown
                                                      : kButtonUp,
                                kFALSE);

    // The sweep batch runs over a range of a single quantity, so it only
    // makes sense when the run itself is a single simulation. With two or
    // more isotopes and/or materials ticked the Run button already does a
    // selection batch (one run per ticked combination); lock the sweep
    // controls away for that case.
    bool selection_batch = ((selected_item_id == 1) && (selected_isotope_count() > 1))
                        || (selected_material_count() > 1);
    if (selection_batch)
        batch_mode_checkbox->SetState(kButtonUp, kFALSE);
    batch_mode_checkbox->SetEnabled(!selection_batch);

    update_batch_ui_state(); // re-apply energy/batch entry states
    update_info_frame();
    return;
}

// Rewrites the Information panel: the source-to-object distances, which are
// shown at all times (including while a batch is pending or running).
//
// Neither the isotope nor the material picker carries a summary label of its
// own any more - clicking a box there puts the same table-derived text in the
// Control Info panel instead (see isotope_info_text()/material_info_text()),
// so this function no longer has those two to keep in sync.
void MyMainFrame::update_info_frame()
{
    // The constructor runs rad_source_selected(1) before the info panel is
    // built; the panel gets its first fill right after construction.
    if (!info_label) return;

    TString info_text;

    // Every length quantity below is quoted in inch and cm together,
    // regardless of which unit it was actually entered in, so values
    // entered in different unit selectors can still be compared directly.
    auto len_in_cm = [](double cm_val) -> TString
    {
        return TString::Format("%.3g in / %.3g cm", cm_val / CM_PER_INCH, cm_val);
    };

    // Distances only. The panel used to repeat the detector, Al casing and
    // wall dimensions here in both units as well, but each of those entries
    // now carries its own converted value directly underneath it (see
    // update_unit_conversions()), so this is the one thing left that cannot
    // be read off the fields themselves: what the entered dimensions add up
    // to as separations between the source and everything around it.
    //
    // All of it is normalised to cm so the wall/source/crystal
    // values (possibly entered in different units) can be combined
    // meaningfully. The source sits at the world origin and the wall (if
    // on) at z = +wall_distance_cm; at the default 90 deg detector angle
    // the crystal centre is at z = +det_source_dis_cm too, so the two lie
    // on one line (see construction.cc). Description and value share a line,
    // across the panel's full width, and there is no "Distances:" heading -
    // every line says what it is.
    // Where the source itself sits, if it has been moved off the origin -
    // shown before the detector's own distances since it changes what those
    // distances are actually measured from. Silent at the default (0, 0):
    // every run the panel already described before this control existed
    // looked exactly like this, and repeating "at the origin" on every run
    // would say nothing new. X is not shown (and not askable): it stays fixed
    // at the origin - see source_pos_y_entry's row in class_definitions.h.
    {
        const double source_pos_unit_cm = unit_id_to_cm(source_unit_sel->GetSelected());
        const double source_y_cm = source_pos_y_entry->GetNumber() * source_pos_unit_cm;
        const double source_z_cm = source_pos_z_entry->GetNumber() * source_pos_unit_cm;
        if (source_y_cm != 0.0 || source_z_cm != 0.0)
            info_text += TString::Format("Source at: (Y %.3g, Z %.3g) cm from the origin\n",
                                         source_y_cm, source_z_cm);
    }

    // Everything below describes the SELECTED detector - the one whose values
    // the Detector column's widgets are showing. The others are named in the
    // heading so the panel cannot be mistaken for a description of the whole
    // setup; each of them reads the same way once selected.
    if (no_of_detectors_int > 1)
        info_text += TString::Format("Detector %d of %d (the entries below are its own)\n",
                                     active_det_int, no_of_detectors_int);

    double det_source_dis_cm = det_source_dis_entry->GetNumber() * unit_id_to_cm(source_unit_sel->GetSelected());

    // Distance from the detector center to the source-facing crystal
    // face: half the axial length for cylinder/box/hexagon (their length
    // runs along the source axis - see the G4Box/G4Tubs/G4Polyhedra calls
    // in construction.cc), or the outer radius for a sphere.
    double det_face_dis_cm = (det_shape_int == 3)
        ? det_outer_radius_entry->GetNumber() * unit_id_to_cm(det_radius_unit_sel->GetSelected())
        : 0.5 * det_length_entry->GetNumber() * unit_id_to_cm(det_radius_unit_sel->GetSelected());

    info_text += TString("Source to crystal center: ") + len_in_cm(det_source_dis_cm)
               + TString("\nSource to crystal face: ") + len_in_cm(det_source_dis_cm - det_face_dis_cm);
    if (al_cover_on)
    {
        // The front disc sits crystal-gap-thickness beyond the crystal face
        // (front_physAl in construction.cc); its source-facing surface is one
        // more of ITS OWN thickness further out - the curved cover is not on
        // this line at all.
        double al_gap_cm       = al_gap_entry->GetNumber() * unit_id_to_cm(al_unit_sel->GetSelected());
        double al_front_thickness_cm = al_front_thickness_entry->GetNumber() * unit_id_to_cm(al_unit_sel->GetSelected());
        double al_face_dis_cm  = det_face_dis_cm + al_gap_cm + al_front_thickness_cm;
        info_text += TString("\nSource to cover face: ") + len_in_cm(det_source_dis_cm - al_face_dis_cm);
    }
    if (wall_disc_on)
    {
        double wall_distance_cm = wall_distance_entry->GetNumber() * unit_id_to_cm(wall_unit_sel->GetSelected());
        // One number for both fixed discs: they are the same distance either
        // side of the source, so "source to wall" describes them both.
        info_text += TString("\nSource to wall: ") + len_in_cm(wall_distance_cm);
        // The gap from wall to crystal only means anything when this detector
        // is actually behind one of the discs - on +x or -x, i.e. angle 90 and
        // azimuth 0/180/360 - since they belong to the chamber and stay put
        // whatever the detector does.
        const double azimuth_mod_360 = std::fmod(std::fabs(det_azimuth_entry->GetNumber()), 360.0);
        const bool detector_is_behind_wall =
            det_angle_entry->GetNumber() == 90.0 &&
            (azimuth_mod_360 == 0.0 || azimuth_mod_360 == 180.0);
        if (detector_is_behind_wall)
            info_text += TString("\nWall to crystal centre: ") + len_in_cm(det_source_dis_cm - wall_distance_cm);
        else
            info_text += TString("\nWalls are fixed at 90\xB0 (on +x and -x)"
                                 "\n- they do not follow this detector");
    }
    if (table_on)
    {
        // The table hangs below the setup, so the number worth quoting is how
        // far under the source its top surface is - the distance a gamma
        // scattering off it has to travel back up. The entry gives the centre
        // of the slab, so half the thickness is added back.
        const double table_pos_unit_cm = unit_id_to_cm(table_pos_unit_sel->GetSelected());
        const double table_unit_cm     = unit_id_to_cm(table_unit_sel->GetSelected());
        const double table_centre_y_cm = table_pos_y_entry->GetNumber() * table_pos_unit_cm;
        const double table_top_y_cm    = table_centre_y_cm + 0.5 * table_height_entry->GetNumber() * table_unit_cm;
        info_text += TString("\nSource to table top: ") + len_in_cm(std::fabs(table_top_y_cm))
                   + (table_top_y_cm <= 0.0 ? TString(" below") : TString(" above"));
    }

    // Solid angle and efficiencies of the most recent export (nothing before
    // that - they come from a plotted, exported spectrum, not from the
    // parameters on screen), in the same description-then-value-on-one-line
    // shape as the distances above, with no heading of their own. Only the
    // solid angle itself is quoted; Omega/4pi is what the file carries.
    // Also the selected detector's: the export writes a set of these per
    // detector. An export from a run with fewer detectors than are configured
    // now has no entry for this one, in which case there is nothing to show.
    const size_t eff_index = (size_t)(active_det_int - 1);
    if (last_eff_valid && eff_index < last_solid_angle_sr_double.size())
    {
        info_text += TString::Format(
            "\nSolid angle at source: %.4g sr"
            "\nFace-to-source distance: %.3g cm"
            "\nTotal eff: %.4g %% abs / %.4g %% int",
            last_solid_angle_sr_double[eff_index],
            last_face_dis_cm_double[eff_index],
            last_absolute_det_eff_double[eff_index], last_intrinsic_det_eff_double[eff_index]);

        if (!last_eff_peak_label_string.IsNull())
            info_text += TString::Format(
                "\n%s (%.6g keV): %.4g %% abs / %.4g %% int",
                last_eff_peak_label_string.Data(), last_eff_peak_kev_double,
                last_absolute_photopeak_eff_double[eff_index], last_intrinsic_photopeak_eff_double[eff_index]);
        else
            info_text += TString("\nPhotopeak: no gamma-line table for this source");
    }

    // What the last plot's peak fit found. The selected detector's, like the
    // efficiencies: the fit runs on every plotted spectrum, and seven
    // detectors' worth of peaks would be a panel of nothing else - the
    // terminal carries them all.
    //
    // Two rows per peak, and two for the heading, rather than the one long
    // line each was: this panel sits in a column whose width the rest of the
    // window decides, and four numbers with their units on one line made it
    // the widest thing in the GUI. Split at the natural break - what the peak
    // IS on the first row, how good it is on the second - the block is half as
    // wide and reads the same.
    //
    // The summed curve is shown too when there is one, since it belongs to no
    // detector and no selection would ever bring it up otherwise; a fitted
    // add-back peak is usually the reason the sum was drawn at all.
    if (!last_peak_fits.empty())
    {
        const int shown_det = active_det_int - 1;
        TString fit_text;
        for (const PeakFitResult& r : last_peak_fits)
        {
            if (r.det_index != shown_det && r.det_index != SUM_SPECTRUM_INDEX) continue;
            fit_text += TString::Format(
                "\n%s: %.4f MeV, FWHM %.4f MeV"
                "\n   %.2f %% resolution, %.4g counts",
                (r.det_index == SUM_SPECTRUM_INDEX) ? "Sum" : detector_label(r.det_index).Data(),
                r.centroid_mev, r.fwhm_mev, r.resolution_pct, r.counts);
        }
        // The window and the model that produced them, as a two-line heading -
        // the numbers alone would not say which peak, nor whether a doublet was
        // fitted. Only when this detector actually has lines under it: a fit
        // that succeeded on other detectors and not on this one must not leave
        // a heading standing over nothing.
        if (!fit_text.IsNull())
            info_text += "\nPeak fit " + last_peak_fit_range_desc
                       + "\n   (" + last_peak_fit_model_desc + ")" + fit_text;
    }

    info_label->SetText(info_text);
    // Multi-line text changes the label's preferred size; re-fit it and let
    // the enclosing frames take the new height.
    info_label->Resize(info_label->GetDefaultSize());
    info_frame->Layout();
    Layout();
}
