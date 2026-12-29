#pragma once
#include "class_declarations.h"

void MyMainFrame::exit_button_clicked()
{ 
    gApplication->Terminate(0); // Gracefully exit the application
}

void MyMainFrame::CloseWindow()
{
    gApplication->Terminate(0);  // Stops the ROOT event loop
}
