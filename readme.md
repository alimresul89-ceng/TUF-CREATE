# TUF Crate — Native C++17 + Qt6 Armoury Edition (Linux)






**TUF Crate**, ASUS TUF ve ROG dizüstü bilgisayarlar için **Armoury Crate** tasarımından esinlenilerek sıfırdan **Native C++17 + Qt6** ile geliştirilmiş, ultra hafif ve gecikmesiz bir Linux kontrol merkezidir.

Standart Linux sürücülerinin (`asus-wmi`) `0 RPM` döndürdüğü modellerde (ör. **ASUS TUF Gaming F15 FX506LH**) BIOS DSDT tablosundan **gerçek CPU & GPU fan devirlerini (RPM)** otomatik keşfeder, Intel RAPL üzerinden canlı **CPU Watt** ölçer, **NVIDIA Optimus D3cold** uykusunu bozmadan dahili ve harici GPU'yu ayrı izler ve **tepsiye alındığında %0 CPU** tüketir.

---

## Öne Çıkan Özellikler

- **Evrensel Otomatik DSDT EC Fan Keşfi:** Kurulum betiği BIOS DSDT tablosunu (`iasl`) okuyarak modeline ait CPU/GPU EC fan ofsetlerini (ör. `0x66 / 0x68`) ve RPM sabitini otomatik çıkarır; elle ayar gerekmez.
- **Sıfır-Fork Kalıcı EC Borusu (`tuf-ec-rpm --interactive`):** Her yenilemede yeni süreç oluşturmaz; POSIX `pread()` ile `< 0,1 ms` içinde gerçek fan RPM ve Intel RAPL CPU Watt okur.
- **%0 Tepsi CPU & NVIDIA D3cold Koruması:** Pencere çarpıdan sistem tepsisine gizlendiğinde telemetri döngüsü süresiz uykuya geçer; harici NVIDIA GPU boşta iken `nvidia-smi` çağrısı otomatik duraklatılarak kartın `D3cold` uykusuna geçmesi korunur.
- **0 ms D-Bus & Donanım Senkronu:** KDE görev çubuğundan yapılan klavye parlaklığı, güç profili ve AC/pil değişiklikleri Qt6 D-Bus üzerinden anında yansır.
- **Kapanabilir Sol Menü & Yarım Ekran Uyumu:** `☰` butonuyla sol menü daraltılabilir; pencere yarım ekrana alındığında 3 sütunlu düzen otomatik olarak 2 veya 1 sütuna geçer.

---

## Menüler ve Ekran Görüntüleri

### 1. Home (Ana Kontrol Paneli)



- **CPU Takometre Kadranı:** Canlı saat hızı (`GHz`), işlemci yükü (`%`), **Intel RAPL paket gücü (`W`)** ve sıcaklığa göre renklenen HUD göstergesi.
- **4 Güç & Fan Modu:**
  - **`CachyOS`:** Anakartın varsayılan otomatik fan eğrisini aktif eder ve altta **Güç Tasarrufu / Dengeli / Başarım** serbest güç profili çubuğunu açar (KDE Güç ve Pil ile 0 ms çift yönlü senkron).
  - **`Silent` / `Performance` / `Turbo`:** ASUS EC termal profilini (`2` / `0` / `1`) ve sistem güç profilini tek tıkla uygular.
- **CPU & GPU Ayrı İzleme:**
  - **Harici GPU (NVIDIA):** Kart uykudayken **Uyku Modunda (D3cold)** gösterir ve kartı uyandırmaz; oyunda/yükte saat hızı, sıcaklık, TGP (`W`) ve VRAM değerlerini canlı verir.
  - **Dahili GPU (Intel UHD):** Anlık frekans (`MHz`), tahmini yük ve durum.
- **Fan Speed & Bellek/Depolama:** Gerçek CPU/GPU fan RPM değerleri, dönen türbin göstergesi, yenileme hızı seçimi (`1.0 / 2.0 / 3.0 sn`), RAM ve disk mini halkaları.
- **Hızlı Sistem Ayarları:** Tek tıkla `%60 / %80 / %100` pil şarj limiti ve `0–3` klavye parlaklık kontrolü.

---

### 2. Aura Sync (Klavye RGB Aydınlatma)



- **Anında Uygulanan Efektler:** `Static` → `Breathing` → `Color Cycle` → `Strobing` ve `Dark (Off)` — ayrı "Uygula" butonuna basmadan tıklandığı anda (`cmd=0`) klavyeye işler ve arka planda NVRAM'a (`cmd=1`) kaydeder.
- **Renk, Hız ve Parlaklık:** 8 hazır hızlı renk + tam renk seçici (`Özel Renk`), `Breathing` ve `Color Cycle` için **Yavaş / Orta / Hızlı** hız seçimi ve `Fn + Yukarı/Aşağı` + KDE parlaklık kaydırıcısıyla anlık senkron.
- **Canlı Klavye Önizlemesi:** Seçilen efekt, renk, hız ve parlaklığı WASD vurgulu Türkçe Q klavye üzerinde gerçek zamanlı canlandırır.
- **Donanım Kısayolları:** Linux çekirdeğinin haritalamadığı **`Fn + Sol` (`0xB2`)** tuşu dahil tüm efekt ve parlaklık kısayolları arka planda bile çalışır.

---

### 3. GameVisual (Ekran Renk Profilleri)



- **9 Hazır Armoury Crate Renk Modu:** `Default`, `Racing`, `Scenery`, `RTS/RPG`, `FPS`, `Cinema`, `Eyecare`, `Vivid` ve `E-Reading`.
- **KDE Plasma 6 Wayland Uyumlu:** Saf C++ ile anlık ICC v2.4 + VCGT renk profili üretip `kscreen-doctor` üzerinden sıfır donmayla ekrana uygular.
- **Eyecare Mavi Işık Filtresi:** `%15 – %100` arası ayarlanabilir mavi ışık filtresi şiddet kaydırıcısı.

---

### 4. Battery & Power (Canlı Pil ve Güç Akışı)



- **Canlı Şarj / Deşarj Gücü (`W`):** Pildeyken harcanan Watt (`-16.4 W Harcanıyor`), şarjdayken dolum gücü (`+XX.X W ile Şarj Oluyor`) ve limite ulaşıldığında adaptör besleme durumu.
- **Tahmini Süre:** Pilde kalan tahmini çalışma süresi veya seçili limite (`%60 / %80 / %100`) dolmaya kalan süre.
- **Pil Sağlığı & Donanım Bilgisi:** Tasarım kapasitesine göre pil sağlığı yüzdesi, anlık/tam/tasarım enerjisi (`Wh`), anlık voltaj (`V`), şarj döngüsü ve pil modeli.
- **Kalıcı Pil Ömrü Koruma:** Seçilen şarj limiti `~/.config/tuf-crate/state.json` içine kaydedilir; soğuk açılışta ASUS EC'ye koşulsuz yeniden uygulanır ve KDE **Güç ve Pil** eklentisi otomatik senkronlanır.

---

### 5. System (Donanım & Tanılama)



- Aktif motor sürümü, laptop modeli, işlemci adı, Linux çekirdek sürümü, otomatik keşfedilen EC fan ofsetleri (`EC 0x66/0x68`), klavye RGB sysfs yolu, `Fn + Sol/Sağ` dinleyici durumu, NVIDIA D3cold yolu ve dahili GPU yolunu tek ekranda özetler.

---

## Klavye Kısayolları

| Kısayol | İşlev | Mekanizma |
| :--- | :--- | :--- |
| **`Fn + Sağ`** | Sonraki Aura efekti (`Static → Breathing → Color Cycle → Strobing`) | `evdev` (`0xB3` / `KEY_PROG4`) |
| **`Fn + Sol`** | Önceki Aura efekti (geriye doğru) | `journalctl -k --grep=0x[bB]2` + `evdev` |
| **`Fn + Yukarı / Aşağı`** | Klavye parlaklığı artır / azalt (uygulamayla 0 ms senkron) | `brightness_hw_changed` (`POLLPRI`) + D-Bus |

---

## Kurulum (CachyOS / Arch Linux)

```bash
git clone https://github.com/alimresul89-ceng/tuf-crate.git
cd tuf-crate
chmod +x install_tuf_crate_cpp.sh
./install_tuf_crate_cpp.sh
```

Kurulum betiği otomatik olarak şunları yapar:
1. Gerekli derleme paketlerini kurar (`base-devel`, `cmake`, `qt6-base`, `acpica`).
2. `ec_sys` çekirdek modülünü salt okunur olarak açılışta etkinleştirir.
3. BIOS DSDT tablosundan CPU/GPU fan EC adreslerini otomatik bulup `/etc/tuf-crate/ec_fans.json` içine yazar.
4. `tuf-crate` ve setuid `4755` `tuf-ec-rpm` ikililerini `-O2 Release` olarak derleyip `/usr/local/bin/` altına kurar.
5. Şifresiz sysfs `udev` kurallarını, `power-profiles-daemon --block-driver=platform_profile` ayrıştırmasını, özel TUF simgesini ve KDE uygulama menüsü kısayolunu kurar.

---

## İsteğe Bağlı: NVIDIA Turing (GTX 1650 vb.) D3cold Sessiz Fan Ayarı

NVIDIA `nvidia-open` sürücüsü Turing kartlarda Runtime D3 uykusunu varsayılan olarak kapalı bırakabilir (`Runtime D3 status: Disabled by default`). Kartın boşta `0 W` uykuya geçmesi ve fanların sessizleşmesi için:

```bash
printf 'options nvidia NVreg_DynamicPowerManagement=0x02\n' | sudo tee /etc/modprobe.d/nvidia-rtd3.conf
sudo mkinitcpio -P
```

Yeniden başlattıktan sonra `cat /proc/driver/nvidia/gpus/*/power` çıktısında **`Runtime D3 status: Enabled (fine-grained)`** ve **`Video Memory: Off`** görünmelidir.

---

## Proje Dosyaları

- `CMakeLists.txt` — C++17 + Qt6 (`Widgets`, `DBus`) derleme tanımı.
- `main.cpp` — TUF Crate ana uygulaması (UI, D-Bus, `evdev`, GameVisual ICC, telemetri).
- `tuf_ec_rpm.cpp` — Sıfır-regex, kalıcı `--interactive` borulu EC RPM + Intel RAPL yardımcısı.
- `install_tuf_crate_cpp.sh` — Otomatik DSDT keşifli tam kurulum betiği.

## Lisans

Bu proje **MIT Lisansı** ile lisanslanmıştır.
