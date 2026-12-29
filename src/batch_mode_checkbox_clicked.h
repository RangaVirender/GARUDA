#pragma once
#include "class_declarations.h"

void MyMainFrame::update_batch_ui_state()
{
    bool batch_on = (batch_mode_checkbox->GetState() == kButtonDown);

    // Radioactive nuclei have a fixed emission energy, so they can only be
    // swept by a nuclei-compatible quantity (source distance/detector
    // length) - lock the selector away from one that isn't for this source.
    bool nuclei_selected = rad_source_rbtn[0]->IsOn();
    const BatchQuantityDef* current = find_batch_quantity(batch_quantity_int);
    if (nuclei_selected && current && current->nuclei_incompatible)
    {
        batch_quantity_int = 2;
        set_radio_group(batch_quantity_rbtn, no_of_batch_quantities, 2);
        current = find_batch_quantity(batch_quantity_int);
    }

    set_radio_group_enabled(batch_quantity_rbtn, no_of_batch_quantities, batch_on, batch_quantity_int);
    // "Particle energy" can't be swept for nuclei (fixed emission lines).
    // Plain SetEnabled() would wipe the checked flag, so set the full state
    // explicitly.
    bool energy_option_on  = batch_on && !nuclei_selected;
    batch_quantity_rbtn[0]->SetState(!energy_option_on ? kButtonDisabled
                                     : (batch_quantity_int == 1) ? kButtonDown : kButtonUp, kFALSE);

    // Relabel + re-range the shared min/max/step entries for whichever
    // quantity is currently selected, instead of keeping three separate
    // sets of fields for energy/distance/length.
    //
    // The labels name only the unit, not the quantity: batch_quantity_bgroup sits
    // directly above them and already says which quantity is being swept. The
    // fuller "Min source distance(cm)" wording did not fit the column and was
    // clipped. Units come from the selector next to the corresponding entry.
    TString batch_unit = current ? batch_quantity_unit(*current) : "n/a";

    // Each caption sits in its entry's own column, so it has to be resized to
    // the new text and its column relaid, or it keeps the old unit's width and
    // drifts off the entry.
    retitle_column_label(batch_min_label, "Min(" + batch_unit + ")");
    retitle_column_label(batch_max_label, "Max(" + batch_unit + ")");
    retitle_column_label(batch_step_label, "Step(" + batch_unit + ")");

    // Energy and detector length are always non-negative; source distance
    // and the source's own position are not (see their rows' comments in
    // init_batch_quantities()), so a negative Min/Max is as legitimate as the
    // default 0 for those. Only the range's floor widens for them; Step must
    // still be positive, a negative step being meaningless regardless of
    // what is swept.
    const double batch_range_lo = (current && current->allow_negative) ? -1e5 : 0.0;
    batch_min_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, batch_range_lo, 1e5);
    batch_max_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, batch_range_lo, 1e5);
    batch_step_entry->SetLimits(TGNumberFormat::kNELLimitMinMax, 0.001, 1e5);

    // Each quantity's own entry gets locked while it's the one being swept,
    // plus (for nuclei-incompatible quantities) while nuclei is selected at
    // all - matching the same rule update_batch_ui_state() enforces above
    // for the radio button itself.
    for (const BatchQuantityDef& q : batch_quantities)
    {
        bool swept = batch_on && (batch_quantity_int == q.id);
        bool locked = swept || (q.nuclei_incompatible && nuclei_selected);
        q.entry->SetState(locked ? kFALSE : kTRUE);
    }

    batch_min_entry->SetState(batch_on ? kTRUE : kFALSE);
    batch_max_entry->SetState(batch_on ? kTRUE : kFALSE);
    batch_step_entry->SetState(batch_on ? kTRUE : kFALSE);

    // Everything that can turn a run into a batch - the tick box here, and the
    // isotope/material ticks via rad_source_selected() - reaches this function,
    // so this one call keeps the Run button's "(Batch mode)" suffix in step.
    update_run_sim_button_mode();
}

void MyMainFrame::batch_mode_checkbox_clicked()
{
    update_batch_ui_state();
    return;
}
