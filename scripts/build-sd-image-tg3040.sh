#!/usr/bin/env bash
# Builds a flashable PortalOS SD image for Trimui Brick (TG3040 / Allwinner A133P):
# - Official Trimui Brick SD base (RetroArch + Libretro cores kept intact)
# - Pre-installed PortMaster (Apps/PortMaster + Data/ports + Roms/PORTS)
# - Classic retro ROM folders (GB, GBC, GBA, FC, SFC, PS, MD, MS, GG, SEGACD, AMIGA, PCE, FBNEO)
# - Retro-inspired 4:3 Brick bootlogo (bootlogo-tg3040.bmp)
# - PPSSPP intentionally NOT pre-installed (available optionally in the PortalOS App Store)
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SD_STAGE="${ROOT_DIR}/dist/PortalOS-TG3040-SD"
OUT_IMG="${PORTAL_OUT_IMG:-${ROOT_DIR}/dist/PortalOS-TG3040-Brick-SD.img}"
STOCK_BASE="${ROOT_DIR}/vendor/brick-stock/tg3040_Brick_SD_base_package_20241105.zip"
PORTMASTER_ZIP="${ROOT_DIR}/vendor/portmaster/trimui.portmaster.zip"
TG_BIN="${ROOT_DIR}/build/tg3040/portal-xmb"

if [[ ! -x "${TG_BIN}" ]]; then
  echo "[PortalOS TG3040] Binary not found — running build-tg3040.sh..."
  "${ROOT_DIR}/scripts/build-tg3040.sh"
fi

if [[ ! -f "${STOCK_BASE}" ]]; then
  echo "[PortalOS TG3040] Downloading official Trimui Brick SD base..."
  mkdir -p "$(dirname "${STOCK_BASE}")"
  curl -fsSL -o "${STOCK_BASE}.part" \
    "https://github.com/trimui/assets_brick/releases/download/20241105/tg3040_Brick_SD_base_package_20241105.zip"
  mv "${STOCK_BASE}.part" "${STOCK_BASE}"
fi

if [[ ! -f "${PORTMASTER_ZIP}" ]]; then
  echo "[PortalOS TG3040] Downloading TrimUI PortMaster (pre-installed on Brick)..."
  mkdir -p "$(dirname "${PORTMASTER_ZIP}")"
  curl -fsSL -o "${PORTMASTER_ZIP}.part" \
    "https://github.com/PortsMaster/PortMaster-GUI/releases/latest/download/trimui.portmaster.zip"
  mv "${PORTMASTER_ZIP}.part" "${PORTMASTER_ZIP}"
fi

echo "[PortalOS TG3040] Staging SD card filesystem in ${SD_STAGE}..."
rm -rf "${SD_STAGE}"
mkdir -p "${SD_STAGE}"

# 1. Extract official TG3040 Brick SD base (keep RetroArch & cores, remove stock PPSSPP)
TMP_BASE="/tmp/portalos-tg3040-base"
rm -rf "${TMP_BASE}"
mkdir -p "${TMP_BASE}"
if command -v 7z >/dev/null 2>&1; then
  7z x -y -o"${TMP_BASE}" "${STOCK_BASE}" >/dev/null
elif command -v bsdtar >/dev/null 2>&1; then
  bsdtar -xf "${STOCK_BASE}" -C "${TMP_BASE}"
else
  unzip -q "${STOCK_BASE}" -d "${TMP_BASE}"
fi
shopt -s dotglob nullglob
SUBS=("${TMP_BASE}"/*)
if [[ ${#SUBS[@]} -eq 1 && -d "${SUBS[0]}" ]]; then
  mv "${SUBS[0]}/"* "${SD_STAGE}/"
else
  mv "${TMP_BASE}/"* "${SD_STAGE}/"
fi
shopt -u dotglob nullglob
rm -rf "${TMP_BASE}"

rm -rf "${SD_STAGE}/Apps/user_guide" "${SD_STAGE}/Apps/BootRetroArch" "${SD_STAGE}/Emus/PPSSPP"

# 2. Pre-install PortMaster (/Apps/PortMaster) AND register PortMaster and RetroArch
#    (the Brick's default boot UI) in /PortalOS/apps/
echo "[PortalOS TG3040] Pre-installing PortMaster & RetroArch apps..."
unzip -o -q "${PORTMASTER_ZIP}" -d "${SD_STAGE}"
mkdir -p "${SD_STAGE}/Data/ports" "${SD_STAGE}/Data/home" "${SD_STAGE}/Roms/PORTS" \
         "${SD_STAGE}/System/etc" "${SD_STAGE}/System/resources" "${SD_STAGE}/PortalOS/apps"
: > "${SD_STAGE}/Apps/PortMaster/.portalos-managed"

PRE_CACHE="${ROOT_DIR}/vendor/preinstalled-apps"
mkdir -p "${PRE_CACHE}"
python3 - "${ROOT_DIR}/assets/app_store/catalog.json" "${PRE_CACHE}" "${SD_STAGE}/PortalOS/apps" <<'PY'
import hashlib, json, pathlib, shutil, subprocess, sys, zipfile
cat_path, cache_dir, apps_dir = map(pathlib.Path, sys.argv[1:4])
catalog = json.loads(cat_path.read_text())
# JukaHub is no longer pre-installed: PortalRetro is the Brick's home screen;
# JukaHub stays in the App Store.
for app_id in ("portmaster", "retroarch"):
    entry = next((a for a in catalog["apps"] if a["id"] == app_id), None)
    if not entry:
        continue
    url = entry["download"]["url"]
    zpath = cache_dir / f"{app_id}-{entry['version']}.zip"
    if not zpath.exists():
        print(f"[PortalOS TG3040] Downloading pre-installed app: {app_id} {entry['version']}...")
        subprocess.run(["curl", "-fsSL", "-o", str(zpath) + ".part", url], check=True)
        pathlib.Path(str(zpath) + ".part").rename(zpath)
    want = entry["download"].get("sha256", "")
    got = hashlib.sha256(zpath.read_bytes()).hexdigest()
    if want and got != want:
        zpath.unlink()
        sys.exit(f"[PortalOS TG3040] sha256 mismatch for {app_id} {entry['version']}: {got} != {want}")
    dst = apps_dir / app_id
    if dst.exists():
        shutil.rmtree(dst)
    tmp = cache_dir / f".extract-{app_id}"
    if tmp.exists():
        shutil.rmtree(tmp)
    tmp.mkdir(parents=True)
    with zipfile.ZipFile(zpath) as zf:
        zf.extractall(tmp)
    # Flatten single top-level directory if zip wrapped in <app_id>/
    items = list(tmp.iterdir())
    src = items[0] if (len(items) == 1 and items[0].is_dir() and (items[0] / "app.json").exists()) else tmp
    shutil.copytree(src, dst)
    shutil.rmtree(tmp)
    print(f"[PortalOS TG3040] Pre-installed /PortalOS/apps/{app_id}/ (v{entry['version']})")
PY
chmod +x "${SD_STAGE}/PortalOS/apps/"*/*.sh "${SD_STAGE}/PortalOS/apps/"*/bin/* 2>/dev/null || true

# 3. Install PortalOS TG3040 binaries, assets, boot hooks, and classic retro directories
mkdir -p "${SD_STAGE}/PortalOS/bin" \
         "${SD_STAGE}/PortalOS/certs" \
         "${SD_STAGE}/Apps/PortalOS" \
         "${SD_STAGE}/.tmp_update" \
         "${SD_STAGE}/trimui/app" \
         "${SD_STAGE}/Roms/GB" \
         "${SD_STAGE}/Roms/GBC" \
         "${SD_STAGE}/Roms/GBA" \
         "${SD_STAGE}/Roms/FC" \
         "${SD_STAGE}/Roms/SFC" \
         "${SD_STAGE}/Roms/PS" \
         "${SD_STAGE}/Roms/MD" \
         "${SD_STAGE}/Roms/MS" \
         "${SD_STAGE}/Roms/GG" \
         "${SD_STAGE}/Roms/SEGACD" \
         "${SD_STAGE}/Roms/AMIGA" \
         "${SD_STAGE}/Roms/PCE" \
         "${SD_STAGE}/Roms/FBNEO" \
         "${SD_STAGE}/Imgs" \
         "${SD_STAGE}/Bios" \
         "${SD_STAGE}/Music" \
         "${SD_STAGE}/Pictures" \
         "${SD_STAGE}/Videos" \
         "${SD_STAGE}/Themes"

cp "${TG_BIN}" "${SD_STAGE}/PortalOS/bin/portal-xmb"
chmod +x "${SD_STAGE}/PortalOS/bin/portal-xmb"
if [[ -x "${ROOT_DIR}/build/tg3040/portal-powerd" ]]; then
  cp "${ROOT_DIR}/build/tg3040/portal-powerd" "${SD_STAGE}/PortalOS/bin/portal-powerd"
  chmod +x "${SD_STAGE}/PortalOS/bin/portal-powerd"
fi

cp "${ROOT_DIR}/target/tg3040/certs/cacert.pem" "${SD_STAGE}/PortalOS/certs/cacert.pem"
if [[ -f "${ROOT_DIR}/target/tg3040/umtprd/umtprd" ]]; then
  cp "${ROOT_DIR}/target/tg3040/umtprd/umtprd" "${SD_STAGE}/PortalOS/bin/umtprd"
  chmod +x "${SD_STAGE}/PortalOS/bin/umtprd"
  mkdir -p "${SD_STAGE}/PortalOS/licenses"
  cp "${ROOT_DIR}/target/tg3040/umtprd/LICENSE" "${SD_STAGE}/PortalOS/licenses/umtprd-GPL-3.0.txt" 2>/dev/null || true
  cp "${ROOT_DIR}/target/tg3040/umtprd/SOURCE" "${SD_STAGE}/PortalOS/licenses/umtprd-SOURCE.txt" 2>/dev/null || true
fi
if [[ -x "${ROOT_DIR}/target/tg3040/fatresize" ]]; then
  cp "${ROOT_DIR}/target/tg3040/fatresize" "${SD_STAGE}/PortalOS/bin/fatresize"
  chmod +x "${SD_STAGE}/PortalOS/bin/fatresize"
fi

cp -r "${ROOT_DIR}/assets" "${SD_STAGE}/PortalOS/"
# The Brick has no XMB: no XMB themes or theme store catalog.
rm -rf "${SD_STAGE}/PortalOS/assets/themes" "${SD_STAGE}/PortalOS/assets/theme_store"
cp "${ROOT_DIR}/target/tg3040/"*.sh "${SD_STAGE}/PortalOS/"
date +%s > "${SD_STAGE}/PortalOS/build_epoch.txt"
printf 'tg3040\n' > "${SD_STAGE}/PortalOS/ota_device.txt"
chmod +x "${SD_STAGE}/PortalOS/"*.sh
cp "${ROOT_DIR}/target/tg3040/.tmp_update/updater" "${SD_STAGE}/.tmp_update/updater"
cp "${ROOT_DIR}/target/tg3040/.tmp_update/tg3040.sh" "${SD_STAGE}/.tmp_update/tg3040.sh"
chmod +x "${SD_STAGE}/.tmp_update/updater" "${SD_STAGE}/.tmp_update/tg3040.sh"
cp "${ROOT_DIR}/target/tg3040/trimui/app/MainUI" "${SD_STAGE}/trimui/app/MainUI"
cp "${ROOT_DIR}/target/tg3040/trimui/app/runtrimui.sh" "${SD_STAGE}/trimui/app/runtrimui.sh"
chmod +x "${SD_STAGE}/trimui/app/MainUI" "${SD_STAGE}/trimui/app/runtrimui.sh"
cp -r "${ROOT_DIR}/target/tg3040/Apps/." "${SD_STAGE}/Apps/"
chmod +x "${SD_STAGE}/Apps/"*"/launch.sh" 2>/dev/null || true
# No XMB themes: the Brick's PortalRetro has its own (src/ui/brick_theme.cpp).

chmod -R a+rwX "${SD_STAGE}"
if [[ -n "${SUDO_UID:-}" && -n "${SUDO_GID:-}" ]]; then
  chown -R "${SUDO_UID}:${SUDO_GID}" "${SD_STAGE}"
fi

USED_MB="$(du -sm "${SD_STAGE}" | awk '{print $1}')"
if [[ -n "${PORTAL_SD_SIZE_GB:-}" ]]; then
  IMG_MB=$((PORTAL_SD_SIZE_GB * 1024 - 64))
else
  IMG_MB=$((USED_MB + 512))
  if (( IMG_MB < 2200 )); then IMG_MB=2200; fi
fi
PART_OFFSET=$((1024 * 1024))

echo "[PortalOS TG3040] Creating ${IMG_MB} MiB FAT32 SD image at ${OUT_IMG}..."
rm -f "${OUT_IMG}"
truncate -s "${IMG_MB}M" "${OUT_IMG}"
parted -s "${OUT_IMG}" mklabel msdos
parted -s "${OUT_IMG}" mkpart primary fat32 1MiB 100%

if command -v mcopy >/dev/null 2>&1 && command -v mkfs.vfat >/dev/null 2>&1; then
  PART_LEN_SECTORS=$(( (IMG_MB * 1024 * 1024 - PART_OFFSET) / 512 ))
  PART_IMG="${ROOT_DIR}/dist/part_fat32_tg3040.img"
  rm -f "${PART_IMG}"
  truncate -s "$((PART_LEN_SECTORS * 512))" "${PART_IMG}"
  mkfs.vfat -F 32 -s 64 -n PORTALOS "${PART_IMG}" >/dev/null
  shopt -s dotglob nullglob
  MTOOLS_SKIP_CHECK=1 mcopy -s -i "${PART_IMG}" "${SD_STAGE}/"* ::/
  shopt -u dotglob nullglob
  dd if="${PART_IMG}" of="${OUT_IMG}" bs=1M seek=1 conv=notrunc status=none
  rm -f "${PART_IMG}"
else
  echo "[PortalOS TG3040] Note: 'mtools' (mcopy) not installed; staged folder ready at: ${SD_STAGE}"
  exit 0
fi

chmod a+rw "${OUT_IMG}"
if [[ -n "${SUDO_UID:-}" && -n "${SUDO_GID:-}" ]]; then
  chown "${SUDO_UID}:${SUDO_GID}" "${OUT_IMG}"
fi

echo "[PortalOS TG3040] Image ready: ${OUT_IMG}"
ls -lh "${OUT_IMG}"
