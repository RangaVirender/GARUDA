#pragma once
#include "class_declarations.h"

void MyMainFrame::disable_everything()
{
   for (auto& def : lockout_buttons)
      if (!def.can_disable || def.can_disable())
         def.button->SetState(kButtonDisabled);
}

void MyMainFrame::enable_everything()
{
   for (auto& def : lockout_buttons)
      def.button->SetState((!def.can_enable || def.can_enable()) ? kButtonUp : kButtonDisabled);
}
