#ifndef __FWOFFSETS_H__
#define __FWOFFSETS_H__

/*
 * Firmware dependent patch offsets.
 * Select the target firmware with the FW make variable:
 *   make FW=500  retail 5.00
 *   make FW=550  retail 5.50
 *   make FW=570  retail 5.70 (04g/05g)
 *   make FW=401TT  4.01 Testing Tool (01g only)
 *   make FW=502TT  5.02 Testing Tool (01g only)
 *   make FW=555TT  5.55 Testing Tool (01g only)
 *
 * FWOFS(v500, v550, v570) expands to the value that matches the selected firmware.
 * FWOFS401(v401, other) selects a 4.01 value, also used as the 4.20/4.21 baseline.
 * The Testing Tool firmwares inherit the offsets of the retail firmware they are based on
 * (5.02 -> 5.00, 5.55 -> 5.50). Sites where the 5.02 Testing Tool module differs use
 * FWOFS502(v500, v550, v502tt, v570) instead.
 * FWOFS555(v550, v555) is used in place of the 5.50 argument where the 5.55 Testing Tool module differs.
 *
 * FW_TESTINGTOOL is the initial value of the testingtool flag (2 = Testing Tool, 0 = detect at runtime).
 */
#if _PSP_FW_VERSION == 401 || _PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421
#define FWOFS401(v401, other) (v401)
#else
#define FWOFS401(v401, other) (other)
#endif

#if _PSP_FW_VERSION == 555 && defined(FW_TT)
#define FWOFS555(v550, v555) (v555)
#else
#define FWOFS555(v550, v555) (v550)
#endif

#if _PSP_FW_VERSION == 401
#define FWOFS(v500, v550, v570) (v500)
#define FWOFS502(v500, v550, v502tt, v570) (v500)
#define FW_VERSION_STR "4.01"
#if defined(FW_TT)
#define FW_TESTINGTOOL 2
#else
#define FW_TESTINGTOOL 0
#endif
#elif _PSP_FW_VERSION == 420
#define FWOFS(v500, v550, v570) (v500)
#define FWOFS502(v500, v550, v502tt, v570) (v500)
#define FW_VERSION_STR "4.20"
#define FW_TESTINGTOOL 0
#elif _PSP_FW_VERSION == 421
#define FWOFS(v500, v550, v570) (v500)
#define FWOFS502(v500, v550, v502tt, v570) (v500)
#define FW_VERSION_STR "4.21"
#define FW_TESTINGTOOL 0
#elif _PSP_FW_VERSION == 500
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
#elif _PSP_FW_VERSION == 502 && defined(FW_TT)
#define FWOFS(v500, v550, v570) (v500)
#define FWOFS502(v500, v550, v502tt, v570) (v502tt)
#define FW_VERSION_STR "5.02"
#define FW_TESTINGTOOL 2
#elif _PSP_FW_VERSION == 555 && defined(FW_TT)
#define FWOFS(v500, v550, v570) (v550)
#define FWOFS502(v500, v550, v502tt, v570) (v550)
#define FW_VERSION_STR "5.55"
#define FW_TESTINGTOOL 2
#else
#error "Unsupported _PSP_FW_VERSION, use FW=401, 420, 421, 500, 550, 570, 502TT or 555TT"
#endif

#endif
