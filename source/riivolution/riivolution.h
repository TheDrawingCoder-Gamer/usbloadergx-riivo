#ifndef _RIIVOLUTION_H_
#define _RIIVOLUTION_H_

#ifdef __cplusplus
#include <gccore.h>
#include <vector>


#include "usbloader/disc.h"
#include <usbloader/wbfs.h>

#include <string.h>

#include "usbloader/fstfile.h"

namespace PatchType { enum Enum {
	Patch = 0,
	Shift,
	File
}; }

int RVL_Initialize();
void RVL_Close();
void RVL_SetFST(void* address, u32 size);
void* RVL_GetFST();
int RVL_SetFileProvider(const char* path);
u32 RVL_GetFSTSize();
int RVL_SetClusters(bool clusters);
void RVL_SetAlwaysShift(bool shift);
int RVL_Allocate(PatchType::Enum type, int num);
int RVL_SetShiftBase(u64 shift);
int RVL_AddShift(u64 original, u64 offset, u32 length);
int RVL_AddEmu(const char* nandpath, const char* external, int clone);

u64 RVL_GetShiftOffset(u32 length);
FST_ENTRY* RVL_FindNode(const char* fstname);

struct RiiDisc;

extern std::vector<int> Mounted;
extern std::vector<int> ToMount;
extern RiiDisc Disc;

void RVL_Patch(RiiDisc* disc, struct discHdr* gameHeader);
void RVL_PatchMemory(RiiDisc* disc, struct discHdr* gameHeader, void* memory = NULL, u32 length = 0);
void RVL_Unmount();

static inline u64 RVL_GetShiftOffset() { return RVL_GetShiftOffset(0); }

#define ROUND_UP(p, round) \
	((p + round - 1) & ~(round - 1))

#endif
#endif