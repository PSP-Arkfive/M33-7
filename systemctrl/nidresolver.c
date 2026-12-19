#include <pspsdk.h>
#include <string.h>

#include "main.h"
#include "fwoffsets.h"
#if _PSP_FW_VERSION == 401
#include "libraries_401.h"
#elif (_PSP_FW_VERSION == 420 || _PSP_FW_VERSION == 421)
#include "libraries_420.h"
#elif _PSP_FW_VERSION == 570
#include "libraries_570.h"
#else
#include "libraries.h"
#endif

#define J_OPCODE	0x08000000
#define JAL_OPCODE	0x0C000000
#define NOP	0x00000000
#define MAKE_CALL(a, f) _sw(JAL_OPCODE | (((u32)(f) >> 2)  & 0x03ffffff), a)
#define REDIRECT_FUNCTION(a, f) _sw(J_OPCODE | (((u32)(f) >> 2)  & 0x03ffffff), a);  _sw(NOP, a+4);

static LLE_HANDLER lle_handler = NULL;

void sctrlHENRegisterLLEHandler(LLE_HANDLER handler)
{
	lle_handler = handler;
}

static int (* aLinkLibEntries)(SceLibraryStubTable *imports, SceSize size, int user, int cs);

LibraryData *FindLib(const char *lib)
{
	if (!lib)
		return NULL;

	for (int i = 0; i < sizeof(libraries) / sizeof(libraries[0]); i++)
	{
		if (strcmp(lib, libraries[i].name) == 0)
			return &libraries[i];
	}

	return NULL;
}

u32 FindNewNid(LibraryData *lib, u32 nid)
{
	for (int i = 0; i < lib->nnids; i++)
	{
		if (lib->nids[i].oldnid == nid)
			return lib->nids[i].newnid;
	}

	return 0;
}

int aLinkLibEntriesPatched(SceLibraryStubTable *imports, SceSize size)
{
	u32 stubTab = (u32)imports;

	for (int i = 0; i < size; i += (((SceLibraryStubTable *)(stubTab + i))->len * 4))
	{
		SceLibraryStubTable *import = (SceLibraryStubTable *)(stubTab + i);

		if (lle_handler)
		{
			lle_handler(import);
		}

		LibraryData *data = FindLib(import->libname);
		if (data)
		{
			for (int j = 0; j < import->stubcount; j++)
			{
				u32 nnid = FindNewNid(data, import->nidtable[j]);
				if (nnid)
				{
					import->nidtable[j] = nnid;
				}
			}
		}
	}

	ClearCaches();

	return aLinkLibEntries(imports, size, 0, 0);
}

void SetupNidResolver()
{
	SceModule *mod = sceKernelFindModuleByName("sceLoaderCore");
	u32 text_addr = mod->text_addr;

	// Nids resolver patch
	MAKE_CALL(text_addr + FWOFS401(0x127C, FWOFS(0x1298, 0x1298, 0x11E8)), aLinkLibEntriesPatched);
	aLinkLibEntries = (void *)(text_addr + FWOFS401(0x3448, FWOFS(0x3468, 0x3468, 0x3340)));
}
