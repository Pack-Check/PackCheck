#include "ModeManager.h"

static CartMode currentMode = MODE_ACTIVE;

bool initModeManager()
{
    currentMode = MODE_ACTIVE;
    return true;
}

void setCartMode(CartMode mode)
{
    currentMode = mode;
}

CartMode getCartMode()
{
    return currentMode;
}