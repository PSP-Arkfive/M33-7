#ifndef __LIBRARIES_401_H__
#define __LIBRARIES_401_H__

#include <nidresolver.h>

Nids LoadCoreForKernel[] =
{
	{ 0x7BE1421C, 0xE68C43A0 },
	{ 0xCF8A41B1, 0x98D2CF2B },
	{ 0xFB8AE27D, 0xDE312E7A },
	{ 0xCCE4A157, 0xE5FC4B48 },
	{ 0xD8779AC6, 0x0A866139 },
};

Nids InterruptManagerForKernel[] =
{
	{ 0xCDC86B64, 0x424F00D6 },
};

Nids LoadExecForKernel[] =
{
	{ 0x1B97BDB3, 0x6331FC3A },
	{ 0x821BE114, 0x02320D56 },
	{ 0x31DF42BF, 0x4D6C5A67 },
	{ 0x28D0D249, 0x5F2B2E14 },
	{ 0x70901231, 0x9DA0BBBD },
	{ 0xA3D5E142, 0xCA8011A2 },
	{ 0x061D9514, 0x71528FED },
};

Nids SysMemForKernel[] =
{
	{ 0x1C1FBFE7, 0x226457D6 },
	{ 0xC9805775, 0x7A5B790E },
	{ 0x636C953B, 0xED52C3A2 },
	{ 0x7B749390, 0x27CDFCC9 },
	{ 0xB2C7AA36, 0x6E085C78 },
	{ 0x3FC9AE6A, 0x764C9811 },
	{ 0x452E3696, 0x7BB9DF3E },
	{ 0x6373995D, 0x4823B9D9 },
	{ 0xC7E57B9C, 0x887ED503 },
	{ 0x419DB8F4, 0x4CCDD642 },
	{ 0xCF4DE78C, 0x523E300A },
	{ 0xFC114573, 0x12720EDA },
};

Nids ModuleMgrForKernel[] =
{
	{ 0x977DE386, 0x24C5ABC2 },
	{ 0x50F0C1EC, 0x63A3CAFB },
	{ 0x6DE9FF11, 0x2FB2D0DC },
	{ 0xD1FF982A, 0xEC942565 },
	{ 0x2E0911AA, 0xE02425E1 },
};

Nids sceCtrl_driver[] =
{
	{ 0x1F803938, 0xBA664B5E },
};

Nids sceRtc_driver[] =
{
	{ 0xE7C27D1B, 0x1D90BCF2 },
};

Nids sceMesgLed_driver[] =
{
	{ 0xDFF0F308, 0x4AA47071 },
};

Nids scePower_driver[] =
{
	{ 0x733F973B, 0x84680F4B },
	{ 0x90285886, 0x159D7457 },
};

Nids sceUmd[] =
{
	{ 0x5174CDBE, 0x2B924091 },
	{ 0xF2D0EDFB, 0x2171324F },
};

Nids sceUmdMan_driver[] =
{
	{ 0xB5A7A399, 0x322302F5 },
};

Nids sceGpio_driver[] =
{
	{ 0x4250D44A, 0x45CFF0FD },
};

Nids sceVshBridge[] =
{
	{ 0x3881F0E1, 0x9B9904AC },
	{ 0x49B2179B, 0x09D045AB },
	{ 0xED3F2993, 0x52ECF971 },
	{ 0x524EE9AE, 0xD59AD8B6 },
};

LibraryData libraries[] =
{
	{ "LoadCoreForKernel", LoadCoreForKernel, 5 },
	{ "InterruptManagerForKernel", InterruptManagerForKernel, 1 },
	{ "LoadExecForKernel", LoadExecForKernel, 7 },
	{ "SysMemForKernel", SysMemForKernel, 12 },
	{ "ModuleMgrForKernel", ModuleMgrForKernel, 5 },
	{ "sceCtrl_driver", sceCtrl_driver, 1 },
	{ "sceRtc_driver", sceRtc_driver, 1 },
	{ "sceMesgLed_driver", sceMesgLed_driver, 1 },
	{ "scePower_driver", scePower_driver, 2 },
	{ "sceUmd", sceUmd, 2 },
	{ "sceUmdMan_driver", sceUmdMan_driver, 1 },
	{ "sceGpio_driver", sceGpio_driver, 1 },
	{ "sceVshBridge", sceVshBridge, 4 },
};

#endif
