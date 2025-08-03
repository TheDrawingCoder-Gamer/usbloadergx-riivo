#ifndef _APPLOADER_H_
#define _APPLOADER_H_
#ifdef __cplusplus
#include "riivolution/riivolution_config.h"
#include "usbloader/disc.h"


/* Entry point */
typedef void (*entry_point)(void);

/* Prototypes */
s32 Apploader_Run(entry_point *entry, char * dolpath, u8 alternatedol, u32 alternatedoloffset, RiiDisc* disc, struct discHdr* gameHeader);


#endif
#endif
