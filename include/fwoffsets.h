#ifndef __FWOFFSETS_H__
#define __FWOFFSETS_H__

/*
 * Firmware dependent patch offsets.
 * Select the target firmware with the FW make variable:
 *   make FW=500  retail 5.00
 *   make FW=550  retail 5.50
 *   make FW=570  retail 5.70 (04g/05g)
 *   make FW=502  5.02 Testing Tool (01g only)
 *   make FW=555  5.55 Testing Tool (01g only, offsets are not mapped yet)
 *
 * FWOFS(v500, v550, v570) expands to the value that matches the selected firmware.
 * The Testing Tool firmwares inherit the offsets of the retail firmware they are based on
 * (5.02 -> 5.00, 5.55 -> 5.50). Sites where the Testing Tool module differs use
 * FWOFS502(v500, v550, v502tt, v570) instead.
 *
 * FW_TESTINGTOOL is the initial value of the testingtool flag (2 = Testing Tool, 0 = detect at runtime).
 */
#if _PSP_FW_VERSION == 500
#define FWOFS(v500, v550, v570) (v500)
#define FWOFS502(v500, v550, v502tt, v570) (v500)
#define FW_VERSION_STR "5.00"
#define FW_TESTINGTOOL 0
#elif _PSP_FW_VERSION == 550
#define FWOFS(v500, v550, v570) (v550)
#define FWOFS502(v500, v550, v502tt, v570) (v550)
#define FW_VERSION_STR "5.50"
#define FW_TESTINGTOOL 0
#elif _PSP_FW_VERSION == 570
#define FWOFS(v500, v550, v570) (v570)
#define FWOFS502(v500, v550, v502tt, v570) (v570)
#define FW_VERSION_STR "5.70"
#define FW_TESTINGTOOL 0
#elif _PSP_FW_VERSION == 502
#define FWOFS(v500, v550, v570) (v500)
#define FWOFS502(v500, v550, v502tt, v570) (v502tt)
#define FW_VERSION_STR "5.02"
#define FW_TESTINGTOOL 2
#elif _PSP_FW_VERSION == 555
#warning "5.55 Testing Tool offsets are not mapped yet, 5.50 offsets are used"
#define FWOFS(v500, v550, v570) (v550)
#define FWOFS502(v500, v550, v502tt, v570) (v550)
#define FW_VERSION_STR "5.55"
#define FW_TESTINGTOOL 2
#else
#error "Unsupported _PSP_FW_VERSION, use FW=500, 550, 570, 502 or 555"
#endif

#endif
