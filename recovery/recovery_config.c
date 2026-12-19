#include <assert.h>
#include <string.h>

#include <pspkernel.h>
#include <psperror.h>
#include "conf.h"
#include <ms_speed.h>

static unsigned char file_data[sizeof(SEConfigM33)];
static int file_size;
static int open_result = 1;
static int close_result;
static int short_write;

SceUID sceIoOpen(const char *path, int flags, SceMode mode)
{
	(void)flags;
	(void)mode;
	assert(strcmp(path, "flash1:/config.se") == 0);
	return open_result;
}

int sceIoRead(SceUID fd, void *data, SceSize size)
{
	(void)fd;
	assert(size == sizeof(file_data));
	memcpy(data, file_data, file_size);
	return file_size;
}

int sceIoWrite(SceUID fd, const void *data, SceSize size)
{
	(void)fd;
	assert(size == sizeof(file_data));
	file_size = short_write ? size - 1 : size;
	memcpy(file_data, data, file_size);
	return file_size;
}

int sceIoClose(SceUID fd)
{
	(void)fd;
	return close_result;
}

int main(void)
{
	SEConfigM33 config = { 0 };
	SEConfigM33 loaded;

	assert(sizeof(config) == 116);
	config.magic = SECONFIG_MAGIC_M33;
	config.umdmode = MODE_NP9660;
	config.usbcharge = 1;
	config.versiontxt = 1;
	config.fastms = MS_SPEED_VSH | MS_SPEED_POPS;
	config.bootconffileindex = 7;
	memcpy(file_data, &config, sizeof(config));
	file_size = sizeof(config);
	assert(SE_GetConfig(&loaded) == 0);
	loaded.skiplogo = 1;
	assert(SE_SetConfig(&loaded) == 0);
	assert(SE_GetConfig(&loaded) == 0);
	assert(loaded.skiplogo == 1 && loaded.umdmode == MODE_NP9660);
	assert(loaded.usbcharge == 1 && loaded.versiontxt == 1);
	assert(loaded.fastms == (MS_SPEED_VSH | MS_SPEED_POPS));
	assert(loaded.bootconffileindex == 7 && file_size == sizeof(config));

	file_size--;
	assert(SE_GetConfig(&loaded) < 0);
	file_size = sizeof(config);
	memset(file_data, 0, sizeof(file_data));
	assert(SE_GetConfig(&loaded) < 0);
	open_result = (int)SCE_ERROR_ERRNO_ENOENT;
	memset(&loaded, 0xff, sizeof(loaded));
	assert(SE_GetConfig(&loaded) == 0 && loaded.umdmode == 0);
	open_result = (int)SCE_ERROR_ERRNO_EIO;
	assert(SE_GetConfig(&loaded) < 0);
	open_result = 1;
	short_write = 1;
	assert(SE_SetConfig(&config) < 0);
	short_write = 0;
	close_result = -1;
	assert(SE_SetConfig(&config) < 0);
	return 0;
}
