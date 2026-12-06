#include <pspkernel.h>
#include <pspsdk.h>
#include <psperror.h>
#include <pspusb.h>
#include <pspusbstor.h>
#include <string.h>

#include "usb.h"

#define USB_PRODUCT_ID 0x1c8

static int bus_started;
static int storage_started;
static int activated;
static int modules_loaded;
static const char *error_step = "state";

const char *recovery_usb_error_step(void)
{
	return error_step;
}

static int load_usb_module(const char *path)
{
	int status = 0, result, cleanup;
	SceUID module;
	error_step = path + sizeof("flash0:/kd/") - 1;
	module = sceKernelLoadModule(path, 0, NULL);
	if (module == (int)SCE_KERR_EXCLUSIVE_LOAD)
		return 0;
	if (module < 0)
		return module;
	result = sceKernelStartModule(module, strlen(path) + 1, (void *)path, &status, NULL);
	if (result < 0 || status < 0)
	{
		cleanup = sceKernelUnloadModule(module);
		if (cleanup < 0)
			Kprintf("Recovery USB module unload failed: 0x%08X\n", (unsigned int)cleanup);
		return result < 0 ? result : status;
	}
	return 0;
}

int recovery_usb_active(void)
{
	return bus_started || storage_started || activated;
}

int recovery_usb_stop(void)
{
	int result;

	if (activated)
	{
		error_step = "deactivate";
		result = sceUsbDeactivate(USB_PRODUCT_ID);
		if (result < 0)
			return result;
		activated = 0;
	}
	if (storage_started)
	{
		error_step = "stop storage";
		result = sceUsbStop(PSP_USBSTOR_DRIVERNAME, 0, NULL);
		if (result < 0)
			return result;
		storage_started = 0;
	}
	if (bus_started)
	{
		error_step = "stop bus";
		result = sceUsbStop(PSP_USBBUS_DRIVERNAME, 0, NULL);
		if (result < 0)
			return result;
		bus_started = 0;
	}
	return 0;
}

int recovery_usb_start(void)
{
	static const char *const modules[] = {
		"flash0:/kd/semawm.prx",
		"flash0:/kd/usbstor.prx",
		"flash0:/kd/usbstormgr.prx",
		"flash0:/kd/usbstorms.prx",
		"flash0:/kd/usbstorboot.prx"
	};
	unsigned int i;
	int result, cleanup;
	const char *failed_step;

	error_step = "state";
	if (recovery_usb_active())
		return (int)SCE_EBUSY;
	result = sceUsbGetState();
	if (result < 0)
		return result;
	if (result & PSP_USB_ACTIVATED)
		return (int)SCE_EBUSY;

	if (!modules_loaded)
	{
		error_step = "storage state";
		result = sceUsbGetDrvState(PSP_USBSTOR_DRIVERNAME);
		if (result == 1)
			return (int)SCE_EBUSY;
		if (result < 0 && result != (int)PSP_USB_ERROR_DRIVER_NOT_FOUND)
			return result;
		if (result < 0)
		{
			for (i = 0; i < sizeof(modules) / sizeof(modules[0]); i++)
			{
				result = load_usb_module(modules[i]);
				if (result < 0)
					return result;
			}
			error_step = "storage state";
			result = sceUsbGetDrvState(PSP_USBSTOR_DRIVERNAME);
			if (result < 0)
				return result;
			if (result != 2)
				return (int)SCE_EBUSY;
		}
		else if (result != 2)
			return (int)SCE_EBUSY;
		modules_loaded = 1;
	}

	error_step = "storage state";
	result = sceUsbGetDrvState(PSP_USBSTOR_DRIVERNAME);
	if (result < 0)
		return result;
	if (result != 2)
		return (int)SCE_EBUSY;

	error_step = "bus state";
	result = sceUsbGetDrvState(PSP_USBBUS_DRIVERNAME);
	if (result < 0)
		return result;
	if (result == 2)
	{
		error_step = "start bus";
		result = sceUsbStart(PSP_USBBUS_DRIVERNAME, 0, NULL);
		if (result == (int)PSP_USB_ERROR_ALREADY_DONE)
		{
			result = sceUsbGetDrvState(PSP_USBBUS_DRIVERNAME);
			if (result != 1)
				return result < 0 ? result : (int)PSP_USB_ERROR_ALREADY_DONE;
		}
		else if (result < 0)
			return result;
		else
			bus_started = 1;
	}
	else if (result != 1)
		return (int)SCE_EBUSY;
	error_step = "start storage";
	result = sceUsbStart(PSP_USBSTOR_DRIVERNAME, 0, NULL);
	if (result < 0)
		goto failed;
	storage_started = 1;
	error_step = "activate";
	result = sceUsbActivate(USB_PRODUCT_ID);
	if (result < 0)
		goto failed;
	activated = 1;
	return 0;

failed:
	failed_step = error_step;
	cleanup = recovery_usb_stop();
	if (cleanup < 0)
	{
		Kprintf("Recovery USB start failed: 0x%08X; cleanup failed: 0x%08X\n",
		        (unsigned int)result, (unsigned int)cleanup);
		return cleanup;
	}
	error_step = failed_step;
	return result;
}
