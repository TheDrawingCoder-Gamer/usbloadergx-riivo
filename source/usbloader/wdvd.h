#ifndef _WDVD_H_
#define _WDVD_H_

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* Prototypes */
s32 WDVD_Init(void);
s32 WDVD_Close(void);
s32 WDVD_GetHandle(void);
s32 WDVD_Reset(void);
s32 WDVD_ReadDiskId(void *);
s32 WDVD_Seek(u64);
s32 WDVD_Offset(u64);
s32 WDVD_StopLaser(void);
s32 WDVD_StopMotor(void);
s32 WDVD_OpenPartition(u64 offset, u8 *ios);
s32 WDVD_ClosePartition(void);
s32 WDVD_UnencryptedRead(void *, u32, u64);
s32 WDVD_Read(void *, u32, u64);
s32 WDVD_WaitForDisc(void);
s32 WDVD_GetCoverStatus(u32 *);
s32 WDVD_SetUSBMode(const u8 *, s32);
s32 WDVD_Eject(void);
s32 WDVD_Read_Disc_BCA(void *);
s32 WDVD_SetFragList(int device, void *fraglist, int size);
s32 WDVD_RVL_AddFile(const char* filename);
s32 WDVD_RVL_AddShift(u64 original, u64 offset, u32 length);
s32 WDVD_RVL_AddPatch(int file, u64 offset, u32 fileoffset, u32 length);
s32 WDVD_RVL_AddEmu(const char* nandpath, const char* external, int clone);
s32 WDVD_RVL_DLC(const char* path);
s32 WDVD_RVL_SetShiftBase(u64 shiftbase);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif

