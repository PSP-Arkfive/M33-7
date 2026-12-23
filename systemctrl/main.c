#include <pspsdk.h>
#include <fwoffsets.h>
#include <pspkernel.h>
#include <pspinit.h>
#include <psputilsforkernel.h>
#include <psploadcore.h>
#include <pspkdebug.h>
#include <stdio.h>
#include <string.h>
#include <pspsysmem_kernel.h>
#include <oe_malloc.h>
#include <nidresolver.h>

#include "main.h"
#include "sysmodpatches.h"
#include "malloc.h"
#include "umd9660_driver.h"
#include "relocation_compat.h"
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <rebootexconfig.h>

PSP_MODULE_INFO("SystemControl", 0x3007, 2, 1);
#if _PSP_FW_VERSION == 401
const int module_sdk_version = 0x04000110;
#elif _PSP_FW_VERSION == 420
const int module_sdk_version = 0x04020010;
#elif _PSP_FW_VERSION == 421
const int module_sdk_version = 0x04020110;
#else
const int module_sdk_version = 0x5000010;
#endif

#define OE_TAG_KERNEL_500	0xC6BA41D3
#define OE_TAG_GENERIC_KERNEL	0x55668D96
#define OE_TAG_USER_371		0x28796DAA
#define OE_TAG_MS_GAME			0x7316308C
#define OE_TAG_MS_UPDATER		0x3EAD0AEE

static SceUID start_thread;
static SceModule *last_module;
static STMOD_HANDLER stmod_handler = NULL;
static KDEC_HANDLER kdec_handler = NULL;
static MDEC_HANDLER mdec_handler = NULL;

static int idle;

extern int testingtool;
extern int ram2, ram8;

static int (* ProbeExec1)(void *buf, u32 *check);
static int (* PartitionCheck)(void *st0, void *check);
static int (* ProbeExec2)(u8 *buf, u32 *check);
static int (* UnsignCheck)(void *buf, int size, int m);
static int (* KDecrypt)(void *buf, int size, int *retSize, int m);
static int (* SetKeys)(int unk, void *buf);
static int (* MDecrypt)(u32 *tag, u8 *keys, u32 code, void *buf, int size, int *retSize, int m, void *unk0, int unk1, int unk2, int unk3, int unk4);


int sceKernelDcacheWBinvAll();
int sceKernelLoadExecutableObject(char *buf, void *check);
int sceKernelApplyPspRelSection(u32 *a0, void *a1, void *a2, void *a3, void *t0, void *t1);

//static int debug = 0;

/* ELF file header */
typedef struct {
	u32		e_magic;
	u8		e_class;
	u8		e_data;
	u8		e_idver;
	u8		e_pad[9];
	u16		e_type;
	u16		e_machine;
	u32		e_version;
	u32		e_entry;
	u32		e_phoff;
	u32		e_shoff;
	u32		e_flags;
	u16		e_ehsize;
	u16		e_phentsize;
	u16		e_phnum;
	u16		e_shentsize;
	u16		e_shnum;
	u16		e_shstrndx;
} __attribute__((packed)) Elf32_Ehdr;

/* ELF section header */
typedef struct {
	u32		sh_name;
	u32		sh_type;
	u32		sh_flags;
	u32		sh_addr;
	u32		sh_offset;
	u32		sh_size;
	u32		sh_link;
	u32		sh_info;
	u32		sh_addralign;
	u32		sh_entsize;
} __attribute__((packed)) Elf32_Shdr;

typedef struct
{
	u32 p_type;
	u32 p_offset;
	u32 p_vaddr;
	u32 p_paddr;
	u32 p_filesz;
	u32 p_memsz;
	u32 p_flags;
	u32 p_align;
} Elf32_Phdr;

void ClearCaches()
{
	sceKernelIcacheInvalidateAll();
	sceKernelDcacheWritebackInvalidateAll();
}

int IsAddress(void *addr)
{
	u32 u = (u32)addr;

	if (u >= 0x88000000 && u <= 0x883f0000)
		return 1;

	if (u >= 0x08840000 && u <= 0x09FFFFFFF)
		return 1;

	if (u >= 0x08800000 && u <= 0x0883FFFF)
		return 1;

	if (u >= 0x88800000 && u <= 0x8883FFFF)
		return 1;

	return 0;
}

int IsStaticElf(void *buf)
{
	Elf32_Ehdr *header = (Elf32_Ehdr *)buf;

	if (header->e_magic == 0x464C457F && header->e_type == 2)
	{
		return 1;
	}

	return 0;
}

int PatchExec2(void *buf, int *check)
{
	int index = check[0x4C/4];

	if (index < 0)
	{
		index += 3;
	}

	u32 addr = (u32)(buf + index);

	if (addr >= 0x88400000 && addr <= 0x88800000)
	{
		return 0;
	}

	check[0x58/4] = ((u32 *)buf)[index / 4] & 0xFFFF;
	return ((u32 *)buf)[index / 4];
}

int PatchExec3(void *buf, int *check, int isPlain, int res)
{
	if (!isPlain)
	{
		return res;
	}

	if ((u32)check[8/4] >= 0x52)
	{
		if (IsStaticElf(buf))
		{
			check[0x20/4] = 3;
		}

		return res;
	}

	if (!(PatchExec2(buf, check) & 0x0000FF00))
	{
		return res;
	}

	check[0x44/4] = 1;
	return 0;
}

int PatchExec1(void *buf, int *check)
{
	if (((u32 *)buf)[0] != 0x464C457F) /* ELF */
	{
		return -1;
	}

	if (check[8/4] >= 0x120)
	{
		if (check[8/4] != 0x120 && check[8/4] != 0x141
			&& check[8/4] != 0x142 && check[8/4] != 0x143
			&& check[8/4] != 0x140)
		{
			return -1;
		}

		if (check[0x10/4] == 0)
		{
			if (check[0x44/4] != 0)
			{
				check[0x48/4] = 1;
				return 0;
			}

			return -1;
		}

		check[0x48/4] = 1;
		check[0x44/4] = 1;
		PatchExec2(buf, check);

		return 0;
	}
	else if ((u32)check[8/4] >= 0x52)
	{
		return -1;
	}

	if (check[0x44/4] != 0)
	{
		check[0x48/4] = 1;
		return 0;
	}

	return -2;
}

int sceKernelCheckExecFilePatched(int *buf, SceLoadCoreExecFileInfo *check)
{
	int res = PatchExec1(buf, (int *)check);

	if (res == 0)
	{
		return res;
	}

	int isPlain = (((u32 *)buf)[0] == 0x464C457F); /* ELF */

	res = sceKernelCheckExecFile(buf, check);

	return PatchExec3(buf, (int *)check, isPlain, res);
}

int ProbeExec1Patched(void *buf, u32 *check)
{
	int res;
	u16 attr;
	u16 *modinfo;
	u16 realattr;

	res = ProbeExec1(buf, check);

	if (((u32 *)buf)[0] != 0x464C457F)
		return res;

	modinfo = ((u16 *)buf) + (check[0x4C/4] / 2);

	realattr = *modinfo;
	attr = realattr & 0x1E00;

	if (attr != 0)
	{
		u16 attr2 = ((u16 *)check)[0x58/2];
		attr2 &= 0x1e00;


		if (attr2 != attr)
		{
			((u16 *)check)[0x58/2] = realattr;
		}
	}

	if (check[0x48/4] == 0)
		check[0x48/4] = 1;

	return res;
}

u32 buf[256/4];

int PartitionCheckPatched(u32 *st0, u32 *check)
{
	SceUID fd = (SceUID)st0[0x34/4];
	u32 pos;
	u16 attributes;

	if (fd < 0)
		return PartitionCheck(st0, check);

	pos = sceIoLseek(fd, 0, PSP_SEEK_CUR);

	if (pos < 0)
		return PartitionCheck(st0, check);

	/* rewind to beginning */
	sceIoLseek(fd, 0, PSP_SEEK_SET);
	if (sceIoRead(fd, buf, 256) < 256)
	{
		sceIoLseek(fd, pos, PSP_SEEK_SET);
		return PartitionCheck(st0, check);
	}

	/* go to module info offset */
	if (buf[0] == 0x50425000) /* PBP */
	{
		sceIoLseek(fd, buf[0x20/4], PSP_SEEK_SET);
		sceIoRead(fd, buf, 0x14);

		if (buf[0] != 0x464C457F) /* ELF */
		{
			/* Encrypted module */
			sceIoLseek(fd, pos, PSP_SEEK_SET);
			return PartitionCheck(st0, check);
		}

		sceIoLseek(fd, buf[0x20/4]+check[0x4C/4], PSP_SEEK_SET);

		if (!IsStaticElf(buf))
		{
			check[0x10/4] = buf[0x24/4]-buf[0x20/4]; // Allow psar's in decrypted pbp's
		}
	}
	else if (buf[0] == 0x464C457F) /* ELF */
	{
		sceIoLseek(fd, check[0x4C/4], PSP_SEEK_SET);
	}
	else /* encrypted module */
	{
		sceIoLseek(fd, pos, PSP_SEEK_SET);
		return PartitionCheck(st0, check);
	}

	sceIoRead(fd, &attributes, 2);

	if (IsStaticElf(buf))
	{
		check[0x44/4] = 0;
	}
	else
	{
		if (attributes & 0x1000)
		{
			check[0x44/4] = 1;
		}
		else
		{
			check[0x44/4] = 0;
		}
	}

	sceIoLseek(fd, pos, PSP_SEEK_SET);
	return PartitionCheck(st0, check);
}

char *GetStrTab(u8 *buf)
{
	Elf32_Ehdr *header = (Elf32_Ehdr *)buf;
	int i;

	if (header->e_magic != 0x464C457F)
		return NULL;

	u8 *pData = buf+header->e_shoff;

	for (i = 0; i < header->e_shnum; i++)
	{
		if (header->e_shstrndx == i)
		{
			Elf32_Shdr *section = (Elf32_Shdr *)pData;

			if (section->sh_type == 3)
				return (char *)buf+section->sh_offset;
		}

		pData += header->e_shentsize;

	}

	return NULL;
}
int ProbeExec2Patched(u8 *buf, u32 *check)
{
	int res;

	res = ProbeExec2(buf, check);

	if (((u32 *)buf)[0] != 0x464C457F) /* ELF */
		return res;

	if (IsStaticElf(buf))
	{
		// Fake apitype to avoid reject
		if (check[8/4] >= 0x140 && check[8/4] <= 0x144)
			check[8/4] = 0x120;
	}

	if (check[0x4C/4] == 0)
	{
		if (IsStaticElf(buf))
		{
			char *strtab = GetStrTab(buf);

			if (strtab)
			{
				Elf32_Ehdr *header = (Elf32_Ehdr *)buf;
				int i;

				u8 *pData = buf+header->e_shoff;

				for (i = 0; i < header->e_shnum; i++)
				{
					Elf32_Shdr *section = (Elf32_Shdr *)pData;

					if (strcmp(strtab+section->sh_name, ".rodata.sceModuleInfo") == 0)
					{
						check[0x4C/4] = section->sh_offset;
						check[0x58/4] = 0;
					}

					pData += header->e_shentsize;
				}
			}
		}
	}

	return res;
}

u32 sctrlHENFindFunction(const char* szMod, const char* szLib, u32 nid)
{
	struct SceLibraryEntryTable *entry;
	SceModule *pMod;
	void *entTab;
	int entLen;

	pMod = sceKernelFindModuleByName(szMod);

	if (!pMod)
	{
		pMod = sceKernelFindModuleByAddress((u32)szMod);

		if (!pMod)
			return 0;
	}

	LibraryData *data = FindLib(szLib);
	if (data)
	{
		u32 nnid = FindNewNid(data, nid);
		if (nnid)
			nid = nnid;
	}

	int i = 0;

	entTab = pMod->ent_top;
	entLen = pMod->ent_size;
	while(i < entLen)
	{
		int count;
		int total;
		unsigned int *vars;

		entry = (struct SceLibraryEntryTable *) (entTab + i);

		if(!szLib || (entry->libname && !strcmp(entry->libname, szLib)))
		{
			total = entry->stubcount + entry->vstubcount;
			vars = entry->entrytable;

			if(entry->stubcount > 0)
			{
				for(count = 0; count < (entry->stubcount+entry->vstubcount); count++)
				{
					if (vars[count] == nid)
						return vars[count+total];
				}
			}
		}

		i += (entry->len * 4);
	}

	return 0;
}

SceUID sceKernelCreateThreadPatched(const char *name, SceKernelThreadEntry entry, int initPriority,
                             int stackSize, SceUInt attr, SceKernelThreadOptParam *option)
{
	SceUID thid = sceKernelCreateThread(name, entry, initPriority, stackSize, attr, option);

	if (thid >= 0 && strcmp(name, "SceModmgrStart") == 0)
	{
		start_thread = thid;
		last_module = sceKernelFindModuleByAddress((u32)entry);
	}

	return thid;
}

int sceKernelStartThreadPatched(SceUID thid, SceSize arglen, void *argp)
{
	if (thid == start_thread)
	{
		start_thread = -1;

		if (last_module && stmod_handler)
		{
			stmod_handler(last_module);
		}
	}

	return sceKernelStartThread(thid, arglen, argp);
}

STMOD_HANDLER sctrlHENSetStartModuleHandler(STMOD_HANDLER handler)
{
	STMOD_HANDLER res = stmod_handler;

	stmod_handler = (STMOD_HANDLER)(0x80000000 | (u32)handler);
	return res;
}

int OnModuleStart(SceModule *mod)
{
	char *modname = mod->modname;
	u32 text_addr = mod->text_addr;

	if (strcmp(modname, "sceIsofs_driver") == 0)
	{
		if (sceKernelInitApitype() == 0x120)
		{
			PatchIsofsDriver(text_addr);
		}
	}

	else if (strcmp(modname, "sceLowIO_Driver") == 0)
	{
		if (mallocinit() < 0)
		{
			while (1) _sw(0, 0);
		}
	}

	else if (strcmp(modname, "sceUmdCache_driver") == 0)
	{
		PatchUmdCache(text_addr);
	}

	else if (strcmp(modname, "sceUmdMan_driver") == 0)
	{
		PatchUmdMan(text_addr);
	}

	else if (strcmp(modname, "sceMediaSync") == 0)
	{
		PatchInitLoadExecAndMediaSync(text_addr);
	}

	else if (strcmp(modname, "sceImpose_Driver") == 0)
	{
		OnImposeLoad(text_addr);
	}

	else if (strcmp(modname, "sceWlan_Driver") == 0)
	{
		PatchWlan(text_addr);
	}

	else if (strcmp(modname, "scePower_Service") == 0)
	{
		PatchPower(text_addr);
	}

	else if (strcmp(modname, "sceVshBridge_Driver") == 0)
	{
		if (!testingtool)
		{
			int fd = sceIoOpen("flash0:/vsh/etc/version.txt", PSP_O_RDONLY, 0);
			if (fd < 0)
				while(1);

			char buffer[1024];
			int len = sceIoRead(fd, buffer, sizeof(buffer));
			buffer[len] = 0;

			sceIoClose(fd);

			testingtool = strstr(buffer, "TestingTool") ? 2 : 1;
		}
	}

	if (!idle)
	{
		if (sceKernelGetSystemStatus() == 0x20000)
		{
			idle = 1;
			OnSystemStatusIdle();
		}
	}

	return 0;
}

int UnsignCheckPatched(u8 *buf, int size, int m)
{
	int unsigncheck = 0;

	if (((u32 *)buf)[0] == 0x5053507E) // ~PSP
	{
		for (int i = 0; i < 0x58; i++)
		{
			if (buf[0xD4+i] != 0)
			{
				unsigncheck = 1;
				break;
			}
		}
	}

	if (unsigncheck)
	{
		u32 *buf32 = (u32 *)buf;

		if (buf32[0xB8/4] != 0 || buf32[0xBC/4] != 0)
		{
			return UnsignCheck(buf, size, m);
		}
	}

	return 0;
}


int KDecryptPatched(u32 *buf, int size, int *retSize, int m)
{
	u8 *buf8 = (u8 *)buf;

	if (kdec_handler)
	{
		if (kdec_handler((u8 *)buf, size, (u32 *)retSize, m) >= 0)
			return 0;
	}

	if (buf != NULL && retSize != NULL)
	{
		u32 oe_tag = buf[0x130/4];

		if (oe_tag == OE_TAG_KERNEL_500 || oe_tag == OE_TAG_GENERIC_KERNEL)
		{
			if (buf8[0x150] == 0x1F && buf8[0x151] == 0x8B)
			{
				*retSize = buf[0xB0/4];
				memmove(buf, ((u8 *)buf)+0x150, *retSize);

				return 0;
			}
		}
	}

	int res = KDecrypt(buf, size, retSize, m);
	if (res < 0)
	{
		// Enable user modules to load kernel signchecked modules
		if (UnsignCheckPatched(buf8, size, m) >= 0)
		{
			SetKeys(0, (void *)0xbfc00200);
			res = KDecrypt(buf, size, retSize, m);
		}
	}

	return res;
}

int MDecryptPatched(u32 *tag, u8 *keys, u32 code, u32 *buf, int size, int *retSize, int m, void *unk0, int unk1, int unk2, int unk3, int unk4)
{
	u8 *buf8 = (u8 *)buf;

	if (mdec_handler)
	{
		if (mdec_handler(tag, keys, code, (void *)buf, size, (u32 *)retSize, m, unk0, unk1, unk2, (void *)unk3, (void *)unk4) >= 0)
			return 0;
	}

	if (buf != NULL && tag != NULL && retSize != NULL)
	{
		u32 oe_tag = buf[0x130/4];

		if (oe_tag == OE_TAG_USER_371 || oe_tag == OE_TAG_MS_GAME || oe_tag == OE_TAG_MS_UPDATER || oe_tag == 0x8555ABF2)
		{
			if (buf8[0x150] == 0x1F && buf8[0x151] == 0x8B)
			{
				*retSize = buf[0xB0/4];
				memmove(buf, ((u8 *)buf)+0x150, *retSize);

				return 0;
			}
		}
	}

	int res = MDecrypt(tag, keys, code, buf, size, retSize, m, unk0, unk1, unk2, unk3, unk4);
	if (res < 0)
	{
		// Enable user modules to load user signchecked modules
		if (UnsignCheckPatched(buf8, size, m) >= 0)
		{
			res = MDecrypt(tag, keys, code, buf, size, retSize, m, unk0, unk1, unk2, unk3, unk4);
		}
	}

	return res;
}

KDEC_HANDLER sctrlHENRegisterKDecryptHandler(KDEC_HANDLER handler)
{
	KDEC_HANDLER res = kdec_handler;
	kdec_handler = handler;
	return res;
}

MDEC_HANDLER sctrlHENRegisterMDecryptHandler(MDEC_HANDLER handler)
{
	MDEC_HANDLER res = mdec_handler;
	mdec_handler = handler;
	return res;
}

void PatchSyscall(u32 funcaddr, void *newfunc)
{
	u32 *vectors;

	__asm__ volatile ("cfc0 %0, $12" : "=r" (vectors));

	for (int i = 0; i < 0x1000; i++)
	{
		if (vectors[i + 4] == funcaddr)
		{
			vectors[i + 4] = (u32)newfunc;
		}
	}
}

static ApplyPspRelSection originalApplyPspRelSection;

static int ApplyPspRelSectionPatched(uint32_t *bases, uint32_t *addresses,
		uint32_t *sizes, int segments, const PspRelocation *relocations, int count)
{
	return ApplySingleSegmentGpRelocations(originalApplyPspRelSection, bases,
			addresses, sizes, segments, relocations, count);
}

#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#define LOADCORE_420(v420, other) (is_420_03g ? (v420) : (other))
#else
#define LOADCORE_420(v420, other) (other)
#endif

void PatchLoadCore()
{
	SceModule *mod = sceKernelFindModuleByName("sceLoaderCore");
	u32 text_addr = mod->text_addr;
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	int is_420_03g = sceKernelGetModel() == 2;
#endif

	u32 apply_offset = LOADCORE_420(0x5AA8, FWOFS401(0x5AAC, FWOFS(0x5AC8, 0x5ACC, 0x5AC4)));
	u32 call1_offset = LOADCORE_420(0x5248, FWOFS401(0x524C, FWOFS(0x5268, 0x526C, 0x5264)));
	u32 call2_offset = LOADCORE_420(0x530C, FWOFS401(0x5310, FWOFS(0x532C, 0x5330, 0x5328)));
	u32 apply_call = 0x0C000000 | (((text_addr + apply_offset) >> 2) & 0x03FFFFFF);
	if (mod->text_size >= apply_offset + 8 &&
	    _lw(text_addr + apply_offset) == 0x27BDFFD0 &&
	    _lw(text_addr + apply_offset + 4) == 0xAFBE0020 &&
	    _lw(text_addr + call1_offset) == apply_call &&
	    _lw(text_addr + call2_offset) == apply_call) {
		originalApplyPspRelSection = (ApplyPspRelSection)(text_addr + apply_offset);
		MAKE_CALL(text_addr + call1_offset, ApplyPspRelSectionPatched);
		MAKE_CALL(text_addr + call2_offset, ApplyPspRelSectionPatched);
	}
	else {
		Kprintf("M33: unsupported LoadCore relocation call sites\n");
	}

	/* Patch calls and references to sceKernelCheckExecFile */
	_sw((u32)sceKernelCheckExecFilePatched, text_addr + LOADCORE_420(0x84E4, FWOFS401(0x8508, FWOFS502(0x84A4, FWOFS555(0x8514, 0x85D4), 0x84C4, 0x8660))));
	MAKE_CALL(text_addr + FWOFS401(0x160C, FWOFS(0x1628, 0x1628, 0x1578)), sceKernelCheckExecFilePatched);
	MAKE_CALL(text_addr + FWOFS401(0x165C, FWOFS(0x1678, 0x1678, 0x15C8)), sceKernelCheckExecFilePatched);
	MAKE_CALL(text_addr + LOADCORE_420(0x49B8, FWOFS401(0x49BC, FWOFS(0x49D8, 0x49DC, 0x49D4))), sceKernelCheckExecFilePatched);

	/* Change switch table */
	_sw(_lw(text_addr + LOADCORE_420(0x89C8, FWOFS401(0x892C, FWOFS(0x89C0, FWOFS555(0x8A4C, 0x8B10), 0x8B64)))), text_addr + LOADCORE_420(0x89E4, FWOFS401(0x8948, FWOFS(0x89DC, FWOFS555(0x8A68, 0x8B2C), 0x8B80))));

	/* Patch 2 functions called by sceKernelProbeExecutableObject */
	ProbeExec1 = (void *)(text_addr + LOADCORE_420(0x61B8, FWOFS401(0x61BC, FWOFS(0x61D8, 0x61DC, 0x61D4))));
	ProbeExec2 = (void *)(text_addr + LOADCORE_420(0x60D4, FWOFS401(0x60D8, FWOFS(0x60F4, 0x60F8, 0x60F0))));
	MAKE_CALL(text_addr + FWOFS401(0x46B0, FWOFS(0x46D0, 0x46D0, 0x4670)), ProbeExec1Patched);
	MAKE_CALL(text_addr + LOADCORE_420(0x484C, FWOFS401(0x4850, FWOFS(0x486C, 0x486C, 0x4848))), ProbeExec2Patched);

	/* Allow kernel modules to have syscall exports */
	// andi t0, v1, 0x4000 -> lui t0, 0 (5.70 has a single check, using t1)
	_sw(FWOFS401(0x3C080000, FWOFS(0x3C080000, 0x3C080000, 0x3C090000)), text_addr + FWOFS401(0x40BC, FWOFS(0x40DC, 0x40DC, 0x407C)));
	_sw(FWOFS401(0x3C080000, FWOFS(0x3C080000, 0x3C080000, 0x3C090000)), text_addr + FWOFS401(0x40A4, FWOFS(0x40C4, 0x40C4, 0x407C)));

	/* Allow higher firmware modules to load */
	// movz a0, zero, a1 -> mov a0, zero (5.70: bnez a2 -> nop)
	_sw(FWOFS401(0x00002021, FWOFS502(0x00002021, 0x00002021, 0x00002021, 0)), text_addr + LOADCORE_420(0x7CB8, FWOFS401(0x7C9C, FWOFS502(0x7CD8, FWOFS555(0x7D44, 0x7DE4), 0x7CF4, 0x7E40))));

	// Allow ModuleMgrForKernel to load sdk kernel modules
	_sw(0, text_addr + LOADCORE_420(0x6868, FWOFS401(0x684C, FWOFS(0x6888, 0x688C, 0x6884))));
	_sw(0, text_addr + LOADCORE_420(0x686C, FWOFS401(0x6850, FWOFS(0x688C, 0x6890, 0x6888))));

	// Allow ModuleMgrForKernel to load sdk user modules
	_sw(0, text_addr + LOADCORE_420(0x6978, FWOFS401(0x695C, FWOFS(0x6998, 0x699C, 0x6A2C))));
	_sw(0, text_addr + LOADCORE_420(0x697C, FWOFS401(0x6960, FWOFS(0x699C, 0x69A0, 0x6A30))));

	/* Patch init start */
	MAKE_CALL(text_addr + FWOFS401(0x1E40, FWOFS(0x1E5C, 0x1E5C, 0x1DAC)), PatchInit);
	// li a0, 4 -> mov a0, s7 (s1 in 5.70)
	_sw(FWOFS401(0x02E02021, FWOFS(0x02E02021, 0x02E02021, 0x02202021)), text_addr + FWOFS401(0x1E44, FWOFS(0x1E60, 0x1E60, 0x1DB0)));
}

#undef LOADCORE_420

#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#define MODULEMGR_420(v420, other) (is_420_03g ? (v420) : (other))
#else
#define MODULEMGR_420(v420, other) (other)
#endif

void PatchModuleMgr()
{
	SceModule *mod = sceKernelFindModuleByName("sceModuleManager");
	u32 text_addr = mod->text_addr;
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	int is_420_03g = sceKernelGetModel() == 2;
#endif

	/* Patch ModuleMgr sceKernelCheckExec calls */
	MAKE_JUMP(text_addr + MODULEMGR_420(0x8014, FWOFS401(0x8070, FWOFS(0x8024, FWOFS555(0x8328, 0x8478), 0x8038))), sceKernelCheckExecFilePatched);

	/* NoDeviceCheckPatch  */
	_sw(0, text_addr + FWOFS555(0x760, 0x764)); // sceKernelLoadModule (User)
	_sw(0x24020000, text_addr + FWOFS401(0x7BC, FWOFS(0x7BC, FWOFS555(0x7BC, 0x7C0), 0x7C0))); // sceKernelLoadModule (User)

	_sw(0, text_addr + FWOFS401(0x2BE4, FWOFS(0x2BE4, FWOFS555(0x2DEC, 0x2E2C), 0x2CA0))); // sceKernelLoadModuleVSH
	_sw(0, text_addr + FWOFS401(0x2C3C, FWOFS(0x2C3C, FWOFS555(0x2E44, 0x2E84), 0x2CFC))); // sceKernelLoadModuleVSH
	_sw(0x10000009, text_addr + FWOFS401(0x2C68, FWOFS(0x2C68, FWOFS555(0x2E70, 0x2EB0), 0x2D28))); // sceKernelLoadModuleVSH

	_sw(0, text_addr + FWOFS401(0x2F90, FWOFS(0x2F90, FWOFS555(0x3198, 0x31E0), 0x3034))); // sceKernelLoadModule (Kernel)
	_sw(0, text_addr + FWOFS401(0x2FE4, FWOFS(0x2FE4, FWOFS555(0x31EC, 0x3234), 0x308C))); // sceKernelLoadModule (Kernel)
	_sw(0x10000010, text_addr + FWOFS401(0x3010, FWOFS(0x3010, FWOFS555(0x3218, 0x3260), 0x30B8))); // sceKernelLoadModule (Kernel)

	PartitionCheck = (void *)(text_addr + MODULEMGR_420(0x78B4, FWOFS401(0x78C0, FWOFS(0x78F4, FWOFS555(0x7BB8, 0x7D08), 0x785C))));
	MAKE_CALL(text_addr + MODULEMGR_420(0x5EFC, FWOFS401(0x5F08, FWOFS(0x5F3C, FWOFS555(0x61A4, 0x6234), 0x5D8C))), PartitionCheckPatched);
	MAKE_CALL(text_addr + MODULEMGR_420(0x6278, FWOFS401(0x6284, FWOFS(0x62B8, FWOFS555(0x6520, 0x65B0), 0x6108))), PartitionCheckPatched);

	// Add in some patches from TyRaNiD to allow modules before init
	// to be queried with sceKernelQueryModuleInfo
	_sw(0, text_addr + FWOFS401(0x3F6C, FWOFS(0x3F6C, FWOFS555(0x4174, 0x41EC), 0x3F60)));
	_sw(0, text_addr + FWOFS401(0x3FB4, FWOFS(0x3FB4, FWOFS555(0x41BC, 0x4234), 0x3FA8)));
	_sw(0, text_addr + FWOFS401(0x3FCC, FWOFS(0x3FCC, FWOFS555(0x41D4, 0x424C), 0x3FC0)));

	// New Patches in 3.70+ to replace the ApplyPspRelSection stuff
	MAKE_JUMP(text_addr + MODULEMGR_420(0x813C, FWOFS401(0x8140, FWOFS(0x817C, FWOFS555(0x8480, 0x85D0), 0x8138))), sceKernelCreateThreadPatched);
	MAKE_JUMP(text_addr + MODULEMGR_420(0x8184, FWOFS401(0x8188, FWOFS(0x81C4, FWOFS555(0x84C8, 0x8618), 0x8180))), sceKernelStartThreadPatched);
}

#undef MODULEMGR_420

void PatchMemlmd()
{
	SceModule *mod = sceKernelFindModuleByName("sceMemlmd");
	u32 text_addr = mod->text_addr;

	if (sceKernelGetModel() == 0)
	{
#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#if _PSP_FW_VERSION == 401 && defined(FW_TT)
		MAKE_CALL(text_addr + 0x10C4, UnsignCheckPatched);
		MAKE_CALL(text_addr + 0x1118, UnsignCheckPatched);
		UnsignCheck = (void *)(text_addr + 0xEFC);

		MAKE_CALL(text_addr + 0xDFC, KDecryptPatched);
		MAKE_CALL(text_addr + 0xE60, KDecryptPatched);
		KDecrypt = (void *)(text_addr + 0x134);

		SetKeys = (void *)(text_addr + 0x1144);
#else
		MAKE_CALL(text_addr + 0x10D8, UnsignCheckPatched);
		MAKE_CALL(text_addr + 0x112C, UnsignCheckPatched);
		UnsignCheck = (void *)(text_addr + 0xF10);

		MAKE_CALL(text_addr + 0xE10, KDecryptPatched);
		MAKE_CALL(text_addr + 0xE74, KDecryptPatched);
		KDecrypt = (void *)(text_addr + 0x134);

		SetKeys = (void *)(text_addr + 0x1158);
#endif
#else
		MAKE_CALL(text_addr + FWOFS502(0x10D8, FWOFS555(0x10D8, 0x10C4), 0x10C4, 0x1170), UnsignCheckPatched);
		MAKE_CALL(text_addr + FWOFS502(0x112C, FWOFS555(0x112C, 0x1118), 0x1118, 0x11C4), UnsignCheckPatched);
		UnsignCheck = (void *)(text_addr + FWOFS502(0xF10, FWOFS555(0xF10, 0xEFC), 0xEFC, 0xFA8));

		MAKE_CALL(text_addr + FWOFS502(0xE10, FWOFS555(0xE10, 0xDFC), 0xDFC, 0xEA8), KDecryptPatched);
		MAKE_CALL(text_addr + FWOFS502(0xE74, FWOFS555(0xE74, 0xE60), 0xE60, 0xF0C), KDecryptPatched);
		KDecrypt = (void *)(text_addr + 0x134);

		SetKeys = (void *)(text_addr + FWOFS502(0x1158, FWOFS555(0x1158, 0x1144), 0x1144, 0x11F0));
#endif
	}
	else
	{
		MAKE_CALL(text_addr + 0x1170, UnsignCheckPatched);
		MAKE_CALL(text_addr + 0x11c4, UnsignCheckPatched);
		UnsignCheck = (void *)(text_addr + 0x0FA8);

		MAKE_CALL(text_addr + 0xEA8, KDecryptPatched);
		MAKE_CALL(text_addr + 0xF0C, KDecryptPatched);
		KDecrypt = (void *)(text_addr + 0x134);

		SetKeys = (void *)(text_addr + 0x11F0);
	}
}

void PatchMesgLed()
{
	SceModule *mod = sceKernelFindModuleByName("sceMesgLed");
	u32 text_addr = mod->text_addr;

	if (sceKernelGetModel() == 0)
	{
		MAKE_CALL(text_addr + 0x1878, MDecryptPatched); // vsh m 0 sceMesgLed_driver_55E4F665
		MAKE_CALL(text_addr + 0x1DAC, MDecryptPatched); // user m 0 sceMesgLed_driver_DFF0F308
		MAKE_CALL(text_addr + FWOFS401(0x3418, FWOFS(0x3418, FWOFS555(0x34A8, 0x3538), 0x34A8)), MDecryptPatched); // updater pbp m 0 sceMesgLed_driver_AA59DE09
		MAKE_CALL(text_addr + FWOFS401(0x37D4, FWOFS(0x37D4, FWOFS555(0x3864, 0x38F4), 0x3864)), MDecryptPatched); // game pbp m 0 sceMesgLed_driver_5FDB29F3 (world tour soccer ADF305F0)
		MAKE_CALL(text_addr + 0x1E7C, MDecryptPatched);
		MDecrypt = (void *)(text_addr + 0xE0);
	}
	else if(sceKernelGetModel() == 1)
	{
		MAKE_CALL(text_addr + 0x1900, MDecryptPatched); // vsh m 0 sceMesgLed_driver_55E4F665
		MAKE_CALL(text_addr + 0x1EC4, MDecryptPatched); // user m 0 sceMesgLed_driver_DFF0F308
		MAKE_CALL(text_addr + FWOFS401(0x3920, FWOFS(0x3920, 0x39B0, 0x39B0)), MDecryptPatched); // updater pbp m 0 sceMesgLed_driver_AA59DE09
		MAKE_CALL(text_addr + FWOFS401(0x3D6C, FWOFS(0x3D6C, 0x3DFC, 0x3DFC)), MDecryptPatched); // game pbp m 0 sceMesgLed_driver_5FDB29F3 (world tour soccer ADF305F0)
		MAKE_CALL(text_addr + 0x1F54, MDecryptPatched);
		MDecrypt = (void *)(text_addr + 0xE0);
	}
	else if(sceKernelGetModel() == 2)
	{
		MAKE_CALL(text_addr + 0x1900, MDecryptPatched); // vsh m 0 sceMesgLed_driver_55E4F665
		MAKE_CALL(text_addr + 0x1F54, MDecryptPatched); // user m 0 sceMesgLed_driver_DFF0F308
		MAKE_CALL(text_addr + FWOFS(0x3E00, 0x3E90, 0x3E90), MDecryptPatched); // updater pbp m 0 sceMesgLed_driver_AA59DE09
		MAKE_CALL(text_addr + FWOFS(0x4294, 0x4324, 0x4324), MDecryptPatched); // game pbp m 0 sceMesgLed_driver_5FDB29F3 (world tour soccer ADF305F0)
		MAKE_CALL(text_addr + 0x202C, MDecryptPatched);
		MDecrypt = (void *)(text_addr + 0xE0);
	}
	else if(sceKernelGetModel() == 3) // 04g (5.70)
	{
		MAKE_CALL(text_addr + 0x1900, MDecryptPatched); // vsh m 0 sceMesgLed_driver_55E4F665
		MAKE_CALL(text_addr + 0x1F54, MDecryptPatched); // user m 0 sceMesgLed_driver_DFF0F308
		MAKE_CALL(text_addr + 0x3F10, MDecryptPatched); // updater pbp m 0 sceMesgLed_driver_AA59DE09
		MAKE_CALL(text_addr + 0x43A4, MDecryptPatched); // game pbp m 0 sceMesgLed_driver_5FDB29F3
		MAKE_CALL(text_addr + 0x202C, MDecryptPatched);
		MDecrypt = (void *)(text_addr + 0xE0);
	}
	else if(sceKernelGetModel() == 4) // 05g (5.70)
	{
		MAKE_CALL(text_addr + 0x1900, MDecryptPatched); // vsh m 0 sceMesgLed_driver_55E4F665
		MAKE_CALL(text_addr + 0x1FE4, MDecryptPatched); // user m 0 sceMesgLed_driver_DFF0F308
		MAKE_CALL(text_addr + 0x4394, MDecryptPatched); // updater pbp m 0 sceMesgLed_driver_AA59DE09
		MAKE_CALL(text_addr + 0x4870, MDecryptPatched); // game pbp m 0 sceMesgLed_driver_5FDB29F3
		MAKE_CALL(text_addr + 0x20BC, MDecryptPatched);
		MDecrypt = (void *)(text_addr + 0xE0);
	}
}

void PatchInterruptMgr()
{
	SceModule *mod = sceKernelFindModuleByName("sceInterruptManager");
	u32 text_addr = mod->text_addr;

#if _PSP_FW_VERSION == 401 || (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	// Allow kernel-mode syscalls and stop kmem protection regeneration.
#if (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
	if (sceKernelGetModel() == 2)
	{
		_sw(0, text_addr + 0x13A4);
		_sw(0, text_addr + 0x1454);
		_sw(0, text_addr + 0x1458);
	}
	else
#endif
	{
		_sw(0, text_addr + 0x13E4);
		_sw(0, text_addr + 0x1494);
		_sw(0, text_addr + 0x1498);
	}
#else
	// Allow execution of syscalls in kmode
	_sw(0, text_addr + FWOFS(0x145C, 0x145C, 0xD70));

	// Stop kmem protection regeneration
	_sw(0, text_addr + FWOFS(0x150C, 0x150C, 0xDE8));
	_sw(0, text_addr + FWOFS(0x1510, 0x1510, 0xDEC));
#endif
}

int module_start(SceSize args, void *argp)
{
	SetupNidResolver();
	PatchLoadCore();
	PatchModuleMgr();

	PatchMemlmd();
	PatchInterruptMgr();

	ClearCaches();

	// Register primary stmod_handler
	sctrlHENSetStartModuleHandler(OnModuleStart);

	RebootexConfigM33 *reboot_config = (void *)REBOOTEX_CONFIG;
	SEConfigM33 saved_config = { 0 };
	memcpy(&saved_config, reboot_config->config, sizeof(reboot_config->config));
	sctrlSESetUmdFile(reboot_config->iso_filename);
	SetConfig((SEConfig *)&saved_config);
	sctrlSESetBootConfFileIndex(reboot_config->iso_mode);
#if FW_TESTINGTOOL
	// A Testing Tool build always runs on Testing Tool firmware, never trust the stale rebootex value
	testingtool = FW_TESTINGTOOL;
#else
	testingtool = reboot_config->booted150;
#endif
	ram2 = reboot_config->ram2;
	ram8 = reboot_config->ram9;

	ClearCaches();

	return 0;
}

int module_stop(void)
{
	return 0;
}

