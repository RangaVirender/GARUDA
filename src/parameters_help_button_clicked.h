#pragma once
#include "class_declarations.h"

void MyMainFrame::parameters_help_button_clicked()
{
  // Entry page of the manual. The rest of it - the control reference, panels,
  // batch mode, files, troubleshooting - lives in help/, reached by the links
  // on this page, so only this one path needs to exist for the button to work.
  const char* help_file_name = "help.html";

  if(gSystem->AccessPathName(help_file_name)) // kTRUE means the path does NOT exist
  {
      cout << "\033[31m" << "Error: " << help_file_name
           << " not found. Run GARUDA from the project root." << "\033[0m" << endl;
      return;
  }

  // xdg-open needs an absolute path to build a file:// URL that a browser will
  // accept; a bare relative name would be resolved against the browser's own
  // working directory, not ours. PrependPathName takes a non-const TString&,
  // so help_file_path must be a named variable - it is modified in place.
  TString help_file_path = help_file_name;
  gSystem->PrependPathName(gSystem->pwd(), help_file_path);
  TString help_file_url = "file://" + help_file_path;

  // Background it with "&" so the GUI is not blocked while the browser starts,
  // and silence xdg-open's stdout/stderr, which is noisy on some desktops.
  TString open_help_command = "xdg-open '" + help_file_url + "' >/dev/null 2>&1 &";

  if(gSystem->Exec(open_help_command) != 0)
  {
      cout << "\033[31m" << "Error: could not open " << help_file_name
           << ". Open it in a browser manually." << "\033[0m" << endl;
      return;
  }

  cout << "\033[32m" << "Opened " << help_file_name << " in your browser." << "\033[0m" << endl;
  return;
}
