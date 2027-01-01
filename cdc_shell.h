/*
 * Control shell on the single USB CDC interface.
 */

#ifndef CDC_SHELL_H
#define CDC_SHELL_H

#include "dirtyJtagConfig.h"

#if CTRL_SHELL_EN
void cdc_shell_task(void);
#endif

#endif
