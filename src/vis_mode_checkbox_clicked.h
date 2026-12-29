#pragma once
#include "class_declarations.h"

// Axes and per-volume solid/wireframe styles are only honoured by the Geant4
// visualisation, so those choices are meaningless while visualisation is off -
// grey them out to say so.
void MyMainFrame::update_vis_mode_ui_state()
{
    bool vis_on = (vis_mode_checkbox->GetState() == kButtonDown);

    show_axes_checkbox->SetEnabled(vis_on);
    det_wireframe_checkbox->SetEnabled(vis_on);
    al_wireframe_checkbox->SetEnabled(vis_on);
    plastic_wireframe_checkbox->SetEnabled(vis_on);
    return;
}

void MyMainFrame::vis_mode_checkbox_clicked()
{
    update_vis_mode_ui_state();
    return;
}
