#include <pspsdk.h>
#include <pspkernel.h>
#include <psperror.h>

#include <string.h>
#include "conf.h"

int SE_GetConfig(SEConfigM33 *config)
{
	SceUID fd;
	int read;
	
	memset(config, 0, sizeof(*config));
	fd = sceIoOpen("flash1:/config.se", PSP_O_RDONLY, 0644);

	if (fd < 0)
	{
		return fd == (int)SCE_ERROR_ERRNO_ENOENT ? 0 : fd;
	}

	read = sceIoRead(fd, config, sizeof(*config));
	if (sceIoClose(fd) < 0 || read != sizeof(*config) || config->magic != CONFIG_MAGIC)
		return -1;

	return 0;
}

int SE_SetConfig(SEConfigM33 *config)
{
	SceUID fd = sceIoOpen("flash1:/config.se", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);

	if (fd < 0)
	{
		return -1;
	}

	config->magic = CONFIG_MAGIC;

	if (sceIoWrite(fd, config, sizeof(*config)) != sizeof(*config))
	{
		sceIoClose(fd);
		return -1;
	}

	return sceIoClose(fd) < 0 ? -1 : 0;
}


