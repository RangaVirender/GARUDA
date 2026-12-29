#pragma once
#include <string>
#include "class_declarations.h"
#include "TGFileDialog.h" // TGFileDialog, TGFileInfo, kFDOpen

void MyMainFrame::import_energy_dis_file_button_clicked()
{
    TString cwd = gSystem->WorkingDirectory();  // Save current directory

    const char *fileTypes[] = {".ascii files", "*.ascii", 0, 0};

   // Create a file info object
   TGFileInfo energy_dis_file_info;
   energy_dis_file_info.fFileTypes = fileTypes;

   // Open file dialog (modal — safe to delete once it returns)
   TGFileDialog *file_dialog = new TGFileDialog(gClient->GetRoot(), gClient->GetRoot(), kFDOpen, &energy_dis_file_info);
   delete file_dialog;

   // Print selected file path
   if (energy_dis_file_info.fFilename)
    {
      energy_dis_file_path = string(energy_dis_file_info.fFilename);
      // energy_dis_file_path is not yet read by read_sim_params_from_gui(),
      // build_sim_exe_command(), or the .gset save/load code, so picking a
      // file here currently has no effect on the run that follows. Say so
      // plainly rather than logging a misleading success message.
      cout << "\033[33m" << "Selected file: " << energy_dis_file_path
           << " (not yet implemented - this file is not used by the simulation)" << "\033[0m" << endl;
    }
    else
    {
      cout << "No file selected..." << endl;
    }

     gSystem->ChangeDirectory(cwd);  // Restore original directory

     return;
}
