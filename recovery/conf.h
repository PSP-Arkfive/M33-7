#ifndef __CONF_H__

#define __CONF_H__

#include <systemctrl_se.h>

#define CONFIG_MAGIC	0x47434553

int SE_GetConfig(SEConfigM33 *config);
int SE_SetConfig(SEConfigM33 *config);


#endif

