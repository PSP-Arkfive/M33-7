#ifndef __LIBRARIES_420_H__
#define __LIBRARIES_420_H__

#include <nidresolver.h>

Nids LoadCoreForKernel[] =
{
	{ 0x7BE1421C, 0x7A6B8BA1 },
	{ 0xCF8A41B1, 0x3350209A },
	{ 0xFB8AE27D, 0x1865AFA6 },
	{ 0xCCE4A157, 0xEC87B945 },
	{ 0xD8779AC6, 0x0B8A9017 },
};

Nids InterruptManagerForKernel[] =
{
	{ 0xCDC86B64, 0x847FD6AC },
};

Nids LoadExecForKernel[] =
{
	{ 0x1B97BDB3, 0x8985FE04 },
	{ 0x821BE114, 0x6504FDC9 },
	{ 0x31DF42BF, 0xF2BFD4AC },
	{ 0x28D0D249, 0x88F9B473 },
	{ 0x70901231, 0x4B666644 },
	{ 0xA3D5E142, 0xD1E9A3D9 },
	{ 0x061D9514, 0x5012BB18 },
};

Nids SysMemForKernel[] =
{
	{ 0x1C1FBFE7, 0x4F92E72C },
	{ 0xC9805775, 0x5450808B },
	{ 0x636C953B, 0x17AA94CD },
	{ 0x7B749390, 0xE3EDC89C },
	{ 0xB2C7AA36, 0x8B66B075 },
	{ 0x3FC9AE6A, 0x8ACC368A },
	{ 0x452E3696, 0x8DFC29BC },
	{ 0x6373995D, 0x74D7B1BF },
	{ 0xC7E57B9C, 0xCF66F072 },
	{ 0x419DB8F4, 0x80E8C038 },
	{ 0xCF4DE78C, 0x97337E44 },
	{ 0xFC114573, 0x1DFCB40D },
};

Nids ModuleMgrForKernel[] =
{
	{ 0x977DE386, 0x5685394B },
	{ 0x50F0C1EC, 0x63527600 },
	{ 0x6DE9FF11, 0xF44D1313 },
	{ 0xD1FF982A, 0x01F0C349 },
	{ 0x2E0911AA, 0x55A7D7C8 },
};

Nids sceCtrl_driver[] =
{
	{ 0x1F803938, 0x670447FA },
};

Nids sceRtc_driver[] =
{
	{ 0xE7C27D1B, 0x64D8AD31 },
};

Nids sceMesgLed_driver[] =
{
	{ 0xDFF0F308, 0x5D9EF2E0 },
};

Nids scePower_driver[] =
{
	{ 0x733F973B, 0x3C9391CC },
	{ 0x90285886, 0x2C5AA94B },
};

Nids sceUmd[] =
{
	{ 0x5174CDBE, 0xC8B5DCA6 },
	{ 0xF2D0EDFB, 0x770A160C },
};

Nids sceUmdMan_driver[] =
{
	{ 0xB5A7A399, 0xFBC1F4BF },
};

Nids sceGpio_driver[] =
{
	{ 0x4250D44A, 0x2F1DC286 },
};

Nids sceVshBridge[] =
{
	{ 0x3881F0E1, 0xB7202B36 },
	{ 0x49B2179B, 0x9E5CEE59 },
	{ 0xED3F2993, 0xE03BF778 },
	{ 0x524EE9AE, 0xABDACD0D },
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
