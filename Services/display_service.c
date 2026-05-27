#include "display_service.h"
#include "fueling_service.h"
#include "keyboard.h"
#include "Screen.h"

void View_ShowIdle(void)
{
    TM1729_UpdateView(current_vol, current_amt, global_unit_price, FLAG_NONE);
    Keyboard_ClearDisplay();
}
