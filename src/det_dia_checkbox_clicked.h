#pragma once
#include "class_declarations.h"

void MyMainFrame::det_dia_checkbox_clicked()
{
   det_dia_on = (det_dia_checkbox->GetState() == kButtonDown);
   // Same two captions det_shape_selected() writes for the cylinder, in the
   // same abbreviated wording ("dia" - the column is one narrow entry wide),
   // and through retitle_column_label() for the same reason: the caption has
   // to be resized to the new text or it keeps the old one's width.
   retitle_column_label(det_inner_radius_label, det_dia_on ? "In dia" : "In radius");
   retitle_column_label(det_outer_radius_label, det_dia_on ? "Out dia" : "Out radius");
   update_info_frame();
   return;
}
