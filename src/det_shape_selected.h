#pragma once
#include "class_declarations.h"

void MyMainFrame::det_shape_selected(Int_t selected_item_id)
{
    // Dimension labels come from shape_table.h; only the shape-specific
    // quirks stay here - cylinder is the only shape with a diameter-mode
    // toggle (its inner/outer labels swap to "dia" when that's on), and
    // box forces inner_radius to 1 (breadth has no "solid" zero-radius case
    // the way sphere/hexagon prism do).
    const ShapeDef& shape = shape_table[selected_item_id - 1];
    // Each caption sits in its entry's own column, so retitle_column_label()
    // resizes it to the new text and relays the column - without that the
    // caption keeps the previous text's width and drifts off its entry.
    retitle_column_label(det_length_label, shape.length_label);
    if (selected_item_id == 1) // cylinder
    {
        retitle_column_label(det_inner_radius_label, det_dia_on ? "In dia" : "In radius");
        retitle_column_label(det_outer_radius_label, det_dia_on ? "Out dia" : "Out radius");
        det_dia_checkbox->SetState(det_dia_on ? kButtonDown : kButtonUp);
    }
    else
    {
        retitle_column_label(det_inner_radius_label, shape.inner_radius_label);
        retitle_column_label(det_outer_radius_label, shape.outer_radius_label);
        if (selected_item_id == 2) det_inner_radius_entry->SetNumber(1); // box
        det_dia_checkbox->SetState(kButtonDisabled);
    }
    update_info_frame(); // shape/label change, and box's forced inner_radius reset, affect the geometry section
    return;
}
