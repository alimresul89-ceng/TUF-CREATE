#!/usr/bin/env bash
set -euo pipefail

echo "=== TUF Crate v7.5 (Native C++17 + Qt6 — Özel TUF Simgesi + Tepsi Canlı Yenileme) Kurulumu ==="

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
for req in CMakeLists.txt main.cpp tuf_ec_rpm.cpp; do
    if [[ ! -f "${SCRIPT_DIR}/${req}" ]]; then
        echo "Hata: ${req} bu betikle aynı klasörde bulunamadı."
        exit 1
    fi
done

echo "[1/8] Gerekli CachyOS derleme paketleri kuruluyor (base-devel, cmake, qt6-base, acpica)..."
sudo pacman -S --needed --noconfirm base-devel cmake qt6-base acpica

echo "[2/8] ec_sys çekirdek modülü etkinleştiriliyor (salt okunur, açılışta otomatik)..."
sudo modprobe ec_sys || true
echo "ec_sys" | sudo tee /etc/modules-load.d/ec_sys.conf >/dev/null

echo "[3/8] BIOS DSDT tablosundan CPU/GPU fan EC adresleri otomatik bulunuyor..."
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "${TMP_DIR}"' EXIT
sudo cp /sys/firmware/acpi/tables/DSDT "${TMP_DIR}/dsdt.dat"
sudo chmod 644 "${TMP_DIR}/dsdt.dat"
iasl -d "${TMP_DIR}/dsdt.dat" >/dev/null 2>&1 || true

sudo mkdir -p /etc/tuf-crate
python3 - "${TMP_DIR}/dsdt.dsl" "${TMP_DIR}/ec_fans.json" << 'PYEOF'
import json, re, sys

dsl_path, out_path = sys.argv[1], sys.argv[2]
with open(dsl_path, "r", encoding="utf-8", errors="ignore") as f:
    text = f.read()

def find_wmi_fan(wmi_hex: str):
    pat = re.compile(rf"If\s*\(\(IIA0\s*==\s*{wmi_hex}\)\)\s*\{{(.*?)\n\s*\}}", re.S)
    for m in pat.finditer(text):
        body = m.group(1)
        div = re.search(r"Divide\s*\(\s*(0x[0-9A-Fa-f]+)\s*,", body)
        if not div:
            continue
        fld = re.search(r"=\s*[^\n]*EC0\.([A-Z0-9_]{3,8})", body)
        if fld and fld.group(1) not in ("ECOK", "MUT0"):
            return fld.group(1), int(div.group(1), 16)
    return None, None

cpu_field, cpu_const = find_wmi_fan("0x00110013")
gpu_field, gpu_const = find_wmi_fan("0x00110014")
rpm_const = cpu_const or gpu_const or 0x0020E6DA

def find_field_offset(target_name: str):
    if not target_name:
        return None
    for blk in re.finditer(r"Field\s*\([^)]+\)\s*\{(.*?)\}", text, re.S):
        body = blk.group(1)
        if not re.search(rf"\b{re.escape(target_name)}\b\s*,", body):
            continue
        bit_pos = 0
        for raw_line in body.splitlines():
            line = raw_line.split("//")[0].strip().rstrip(",")
            if not line:
                continue
            off_m = re.match(r"Offset\s*\(\s*(0x[0-9A-Fa-f]+|\d+)\s*\)", line)
            if off_m:
                bit_pos = int(off_m.group(1), 0) * 8
                continue
            entry_m = re.match(r"^([A-Z0-9_]*)\s*,\s*(\d+)$", line)
            if entry_m:
                name, bits = entry_m.group(1), int(entry_m.group(2))
                if name == target_name:
                    return bit_pos // 8
                bit_pos += bits
    return None

result = {
    "cpu_field": cpu_field,
    "gpu_field": gpu_field,
    "cpu_offset": find_field_offset(cpu_field),
    "gpu_offset": find_field_offset(gpu_field),
    "rpm_const": rpm_const,
}
with open(out_path, "w", encoding="utf-8") as f:
    json.dump(result, f, indent=2)
print("Otomatik DSDT sonucu:", result)
PYEOF
sudo install -m 644 -o root -g root "${TMP_DIR}/ec_fans.json" /etc/tuf-crate/ec_fans.json

echo "[4/8] C++17 + Qt6 ikili dosyaları derleniyor (Release -O2)..."
BUILD_DIR="${TMP_DIR}/build"
cmake -S "${SCRIPT_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release
cmake --build "${BUILD_DIR}" -j"$(nproc)"

echo "[5/8] Derlenen ikili dosyalar kuruluyor (tuf-ec-rpm setuid 4755 — sudo gecikmesi yok)..."
sudo install -m 4755 -o root -g root "${BUILD_DIR}/tuf-ec-rpm" /usr/local/bin/tuf-ec-rpm
pkill -x tuf-crate >/dev/null 2>&1 || true
sudo install -m 755 -o root -g root "${BUILD_DIR}/tuf-crate" /usr/local/bin/tuf-crate
sudo rm -f /etc/sudoers.d/tuf-crate-ec

echo "[6/8] Fn+Sol (0xB2 -> KEY_PROG2) hwdb eşlemesi ve şifresiz udev kuralları kuruluyor..."
sudo mkdir -p /etc/udev/hwdb.d
sudo tee /etc/udev/hwdb.d/90-tuf-aura-keys.hwdb >/dev/null << 'EOF'
evdev:name:Asus WMI hotkeys:*
 KEYBOARD_KEY_b2=prog2
EOF
sudo systemd-hwdb update

sudo tee /etc/udev/rules.d/99-tuf-crate.rules >/dev/null << 'EOF'
ACTION=="add|change", SUBSYSTEM=="leds", KERNEL=="asus::kbd_backlight", RUN+="/bin/chmod 0666 /sys/class/leds/asus::kbd_backlight/brightness /sys/class/leds/asus::kbd_backlight/kbd_rgb_mode"
ACTION=="add|change", SUBSYSTEM=="platform", KERNEL=="asus-nb-wmi", RUN+="/bin/chmod 0666 /sys/devices/platform/asus-nb-wmi/throttle_thermal_policy /sys/devices/platform/asus-nb-wmi/kbd_rgb_mode"
ACTION=="add|change", SUBSYSTEM=="power_supply", KERNEL=="BAT*", RUN+="/bin/chmod 0666 /sys/class/power_supply/%k/charge_control_end_threshold"
SUBSYSTEM=="input", KERNEL=="event*", ATTRS{name}=="Asus WMI hotkeys", MODE="0644"
EOF
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=input || true
sudo udevadm trigger || true

for f in \
    /sys/class/leds/asus::kbd_backlight/brightness \
    /sys/class/leds/asus::kbd_backlight/kbd_rgb_mode \
    /sys/devices/platform/asus-nb-wmi/throttle_thermal_policy \
    /sys/devices/platform/asus-nb-wmi/kbd_rgb_mode \
    /sys/class/power_supply/BAT*/charge_control_end_threshold; do
    [[ -e "$f" ]] && sudo chmod 0666 "$f" || true
done
for np in /sys/class/input/event*/device/name; do
    if grep -qi "asus wmi" "$np" 2>/dev/null; then
        ev="$(basename "$(dirname "$(dirname "$np")")")"
        [[ -e "/dev/input/${ev}" ]] && sudo chmod 0644 "/dev/input/${ev}" || true
    fi
done

echo "[7/8] KDE Güç ve Pil (power-profiles-daemon) ile ASUS Fan Modu birbirinden ayrılıyor..."
PPD_BIN=""
for cand in /usr/lib/power-profiles-daemon /usr/libexec/power-profiles-daemon /usr/sbin/power-profiles-daemon; do
    if [[ -x "$cand" ]]; then PPD_BIN="$cand"; break; fi
done
if [[ -n "$PPD_BIN" ]] && systemctl list-unit-files power-profiles-daemon.service >/dev/null 2>&1; then
    sudo mkdir -p /etc/systemd/system/power-profiles-daemon.service.d
    sudo tee /etc/systemd/system/power-profiles-daemon.service.d/50-tuf-crate-decouple.conf >/dev/null << PPDEOF
[Service]
ExecStart=
ExecStart=${PPD_BIN} --block-driver=platform_profile
PPDEOF
    sudo systemctl daemon-reload
    sudo systemctl restart power-profiles-daemon.service || true
    echo "  ✔ power-profiles-daemon artık sadece CPU güç profilini yönetir (ASUS fan moduna dokunmaz)."
    command -v powerprofilesctl >/dev/null 2>&1 && powerprofilesctl list | head -n 8 || true
else
    echo "  ℹ power-profiles-daemon bulunamadı (tuned-ppd veya farklı servis kullanılıyorsa dokunulmadı)."
fi

echo "[8/8] Özel TUF simgesi ve KDE Plasma 6 kısayol önbelleği güncelleniyor..."
ICON_SRC="${TMP_DIR}/tuf-crate.png"
if [[ -f "${SCRIPT_DIR}/tuf-crate.png" ]]; then
    cp "${SCRIPT_DIR}/tuf-crate.png" "${ICON_SRC}"
else
    python3 - "${SCRIPT_DIR}/main.cpp" "${ICON_SRC}" << 'ICONPY'
import base64, re, sys
txt = open(sys.argv[1], encoding="utf-8").read()
m = re.search(r'kTufIconPngBase64\s*=\s*((?:\s*"[^"]+"\s*)+);', txt)
if m:
    b64 = "".join(re.findall(r'"([^"]+)"', m.group(1)))
    open(sys.argv[2], "wb").write(base64.b64decode(b64))
ICONPY
fi

if [[ -f "${ICON_SRC}" ]]; then
    sudo install -Dm644 "${ICON_SRC}" /usr/share/icons/hicolor/256x256/apps/tuf-crate.png
    sudo install -Dm644 "${ICON_SRC}" /usr/local/share/icons/hicolor/256x256/apps/tuf-crate.png
    install -Dm644 "${ICON_SRC}" "${HOME}/.local/share/icons/hicolor/256x256/apps/tuf-crate.png"
    sudo gtk-update-icon-cache -f /usr/share/icons/hicolor >/dev/null 2>&1 || true
    gtk-update-icon-cache -f "${HOME}/.local/share/icons/hicolor" >/dev/null 2>&1 || true
fi

rm -f "${HOME}/.local/bin/tuf-crate"
mkdir -p "${HOME}/.local/share/applications"
cat > "${HOME}/.local/share/applications/tuf-crate.desktop" << 'EOF'
[Desktop Entry]
Type=Application
Name=TUF Crate
Comment=Native C++ Armoury Edition — ASUS TUF/ROG Fan RPM, CPU Watt, GameVisual ve Aura Sync
Exec=/usr/local/bin/tuf-crate
Icon=tuf-crate
StartupWMClass=tuf-crate
Terminal=false
Categories=System;Utility;
EOF
command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "${HOME}/.local/share/applications" || true
command -v kbuildsycoca6 >/dev/null 2>&1 && kbuildsycoca6 --noincremental >/dev/null 2>&1 || true

echo ""
echo "Native C++ EC RPM + RAPL testi (sudo olmadan): $(/usr/local/bin/tuf-ec-rpm || echo 'hata')"
echo "Kurulum tamamlandı! 'tuf-crate' ile başlatabilirsin."