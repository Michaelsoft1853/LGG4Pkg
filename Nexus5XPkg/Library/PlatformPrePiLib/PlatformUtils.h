#ifndef _PLATFORM_UTILS_H_
#define _PLATFORM_UTILS_H_

#include <Library/PcdLib.h>

#define BIT(bit) (1 << (bit))

#define ANGLER_PIPE_BASE  0xFD905000
#define ANGLER_PIPE2_BASE 0xFD907000
#define BULLHEAD_PIPE_BASE  0xFD915000

#define MDP_PP_SYNC_CONFIG_VSYNC	0x004
#define MDP_PP_AUTOREFRESH_CONFIG	0x030
#define AUTOREFRESH_FRAMENUM 1

/* Ping-pong (destination) split block. Bit 5 enables the split and is
 * programmed by the bootloader for dual-DSI command panels such as the
 * LG G4; the slave ping-pong then drives the second DSI.
 *
 * The kernel addresses this as mdp_base + 0x334, where mdp_base is the
 * MDP register block at MDP_BASE + 0x1000 (qcom,mdss-mdp-reg-offset), so
 * the absolute offset from MDP_BASE is 0x1334. */
#define MDP_PPB_0_CONFIG	0x1334
#define MDP_PPB_DST_SPLIT	BIT(5)

VOID PlatformInitialize();

#endif /* _PLATFORM_UTILS_H_ */