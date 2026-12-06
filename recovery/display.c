#include <pspkernel.h>
#include <psperror.h>
#include <string.h>

#include "display.h"
#include "mydebug.h"
#include "recovery_launch.h"

int recovery_take_display(SceSize args, const void *argp)
{
	const RecoveryVshArgs *launch = argp;
	if (args != sizeof(*launch) || !launch ||
	    memcmp(launch->magic, RECOVERY_VSH_ARG, sizeof(RECOVERY_VSH_ARG)) != 0)
		return 0;
	if (launch->exit_event < 0)
		return (int)SCE_ERROR_ERRNO_EINVAL;

	return myDebugScreenStartOverlay();
}

int recovery_release_display(void)
{
	return myDebugScreenStopOverlay();
}
