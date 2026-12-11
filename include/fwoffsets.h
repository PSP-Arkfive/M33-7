#ifndef __FWOFFSETS_H__
#define __FWOFFSETS_H__

/*
 * Firmware dependent patch offsets.
 * Select the target firmware with the FW make variable (make FW=500, make FW=550).
 * FWOFS(v500, v550) expands to the value that matches the selected firmware.
 */
#if _PSP_FW_VERSION == 500
#define FWOFS(v500, v550) (v500)
#define FW_VERSION_STR "5.00"
#elif _PSP_FW_VERSION == 550
#define FWOFS(v500, v550) (v550)
#define FW_VERSION_STR "5.50"
#else
#error "Unsupported _PSP_FW_VERSION, use FW=500 or FW=550"
#endif

#endif
