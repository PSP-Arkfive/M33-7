	.set noreorder

#include "pspstub.s"

	STUB_START "LoadCoreForKernel",0x00090000,0x00010005
	STUB_FUNC  0x0B53340F,sceKernelFindModuleByName
	STUB_END

	STUB_START "UtilsForKernel",0x00090000,0x00020005
	STUB_FUNC  0x920F104A,sceKernelIcacheInvalidateAll
	STUB_FUNC  0xB435DEC5,sceKernelDcacheWritebackInvalidateAll
	STUB_END
