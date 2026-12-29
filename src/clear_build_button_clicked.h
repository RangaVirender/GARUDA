#pragma once
#include "class_declarations.h"

void MyMainFrame::clear_build_button_clicked()
{
    // AccessPathName returns kTRUE when the path does NOT exist. Without this
    // guard a missing src/build is only caught by the "&&" below, and the
    // failure is silent because the exit status is thrown away.
    if(gSystem->AccessPathName("src/build"))
    {
        cout << "\033[31m" << "Error: src/build not found. Run GARUDA from the project root." << "\033[0m" << endl;
        return;
    }

    // "./*" rather than "*" so a file named e.g. "-rf" cannot be read as a flag.
    TString clear_build_command = "cd src/build && rm -rf ./*";

    int clear_build_status_int = gSystem->Exec(clear_build_command);
    if(clear_build_status_int != 0)
    {
        cout << "\033[31m" << "Error: could not clear the build folder." << "\033[0m" << endl;
        return;
    }

    cout << "\033[32m" << "Build folder cleared successfully. Click on Build to proceed." << "\033[0m"  << endl;
    return;
}
