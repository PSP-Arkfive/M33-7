#ifndef RECOVERY_LAUNCH_H
#define RECOVERY_LAUNCH_H

#include <pspkerneltypes.h>

#define RECOVERY_VSH_ARG "M33_VSH_RECOVERY"
#define RECOVERY_EVENT_EXIT 1
#define RECOVERY_EVENT_CONFIG_CHANGED 2

typedef struct {
	char magic[sizeof(RECOVERY_VSH_ARG)];
	SceUID exit_event;
} RecoveryVshArgs;

#endif
