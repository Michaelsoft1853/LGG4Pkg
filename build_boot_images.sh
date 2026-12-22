#!/usr/bin/bash
set -e

device="${1}"
build_type="${2:-DEBUG}"
devicelower="$(tr '[:upper:]' '[:lower:]' <<< "${device}")"

# Default boot image offsets (used by the Nexus 5X / 6P ports).
KERNEL_OFFSET=0x00008000
RAMDISK_OFFSET=0x02000000
TAGS_OFFSET=0x01e00000

case "${device}" in
Nexus6P)
ARCH_DIR="Nexus6P-AARCH64"
EFI_FD_NAME="MSM8994_EFI.fd"
DTB="ImageResources/Angler/msm8994-huawei-angler.dtb"
OUT_IMG="ImageResources/Angler/uefi_angler.img"
    ;;
Nexus5X)
ARCH_DIR="Nexus5X-AARCH64"
EFI_FD_NAME="MSM8992_EFI.fd"
DTB="ImageResources/Bullhead/msm8992_lge_bullhead.dtb"
OUT_IMG="ImageResources/Bullhead/uefi_bullhead.img"
    ;;
LGG4)
ARCH_DIR="LGG4-AARCH64"
EFI_FD_NAME="MSM8992_EFI.fd"
# Use the single H815 FDT (board-id 0xb64) instead of the four-variant blob.
# The target device is the H815 specifically, as I dont own any other variant.
# force-selected by aboot if board-id matching fails.
DTB="ImageResources/LGG4/msm8992_lge_h815.dtb"
OUT_IMG="ImageResources/LGG4/uefi_g4.img"
# G4 stock boot image layout (BOARD_KERNEL_BASE 0x0, AOSP defaults).
KERNEL_OFFSET=0x00008000
RAMDISK_OFFSET=0x01000000
TAGS_OFFSET=0x00000100
    ;;
*)
echo "Bootimages: Invalid platform: ${device}" 1>&2
exit 1
    ;;
esac

FV_DIR="workspace/Build/${ARCH_DIR}/${build_type}_GCC5/FV"
EFI_FD="${FV_DIR}/${EFI_FD_NAME}"

if [ ! -f "${EFI_FD}" ]; then
echo "Unable to find build artifacts (${EFI_FD})." 1>&2
exit 1
fi

cat "BootShim/BootShim.bin" "${EFI_FD}" > "${FV_DIR}/BootShim${EFI_FD_NAME}"
gzip -c < "${FV_DIR}/BootShim${EFI_FD_NAME}" > "${FV_DIR}/BootShim${EFI_FD_NAME}.gz"
cat "${FV_DIR}/BootShim${EFI_FD_NAME}.gz" "${DTB}" > "${FV_DIR}/Image.gz-dtb"

ramdisk="$(mktemp)"
printf "\0" > "${ramdisk}"

python3 "ImageResources/mkbootimg.py" \
--kernel "${FV_DIR}/Image.gz-dtb" \
--ramdisk "${ramdisk}" \
--base 0x00000000 \
--pagesize 4096 \
--kernel_offset "${KERNEL_OFFSET}" \
--ramdisk_offset "${RAMDISK_OFFSET}" \
--tags_offset "${TAGS_OFFSET}" \
-o "${OUT_IMG}"
ret=$?

rm -f "${ramdisk}"

if [ ${ret} -ne 0 ]; then
echo "Failed to build ${OUT_IMG}" 1>&2
exit 1
fi

echo "Built ${OUT_IMG}"