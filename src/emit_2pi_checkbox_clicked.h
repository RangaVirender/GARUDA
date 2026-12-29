#pragma once
#include "class_declarations.h"

// Slot for the "Emit into 2pi only" tick. Not an optional_component (it
// enables no entries of its own), so it only mirrors the box into the durable
// emit_2pi_on flag and the status string the sim command line carries -
// rad_source_selected() disables the box for the nuclei source, and a disabled
// TGButton forgets its checked flag, so the flag is the record.
void MyMainFrame::emit_2pi_checkbox_clicked()
{
   emit_2pi_on = (emit_2pi_checkbox->GetState() == kButtonDown);
   emit_2pi_status_string = emit_2pi_on ? "emit_2pi" : "emit_4pi";

   if (emit_2pi_on)
       cout << "\033[33m" << "Emission restricted to the 2pi hemisphere facing the detector "
            << "(efficiencies are still reported per decay)" << "\033[0m" << endl;
   else
       cout << "\033[33m" << "Emission over the full 4pi" << "\033[0m" << endl;

   return;
}

// See the declaration: 0.5 of the sphere in 2pi mode, all of it otherwise.
// One run of N events in 2pi mode therefore stands for N/fraction = 2N decays
// of an isotropic source, which is what the exported efficiencies divide by.
//
// Read off emit_2pi_status_string rather than the emit_2pi_on preference: for
// a nuclei source the tick is ignored and read_sim_params_from_gui() puts
// "emit_4pi" there, matching what the sim was actually told to do.
double MyMainFrame::emitted_solid_angle_fraction() const
{
   return (emit_2pi_status_string == "emit_2pi") ? 0.5 : 1.0;
}
