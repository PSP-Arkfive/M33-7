#include <assert.h>
#include <string.h>

#include "../satelite/main.c"

int configchanged;
static int save_result;
static int load_result;
static int start_result;
static int start_status;
static int unload_result;
static int event_create_result = 9;
static int event_delete_result;
static int stop_result;
static int stop_status;
static int read_result;
static SEConfigM33 saved_config;
static int load_calls;
static int start_calls;
static int unload_calls;
static int stop_calls;
static int event_delete_calls;

int sctrlSESetConfig(SEConfig *value)
{
	assert(value == (SEConfig *)&config);
	return save_result;
}

SceUID kuKernelLoadModule(const char *path, int flags, SceKernelLMOption *option)
{
	assert(strcmp(path, "flash0:/vsh/module/recovery.prx") == 0);
	assert(flags == 0 && option == NULL);
	load_calls++;
	return load_result;
}

int sceKernelStartModule(SceUID module, SceSize size, void *args, int *status, SceKernelSMOption *option)
{
	RecoveryVshArgs *launch = args;
	assert(module == load_result && size == sizeof(*launch) &&
	       memcmp(launch->magic, RECOVERY_VSH_ARG, sizeof(launch->magic)) == 0 &&
	       launch->exit_event == event_create_result && option == NULL);
	start_calls++;
	*status = start_status;
	return start_result;
}

SceUID sceKernelCreateEventFlag(const char *name, int attr, int bits, SceKernelEventFlagOptParam *opt)
{
	assert(strcmp(name, "RecoveryExit") == 0 && attr == 0 && bits == 0 && !opt);
	return event_create_result;
}

int sceKernelDeleteEventFlag(int event)
{
	assert(event == event_create_result);
	event_delete_calls++;
	return event_delete_result;
}

int sceKernelStopModule(SceUID module, SceSize size, void *args, int *status, SceKernelSMOption *option)
{
	assert(module == load_result && size == 0 && !args && !option);
	stop_calls++;
	*status = stop_status;
	return stop_result;
}

int sctrlSEGetConfig(SEConfig *value)
{
	memcpy(value, &saved_config, sizeof(saved_config));
	return read_result;
}

int sceKernelUnloadModule(SceUID module)
{
	assert(module == load_result);
	unload_calls++;
	return unload_result;
}

int main(void)
{
	int cleanup = 0;
	configchanged = 1;
	save_result = -10;
	assert(launch_recovery(&cleanup) == -10 && !load_calls && configchanged);

	save_result = 0;
	event_create_result = -15;
	assert(launch_recovery(&cleanup) == -15 && !load_calls);
	event_create_result = 9;
	load_result = -11;
	assert(launch_recovery(&cleanup) == -11 && load_calls == 1 && !configchanged);
	assert(!start_calls && event_delete_calls == 1);

	load_result = 7;
	start_result = -12;
	unload_result = -13;
	assert(launch_recovery(&cleanup) == -12 && cleanup == -13 && unload_calls == 1 && event_delete_calls == 2);

	start_result = 7;
	start_status = -14;
	unload_result = 0;
	assert(launch_recovery(&cleanup) == -14 && cleanup == 0 && unload_calls == 2 && event_delete_calls == 3);

	start_status = 0;
	assert(launch_recovery(&cleanup) == 0 && start_calls == 3 && unload_calls == 2);
	recovery_exit_flags = RECOVERY_EVENT_EXIT | RECOVERY_EVENT_CONFIG_CHANGED;
	stop_result = -16;
	assert(finish_recovery() == -16 && stop_calls == 1 && unload_calls == 2);
	stop_result = 0;
	unload_result = -17;
	assert(finish_recovery() == -17 && stop_calls == 2 && unload_calls == 3);
	unload_result = 0;
	read_result = -18;
	assert(finish_recovery() == -18 && stop_calls == 2 && unload_calls == 4);
	read_result = sizeof(saved_config);
	saved_config.magic = SECONFIG_MAGIC_M33;
	saved_config.skiplogo = 1;
	saved_config.usbcharge = 1;
	assert(finish_recovery() == 0 && event_delete_calls == 4);
	assert(config.skiplogo == 1 && config.usbcharge == 1);
	return 0;
}
