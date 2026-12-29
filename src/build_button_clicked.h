#pragma once
#include <string> // to_string
#include "class_declarations.h"

bool MyMainFrame::run_cmake()
{
    cout << "\033[33m" << "Running CMAKE..." << "\033[0m" << endl;

    TString cmake_command = "cd src/build && cmake ../sim";

    int cmake_status_int = gSystem->Exec(cmake_command);
    if(cmake_status_int != 0)
     {
       cout << "\033[31m" << "Error: CMAKE failed." << "\033[0m" << endl;
       return false;
     }

    cout << "\033[32m" << "CMAKE completed successfully." << "\033[0m" << endl;
    return true;
}

bool MyMainFrame::run_make()
{
    int no_of_threads_int = no_of_threads_entry->GetNumber();
    no_of_threads_string = to_string(no_of_threads_int);

    cout << "\033[33m" << "Running MAKE using " << no_of_threads_int << " cores..." << "\033[0m" << endl;

    TString make_command = "cd src/build && make -j"+no_of_threads_string;

    int make_status_int = gSystem->Exec(make_command);// >> append to log file
    if( make_status_int != 0)
     {
       cout << "\033[31m" << "Error: MAKE failed." << "\033[0m" << endl;
       return false;
     }

    cout << "\033[32m" << "MAKE completed successfully." << "\033[0m" << endl;
    return true;
}

// cmake and make are never useful on their own - make needs the makefiles cmake
// generates - so one button runs both and stops at the first failure.
void MyMainFrame::build_button_clicked()
{
    status_label->SetText("  Working...  ");
    status_label->SetTextColor(kOrange + 7);
    disable_everything();

    // Paint the "Working..." label before the blocking Exec() calls below.
    gClient->ProcessEventsFor(this);

    if(run_cmake() && run_make())
    {
        cout << "\033[32m" << "Build finished. Click on Run Simulation to proceed." << "\033[0m" << endl;
    }

    status_label->SetText("");
    enable_everything();
    return;
}
