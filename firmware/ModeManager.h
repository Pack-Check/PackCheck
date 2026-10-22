#ifndef MODE_MANAGER_H
#define MODE_MANAGER_H

enum CartMode
{
    MODE_ACTIVE,
    MODE_MAINTENANCE
};

bool initModeManager();

void setCartMode(CartMode mode);

CartMode getCartMode();

#endif