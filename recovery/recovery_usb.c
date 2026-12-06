#include <assert.h>
#include <string.h>

#include <pspkernel.h>
#include <psperror.h>
#include <pspusb.h>
#include <pspusbstor.h>

#include "usb.h"

static int usb_state;
static int module_calls;
static int module_failure_at;
static int module_start_failure;
static int module_unloads;
static int storage_driver_state = (int)PSP_USB_ERROR_DRIVER_NOT_FOUND;
static int bus_driver_state = 2;
static int bus_already_started;
static int start_failure;
static int activate_failure;
static int deactivate_failure;
static int stop_failure;
static int bus_starts, bus_stops, storage_starts, storage_stops;

SceUID sceKernelLoadModule(const char *path, int flags, SceKernelLMOption *option)
{
	assert(strncmp(path, "flash0:/kd/", 11) == 0);
	assert(flags == 0 && option == NULL);
	module_calls++;
	if (module_calls == module_failure_at)
		return -11;
	return module_calls == 2 ? (int)SCE_KERR_EXCLUSIVE_LOAD : module_calls;
}

int sceKernelStartModule(SceUID module, SceSize size, void *args, int *status, SceKernelSMOption *option)
{
	assert(module > 0 && size == strlen(args) + 1 && option == NULL);
	*status = module_start_failure ? -19 : 0;
	if (strstr(args, "usbstorboot.prx") != NULL && !module_start_failure)
		storage_driver_state = 2;
	return module;
}
int sceKernelUnloadModule(SceUID module) { assert(module > 0); module_unloads++; return 0; }
int sceUsbGetDrvState(const char *name)
{
	if (strcmp(name, PSP_USBBUS_DRIVERNAME) == 0)
		return bus_driver_state;
	assert(strcmp(name, PSP_USBSTOR_DRIVERNAME) == 0);
	return storage_driver_state;
}
int sceUsbGetState(void) { return usb_state; }
int sceUsbStart(const char *name, int size, void *args)
{
	assert(size == 0 && args == NULL);
	if (strcmp(name, PSP_USBBUS_DRIVERNAME) == 0)
	{
		bus_starts++;
		if (bus_already_started)
		{
			bus_driver_state = 1;
			return (int)PSP_USB_ERROR_ALREADY_DONE;
		}
		return start_failure == 1 ? -12 : 0;
	}
	assert(strcmp(name, PSP_USBSTOR_DRIVERNAME) == 0);
	storage_starts++;
	return start_failure == 2 ? -13 : 0;
}
int sceUsbStop(const char *name, int size, void *args)
{
	assert(size == 0 && args == NULL);
	if (strcmp(name, PSP_USBBUS_DRIVERNAME) == 0)
	{
		bus_stops++;
		return stop_failure == 1 ? -14 : 0;
	}
	assert(strcmp(name, PSP_USBSTOR_DRIVERNAME) == 0);
	storage_stops++;
	return stop_failure == 2 ? -15 : 0;
}
int sceUsbActivate(u32 pid) { assert(pid == 0x1c8); return activate_failure ? -17 : 0; }
int sceUsbDeactivate(u32 pid) { assert(pid == 0x1c8); return deactivate_failure ? -18 : 0; }
void Kprintf(const char *format, ...) { (void)format; }

int main(void)
{
	usb_state = PSP_USB_ACTIVATED;
	assert(recovery_usb_start() == (int)SCE_EBUSY && module_calls == 0);
	usb_state = 0;
	module_failure_at = 3;
	assert(recovery_usb_start() == -11 && !recovery_usb_active());
	module_failure_at = 0;
	module_start_failure = 1;
	assert(recovery_usb_start() == -19 && module_unloads == 1);
	module_start_failure = 0;
	assert(recovery_usb_start() == 0 && recovery_usb_active());
	assert(recovery_usb_start() == (int)SCE_EBUSY);
	deactivate_failure = 1;
	assert(recovery_usb_stop() == -18 && recovery_usb_active());
	deactivate_failure = 0;
	stop_failure = 2;
	assert(recovery_usb_stop() == -15 && recovery_usb_active());
	stop_failure = 0;
	assert(recovery_usb_stop() == 0 && !recovery_usb_active());

	start_failure = 2;
	assert(recovery_usb_start() == -13 && !recovery_usb_active());
	assert(bus_stops == 2 && storage_stops == 2);
	start_failure = 0;
	activate_failure = 1;
	stop_failure = 1;
	assert(recovery_usb_start() == -14 && recovery_usb_active());
	stop_failure = 0;
	assert(recovery_usb_stop() == 0 && !recovery_usb_active());
	assert(recovery_usb_start() == -17 && !recovery_usb_active());
	activate_failure = 0;
	assert(recovery_usb_start() == 0 && recovery_usb_stop() == 0);
	bus_driver_state = 1;
	{
		int starts = bus_starts, stops = bus_stops;
		assert(recovery_usb_start() == 0 && recovery_usb_stop() == 0);
		assert(bus_starts == starts && bus_stops == stops);
		bus_driver_state = 2;
		bus_already_started = 1;
		assert(recovery_usb_start() == 0 && recovery_usb_stop() == 0);
		assert(bus_starts == starts + 1 && bus_stops == stops);
	}
	return 0;
}
