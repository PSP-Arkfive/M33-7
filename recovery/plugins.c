#include <pspkernel.h>
#include <psperror.h>
#include <psppower.h>
#include <kubridge.h>
#include <stdio.h>
#include <string.h>

#include <plugin_list.h>
#include "menu.h"
#include "mydebug.h"
#include "plugins.h"

#define MAX_PLUGINS 128

typedef struct {
	const char *path;
	const char *mode;
	char data[PLUGIN_LIST_MAX_SIZE + 1];
	int size;
} PluginFile;

typedef struct {
	int file;
	PluginLine line;
	char label[64];
} PluginEntry;

static PluginFile files[] = {
	{ .path = "ms0:/seplugins/vsh.txt", .mode = "VSH" },
	{ .path = "ms0:/seplugins/game.txt", .mode = "GAME" },
	{ .path = "ms0:/seplugins/pops.txt", .mode = "POPS" },
	{ .path = "ef0:/seplugins/vsh.txt", .mode = "VSH" },
	{ .path = "ef0:/seplugins/game.txt", .mode = "GAME" },
	{ .path = "ef0:/seplugins/pops.txt", .mode = "POPS" }
};
static PluginEntry entries[MAX_PLUGINS];
static char *menu_items[MAX_PLUGINS + 1];
static char scratch[PLUGIN_LIST_MAX_SIZE + 1];
static const char *error_file;

static int readList(const char *path, char *buffer, int *size)
{
	SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
	int result = 0, close_result;
	*size = 0;
	if (fd < 0)
		return fd;
	while (*size <= PLUGIN_LIST_MAX_SIZE)
	{
		result = sceIoRead(fd, buffer + *size, PLUGIN_LIST_MAX_SIZE + 1 - *size);
		if (result <= 0)
			break;
		*size += result;
	}
	close_result = sceIoClose(fd);
	if (result < 0)
		return result;
	if (close_result < 0)
		return close_result;
	return *size > PLUGIN_LIST_MAX_SIZE ? (int)SCE_ERROR_ERRNO_EFBIG : 0;
}

static int loadLists(void)
{
	int count = 0;
	int model = kuKernelGetModel();
	error_file = "PSP model";
	if (model < 0)
		return model;
	int file_count = model == 4 ? 6 : 3;
	menu_items[0] = "Back";
	for (int i = 0; i < file_count; i++)
	{
		PluginFile *file = &files[i];
		int result = readList(file->path, file->data, &file->size);
		if (result == (int)SCE_ERROR_ERRNO_ENOENT || result == (int)SCE_ERROR_ERRNO_ENODEV)
			continue;
		error_file = file->path;
		if (result < 0)
			return result;
		int offset = 0;
		PluginLine line;
		while ((result = pluginListNext(file->data, file->size, &offset, &line)) != 0)
		{
			if (result < 0)
				return (int)SCE_ERROR_ERRNO_EINVAL;
			if (count == MAX_PLUGINS)
				return (int)SCE_ERROR_ERRNO_EFBIG;
			PluginEntry *entry = &entries[count];
			int name = line.path_start;
			for (int j = 0; j < line.path_length; j++)
				if (file->data[line.path_start + j] == '/')
					name = line.path_start + j + 1;
			entry->file = i;
			entry->line = line;
			int name_length = line.path_start + line.path_length - name;
			if (model == 4)
				snprintf(entry->label, sizeof(entry->label), "%.*s [%s/%s] (%s)",
				         name_length < 30 ? name_length : 30, file->data + name,
				         file->mode, i < 3 ? "ms0" : "ef0",
				         line.enabled ? "Enabled" : "Disabled");
			else
				snprintf(entry->label, sizeof(entry->label), "%.*s [%s] (%s)",
				         name_length < 30 ? name_length : 30, file->data + name,
				         file->mode, line.enabled ? "Enabled" : "Disabled");
			menu_items[++count] = entry->label;
		}
	}
	return count;
}

static int saveToggle(PluginEntry *entry)
{
	PluginFile *file = &files[entry->file];
	PluginLine *line = &entry->line;
	int size, result, written, close_result;

	error_file = file->path;
	result = readList(file->path, scratch, &size);
	if (result < 0)
		return result;
	if (size != file->size || memcmp(scratch, file->data, size) != 0)
		return (int)SCE_EBUSY;

	int at = line->state_length ? line->state_start : line->path_start + line->path_length;
	int extra = line->state_length ? 0 : 2;
	if (size + extra > PLUGIN_LIST_MAX_SIZE)
		return (int)SCE_ERROR_ERRNO_EFBIG;
	memcpy(scratch, file->data, at);
	if (line->state_length)
		scratch[at] = line->enabled ? '0' : '1';
	else
	{
		scratch[at] = ' ';
		scratch[at + 1] = '1';
	}
	memcpy(scratch + at + (line->state_length ? 1 : 2),
	       file->data + at + line->state_length,
	       size - at - line->state_length);
	size += extra;
	SceUID fd = sceIoOpen(file->path, PSP_O_WRONLY, 0);
	if (fd < 0)
		return fd;
	SceOff position = sceIoLseek(fd, at, PSP_SEEK_SET);
	if (position != at)
	{
		close_result = sceIoClose(fd);
		return position < 0 ? (int)position :
		       close_result < 0 ? close_result : (int)SCE_ERROR_ERRNO_EIO;
	}
	int write_size = line->state_length ? 1 : size - at;
	written = 0;
	while (written < write_size)
	{
		result = sceIoWrite(fd, scratch + at + written, write_size - written);
		if (result <= 0)
			break;
		written += result;
	}
	close_result = sceIoClose(fd);
	if (written != write_size || close_result < 0)
		return result < 0 ? result : close_result < 0 ? close_result : (int)SCE_ERROR_ERRNO_EIO;
	return 0;
}

void pluginManager(void)
{
	int selected = 0;
	for (;;)
	{
		myDebugScreenClear();
		int count = loadLists();
		if (count < 0)
		{
			myDebugScreenPrintf(" > Plugin list %s: 0x%08X", error_file, (unsigned int)count);
			sceKernelDelayThread(2500000);
			return;
		}
		if (selected > count)
			selected = count;
		int choice = doMenu(menu_items, count + 1, selected,
		                    "\nM33 Recovery mode\nPlugins", 2, 7);
		if (choice <= 0)
		{
			myDebugScreenPrintf(" > Back...");
			sceKernelDelayThread(1000000);
			return;
		}
		selected = choice;
		int result = saveToggle(&entries[choice - 1]);
		if (result < 0)
		{
			myDebugScreenPrintf(" > Cannot save %s: 0x%08X", error_file, (unsigned int)result);
			sceKernelDelayThread(2500000);
			return;
		}
		scePowerTick(0);
	}
}
