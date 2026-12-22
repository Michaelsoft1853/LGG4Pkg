#include <Library/PcdLib.h>
#include <Library/ArmLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/HobLib.h>
#include <Library/SerialPortLib.h>
#include <Library/PrintLib.h>
#include <Library/BaseLib.h>

#include <IndustryStandard/ArmStdSmc.h>
#include <Library/ArmSmcLib.h>
#include <Library/PlatformPrePiLib.h>

#include "PlatformUtils.h"
#include <Configuration/DeviceMemoryMap.h>

#include <Chipset/mdp5.h>

#include <Platform/iomap.h>

EFI_STATUS
EFIAPI
SerialPortLocateArea(PARM_MEMORY_REGION_DESCRIPTOR_EX* MemoryDescriptor)
{
  PARM_MEMORY_REGION_DESCRIPTOR_EX MemoryDescriptorEx =
      gDeviceMemoryDescriptorEx;

  // Run through each memory descriptor
  while (MemoryDescriptorEx->Length != 0) {
    if (AsciiStriCmp("PStore", MemoryDescriptorEx->Name) == 0) {
      *MemoryDescriptor = MemoryDescriptorEx;
      return EFI_SUCCESS;
    }
    MemoryDescriptorEx++;
  }

  return EFI_NOT_FOUND;
}

VOID InitializeSharedUartBuffers(VOID)
{
#if USE_MEMORY_FOR_SERIAL_OUTPUT == 1
  PARM_MEMORY_REGION_DESCRIPTOR_EX PStoreMemoryRegion = NULL;
#endif

  INTN* pFbConPosition = (INTN*)(FixedPcdGet32(PcdMipiFrameBufferAddress) + (FixedPcdGet32(PcdMipiFrameBufferWidth) * 
                                                                              FixedPcdGet32(PcdMipiFrameBufferHeight) * 
                                                                              FixedPcdGet32(PcdMipiFrameBufferPixelBpp) / 8));

  *(pFbConPosition + 0) = 0;
  *(pFbConPosition + 1) = 0;

#if USE_MEMORY_FOR_SERIAL_OUTPUT == 1
  // Clear PStore area
  SerialPortLocateArea(&PStoreMemoryRegion);
  UINT8 *base = (UINT8 *)PStoreMemoryRegion->Address;
  for (UINTN i = 0; i < PStoreMemoryRegion->Length; i++) {
    base[i] = 0;
  }
#endif
}

STATIC VOID UartInit(VOID)
{
  SerialPortInitialize();
  InitializeSharedUartBuffers();

  DEBUG((EFI_D_INFO, "\nTianoCore on Nexus 5X (AArch64)\n"));
  DEBUG(
      (EFI_D_INFO, "Firmware version %s built %a %a\n\n",
       (CHAR16 *)PcdGetPtr(PcdFirmwareVersionString), __TIME__, __DATE__));
}

STATIC
BOOLEAN
MdpPipeEnabled (
  IN UINT32 PipeBase
  )
{
  return (MmioRead32(PipeBase + PIPE_SSPP_SRC_SIZE) != 0);
}

STATIC
VOID
MdpConfigurePipe (
  IN UINT32 PipeBase,
  IN UINT32 Width,
  IN UINT32 Format
  )
{
  MmioWrite32(PipeBase + PIPE_SSPP_SRC_FORMAT, Format);
  MmioWrite32(PipeBase + PIPE_SSPP_SRC_UNPACK_PATTERN, 0x03020001);
  MmioWrite32(PipeBase + PIPE_SSPP_SRC_YSTRIDE, Width * 4);
}

/* 
 * Reconfigure the framebuffer to a BGRA 32bpp one (windows requirements)
 *
 * Uses code from https://imbushuo.net/blog/archives/590/ (Little-kernel section)
 */
VOID CheckMdpConfig(VOID)
{
  UINT32 Width = FixedPcdGet32(PcdMipiFrameBufferWidth);

  if (Width > 1080) {
    /* 1440p dual-pipe framebuffer (LG G4, Nexus 6P) */
    BOOLEAN UseVigPipes =
        MdpPipeEnabled(ANGLER_PIPE_BASE) ||
        MdpPipeEnabled(ANGLER_PIPE2_BASE) ||
        !MdpPipeEnabled(BULLHEAD_PIPE_BASE);
    UINT32 LeftPipe = UseVigPipes ? ANGLER_PIPE_BASE : BULLHEAD_PIPE_BASE;
    UINT32 RightPipe = UseVigPipes ? ANGLER_PIPE2_BASE
                                   : BULLHEAD_PIPE_BASE + 0x2000;
    UINT32 LeftFlushBit = UseVigPipes ? 0 : 3;
    UINT32 RightFlushBit = UseVigPipes ? 1 : 4;
    UINT32 Format = UseVigPipes ? 0x000237FF : 0x000236FF;

    DEBUG((EFI_D_INFO, "MDP: %a pipes, %ux%u BGRA\n",
           UseVigPipes ? "VIG" : "RGB", Width,
           FixedPcdGet32(PcdMipiFrameBufferHeight)));

    MdpConfigurePipe(LeftPipe, Width, Format);
    MdpConfigurePipe(RightPipe, Width, Format);

#if SILICON_PLATFORM == 8992
    /*
     * LG G4 (8992) uses destination split: the bootloader stages both
     * pipes on CTL0 and CTL0 splits the output towards both DSI
     * controllers. Flushing only CTL1 (as for the dual-CTL 8994
     * topology) leaves the right pipe running with the bootloader's
     * 24bpp format and stride.
     */
    MmioWrite32(MDP_CTL_0_BASE + CTL_FLUSH,
                BIT(LeftFlushBit) | BIT(RightFlushBit));
#else
    MmioWrite32(MDP_CTL_0_BASE + CTL_FLUSH, BIT(LeftFlushBit));
    MmioWrite32(MDP_CTL_1_BASE + CTL_FLUSH, BIT(RightFlushBit));
#endif
  } else {
    /* Single-pipe framebuffer (Nexus 5X) */
    MmioWrite32(BULLHEAD_PIPE_BASE + PIPE_SSPP_SRC_FORMAT, 0x000236FF);
    MmioWrite32(BULLHEAD_PIPE_BASE + PIPE_SSPP_SRC_UNPACK_PATTERN, 0x03020001);
    MmioWrite32(BULLHEAD_PIPE_BASE + PIPE_SSPP_SRC_YSTRIDE, Width * 4);
    MmioWrite32(MDP_CTL_0_BASE + CTL_FLUSH, (1 << (3)));
  }
}

/* 
 * Turn on autorefresh on command-mode panels 
 * (stock bootloader disables it here).
 *
 * Based on lk2nd code :
 * https://github.com/msm8916-mainline/lk2nd/pull/137/commits/d0492fdd1f5e6ff51a181fd6d4920c62adc1a23e#diff-c75b4efb45794d329b2414b12f0a97190c5fe0d9dd43f33e84969e1c34f5ca99R158
 */
STATIC
VOID
DisplayEnableRefresh(VOID)
{
  UINT32 Width = FixedPcdGet32(PcdMipiFrameBufferWidth);
  UINT32 Height = FixedPcdGet32(PcdMipiFrameBufferHeight);
  UINT32 VsyncCount = 19200000 / (Height * 60);
  UINT32 MdssMdpRev = MmioRead32(MDP_HW_REV);
  UINT32 pp0_base;

  if (MdssMdpRev >= MDSS_MDP_HW_REV_105)
    pp0_base = REG_MDP(0x71000);
  else if (MdssMdpRev >= MDSS_MDP_HW_REV_102)
    pp0_base = REG_MDP(0x12D00);
  else
    pp0_base = REG_MDP(0x21B00);

  /* Set vsync count for 1440p / 2560h panels (Nexus 6P, LG G4) or if not set by bootloader */
  if (Height > 1920 || (MmioRead32(pp0_base + MDP_PP_SYNC_CONFIG_VSYNC) & BIT(19)) == 0) {
    MmioWrite32(pp0_base + MDP_PP_SYNC_CONFIG_VSYNC, VsyncCount | BIT(19));
  }

  /* Enable autorefresh and flush */
  MmioWrite32(pp0_base + MDP_PP_AUTOREFRESH_CONFIG, BIT(31) | AUTOREFRESH_FRAMENUM);

  /*
   * On 8992 the only 1440p part (LG G4) uses a dual-DSI command panel
   * driven through the destination (ping-pong) split: source data is
   * split by PP0 and the slave ping-pong at 0x73000 feeds the second
   * DSI. lk2nd programs autorefresh on the slave block for `dst_split`
   * panels; LG's bootloader keeps the split active but leaves the slave
   * autorefresh off, so the right half of the panel would freeze once
   * the static splash frame is exhausted.
   */
#if SILICON_PLATFORM == 8992
  if (Width > 1080) {
    UINT32 PpbCfg = MmioRead32(REG_MDP(MDP_PPB_0_CONFIG));

    DEBUG((EFI_D_INFO, "MDP: dst-split %a (PPB cfg %08x)\n",
           (PpbCfg & MDP_PPB_DST_SPLIT) ? "on" : "off", PpbCfg));

    if (Height > 1920 || (MmioRead32(MDP_REG_PP_SLAVE_SYNC_CONFIG_VSYNC) & BIT(19)) == 0) {
      MmioWrite32(MDP_REG_PP_SLAVE_SYNC_CONFIG_VSYNC, VsyncCount | BIT(19));
    }

    MmioWrite32(MDP_REG_PP_SLAVE_AUTOREFRESH_CONFIG, BIT(31) | AUTOREFRESH_FRAMENUM);
  }
#endif

  MmioWrite32(MDP_CTL_0_BASE + CTL_START, 1);
}

STATIC
VOID
ClearFramebuffer(VOID)
{
  UINT32 *Fb = (UINT32 *)(UINTN)FixedPcdGet32(PcdMipiFrameBufferAddress);
  UINTN   Count = (FixedPcdGet32(PcdMipiFrameBufferWidth) *
                   FixedPcdGet32(PcdMipiFrameBufferHeight) *
                   FixedPcdGet32(PcdMipiFrameBufferPixelBpp) / 8) / sizeof(UINT32);
  UINTN   i;

  /* The stock bootloader (LK/aboot) leaves its splash logo in the framebuffer.
   * We reconfigure the MDP pipes for UEFI but the old logo pixels are still
   * there; clearing here keeps them from showing through behind UEFI output
   * once autorefresh is enabled. Framebuffer is WRITE_THROUGH mapped so no
   * cache clean is needed. */
  for (i = 0; i < Count; i++) {
    Fb[i] = 0;
  }
}

VOID PlatformInitialize()
{
  /* Drop the LK splash logo so only UEFI output appears on screen. */
  ClearFramebuffer();

  UartInit();

  /* Change the config for Windows */
  CheckMdpConfig();

  /* Display refresh gets disabled by the stock bootloader.
  Enable it so that we'll get a proper framebuffer */
  DisplayEnableRefresh(); //TODO: Check cmd mode vs video mode and apply accordingly
}