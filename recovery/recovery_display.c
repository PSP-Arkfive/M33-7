#include <assert.h>
#include <string.h>

#include <psptypes.h>
#include "recovery_launch.h"
#include "display.h"

static int start_result;
static int start_calls;
static int stop_calls;

int myDebugScreenStartOverlay(void)
{
	start_calls++;
	return start_result;
}

int myDebugScreenStopOverlay(void)
{
	stop_calls++;
	return 0;
}

int main(void)
{
	RecoveryVshArgs launch = { RECOVERY_VSH_ARG, 4 };

	assert(recovery_take_display(0, NULL) == 0 && start_calls == 0);
	assert(recovery_take_display(4, "test") == 0 && start_calls == 0);
	start_result = -1;
	assert(recovery_take_display(sizeof(launch), &launch) < 0);
	assert(start_calls == 1 && stop_calls == 0);
	start_result = 0;
	assert(recovery_take_display(sizeof(launch), &launch) == 0);
	assert(start_calls == 2);
	assert(recovery_release_display() == 0);
	assert(stop_calls == 1);
	launch.exit_event = -1;
	assert(recovery_take_display(sizeof(launch), &launch) < 0 && start_calls == 2);
	return 0;
}
