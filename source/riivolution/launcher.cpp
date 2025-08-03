#include "launcher.h"
#include "usbloader/wdvd.h"
#include "riivolution.h"

#include <ogc/lwp_watchdog.h>
#include <ogc/lwp_threads.h>

#include <malloc.h>


// DEFINES
#define PART_OFFSET			0x00040000
#define APP_INFO_OFFSET		0x2440
#define APP_DATA_OFFSET		(APP_INFO_OFFSET + 0x20)

#define min(a,b) ((a)>(b) ? (b) : (a))
#define max(a,b) ((a)>(b) ? (a) : (b))

#define PLAYLOG_FILE "/mnt/isfs/title/00000001/00000002/data/play_rec.dat"

// TYPEDEFS
typedef void (*AppReport) (const char*, ...);
typedef void (*AppEnter) (AppReport);
typedef int  (*AppLoad) (void**, s32*, s32*);
typedef void* (*AppExit) ();
typedef void (*AppStart) (AppEnter*, AppLoad*, AppExit*);

typedef struct {
	u8 revision[16];
	AppStart start;
	u32 loader_size;
	u32 data_size;
	u8 unused[4];
} app_info;

typedef struct {
    u8 zeroes[64]; // padding
    u32 imet; // "IMET"
    u8 unk[8];  // 0x0000060000000003 fixed, unknown purpose
    u32 sizes[3]; // icon.bin, banner.bin, sound.bin
    u32 flag1; // unknown
    s16 names[10][42]; // Japanese, English, German, French, Spanish, Italian, Dutch, unknown, unknown, Korean
    u8 zeroes_2[588]; // padding
    u8 crypto[16]; // MD5 of 0x40 to 0x640 in header. crypto should be all 0's when calculating final MD5
} __attribute__((packed)) IMET;

typedef struct {
	u32 checksum;
	union {
		u32 data[0x1f];
		struct {
			s16 name[42];
			u64 ticks_boot;
			u64 ticks_last;
			u32 title_id;
			u16 title_gid;
			//u8 padding[18];
		} ATTRIBUTE_PACKED;
	};
} playtime_buf_t;

// CONSTS
static const u32 SOStartupCode[] = {
	0x28000021,
	0x3A40FFE4,
};

static const u16 NWC24iCleanupSocketCode[] = {
	0x7c65, 0x1b78,
	0x3860, 0x0000,
	0x3880, 0x0007,
	0x4800
};

static const u32 __OSLaunchMenuCodeNew[] = {
	0x38C10008,
	0x38800002,
	0x38600001,
	0x38A00000
};

static const u32 __OSLaunchMenuCodeOld[] = {
	0x39010010,
	0x38C00002,
	0x38A00001,
	0x38E00000
};

static const u32 __OSLaunchRiiv[] = {
	0x3F400001, // lis r26, 1
	0x3B5A0001, // addi r26, r26, 1 #0x00010001
	0x3F605249, // lis r27, 0x5249
	0x3B7B4956, // addi r27, r27, 0x4956 #0x52494956
	0x38600000  // li r3, 0
};

// GLOBALS
static char GameName[0x40] ATTRIBUTE_ALIGN(32);
static s16 BannerName[43];
bool disk_subsequent_reset = false;
static u32 fstdata[0x40] ATTRIBUTE_ALIGN(32);
static void *app_address = NULL;

static union {
	u32 partition_info[24];
	app_info app;
} ATTRIBUTE_ALIGN(32);

// FUNCTIONS
static int nullprintf(const char* fmt, ...)
{
	return 0;
}

static void* FindInBuffer(void* buffer, s32 size, const void* tofind, s32 findsize)
{
	for (int i = 0; i < size - findsize; i++, buffer = (u8*)buffer + 1) {
		if (!memcmp(buffer, tofind, findsize))
			return buffer;
	}

	return NULL;
}

const u32* Launcher_GetFstData()
{
	return fstdata;
}


LauncherStatus::Enum Launcher_RVL()
{
	if (WDVD_Read(fstdata, 0x40, 0x420))
		return LauncherStatus::ReadError;

	fstdata[2] <<= 2;
	u8* fstbuffer = (u8*)memalign(32, fstdata[2]);
	if (!fstbuffer)
		return LauncherStatus::OutOfMemory;

	if (WDVD_Read(fstbuffer, fstdata[2], (u64)fstdata[1] << 2))
		return LauncherStatus::ReadError;

	RVL_SetFST(fstbuffer, fstdata[2]);
	BannerName[0] = 0;
	free(fstbuffer);
	return LauncherStatus::OK;
}

LauncherStatus::Enum Launcher_PatchFST()
{
	int difference = RVL_GetFSTSize() - fstdata[2];
	if (difference > 0) {
		difference = ROUND_UP(difference, 0x40);
		// TODO: Check that these two are equal first
		*MEM_ARENA1HIGH = (u8*)*MEM_ARENA1HIGH - difference;
		*MEM_FSTADDRESS = (u8*)*MEM_FSTADDRESS - difference;
		*MEM_FSTADDRESS2 = (u8*)*MEM_FSTADDRESS2 - difference;
		*MEM_FSTSIZE = RVL_GetFSTSize();
	}
	memcpy(*MEM_FSTADDRESS, RVL_GetFST(), RVL_GetFSTSize());


	return LauncherStatus::OK;
}