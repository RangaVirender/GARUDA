#pragma once
#include "class_declarations.h"

void MyMainFrame::batch_quantity_selected(Int_t id)
{
    batch_quantity_int = id;
    update_batch_ui_state();
    return;
}
