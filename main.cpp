// main.cpp — TUF Crate v8.1 (Native C++17 + Qt6 Armoury Edition — Kapanabilir Sol Menü + Yarım Ekran Uyumlu + QPixmap Önbellek)
// - Anında açılış (<50ms), tek kalıcı arka plan TelemetryLoop (sıfır QThread oluştur/yok et yükü)
// - Sıfır periyodik setStyleSheet / repolish (sıfır arayüz takılması)
// - Asenkron SysfsWriter + anlık cmd=0 Aura RGB (<5ms) + 2 sn sonra sessiz NVRAM (cmd=1) kaydı
// - Fn+Sağ (evdev KEY_PROG4 0xB3) + Fn+Sol (journalctl -k -f 'Unknown key code 0xb2' + evdev) %100 çalışır
// - Efekt sırası: Static -> Breathing -> Color Cycle -> Strobing
// - Evrensel otomatik DSDT EC Fan RPM + Intel RAPL CPU Watt + Ayrı Intel iGPU & NVIDIA D3cold dGPU

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFrame>
#include <QIcon>
#include <QPixmap>
#include <QResizeEvent>
#include <QShowEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMainWindow>
#include <QMap>
#include <QMenu>
#include <QMouseEvent>
#include <QMutex>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QPen>
#include <QPointF>
#include <QProcess>
#include <QPushButton>
#include <QQueue>
#include <QRectF>
#include <QScrollArea>
#include <QSlider>
#include <QStackedWidget>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QWaitCondition>
#include <QWidget>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <linux/input.h>
#include <string>
#include <poll.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <vector>

// ---------------------------------------------------------------------------
// Yardımcı Dosya Okuma / Asenkron Sysfs Yazıcı & Durum Kaydı
// ---------------------------------------------------------------------------

static QString readTextFile(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    return QString::fromUtf8(f.readAll()).trimmed();
}
static QString readOsPowerProfileDbus() {
    auto tryBus = [](const QString &service, const QString &path, const QString &iface) -> QString {
        QDBusMessage msg = QDBusMessage::createMethodCall(
            service, path, "org.freedesktop.DBus.Properties", "Get");
        msg << iface << QStringLiteral("ActiveProfile");
        QDBusMessage reply = QDBusConnection::systemBus().call(msg, QDBus::Block, 300);
        if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
            QVariant v = reply.arguments().first();
            if (v.canConvert<QDBusVariant>()) return v.value<QDBusVariant>().variant().toString();
            return v.toString();
        }
        return {};
    };
    QString p = tryBus("org.freedesktop.UPower.PowerProfiles",
                       "/org/freedesktop/UPower/PowerProfiles",
                       "org.freedesktop.UPower.PowerProfiles");
    if (p.isEmpty()) {
        p = tryBus("net.hadess.PowerProfiles",
                   "/net/hadess/PowerProfiles",
                   "net.hadess.PowerProfiles");
    }
    return p;
}


static const char *kTufIconPngBase64 =
    "iVBORw0KGgoAAAANSUhEUgAAAIAAAACACAMAAAD04JH5AAABgFBMVEXt2Wrx1EP0z0Pq0FD00zrv0znyzzntzznzzEHyyzryyD/x"
    "xzfvyTzvyDbpykfxwzzvxDftwz3uwTzvwzTuwjTtwjTuvkDuvjfuvTLtujfttDTrvTjqtjTmukPZvFjosTPmqjPaqDvFqFLXnC/R"
    "lSrIlS+5lUHGjSW5iy21gyiveiKdi0+UfUCTczRvcW11aU9naWhiZ25fZGdqXUJcX2ZYW2RWWV5ZVk9QVVpXSzJPTklMUVZLT1JJ"
    "TFBHSlFHSklFR05GRkJARkw+RUZBQkk/QkhMQShCPzc9QEg9P0A6QEg6P0I5PUI4PEE9OjY4OkA3Oj80OUE0OTs0Nz42NjQ3NDI5"
    "Lh0wODsxNTwxNDswMzkwMjktMjcuMTgrMDcuMDEqLzErLTMpLDMpKzMqLC4rKicnKjAmKS0kKi4kKCwoJSIkJikjJSkiJCkgJCkg"
    "IyUgIicfISIdIiUdICMcHyMcHSMcHSAaHSEaHCMaHCIaHB8YHB4aGhwYGh4WGhsVFhinhJVxAAAboUlEQVR42u2bZ1cby7KGh2By"
    "MhgwJkoYsC2yCJKVhXIAIYFQTggJgRJ5b0z46/et7hkFsPc5d6271v2yXyNpGMD1dFV1d/VMj/D3/7OEfwH+BfgX4J9//Nfd3V+N"
    "+i/+x7+a9Tf+h38EuHt4eHzAwd2deOahUY/Pz48QfxeF0/itv2vfPDz+Rs+SHl+en2/vJN3e1o+5hFv8xuM9fnDDdHvfqMfn17pe"
    "RD09Pz/hxb/59fjw/OvXLzr9UtNrs+7PLq4u/6AKAJ4f7m5qADd0eC8eXt3d3fxqBkCbnlgLJXfc3pILfon6DUSlkM9Wri6zeVI2"
    "yz8lXV4KFIHr6wYA0fbV9fVV5eYOB0+NDpAA4B7yPvkUBA9w1hsAkeD+kowSwO+VF27vHm6vK9fX19XKO11VKqVS6er+ueZ/bp3M"
    "391K/hLRRQSJ4ZFBX2aT2WwydVnJSxZTbwiE6+ubG9iqlst4q5aLZLhUKpdhuVShLwK5f+EIv36J5u/vGAD++FpUDQG/9Mwc8IRm"
    "p1LZSBIQAPmtUimhUiGAYrFYuCwUWFpU8FYsQEV8Fgmgclm5f2kEYAlNgYLjqlX47+qKe+GepQPi9Pp6BbvU7mQyEsnmk0fMYCRC"
    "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"
    "Af7/Af4HADvj/hDZ7ycAAAAASUVORK5CYII=";

static QIcon loadTufAppIcon() {
    const QString sysPath = "/usr/local/share/icons/hicolor/256x256/apps/tuf-crate.png";
    if (QFileInfo::exists(sysPath)) return QIcon(sysPath);
    const QString userPath = QDir::homePath() + "/.local/share/icons/tuf-crate.png";
    QByteArray raw = QByteArray::fromBase64(kTufIconPngBase64);
    if (!QFileInfo::exists(userPath) && !raw.isEmpty()) {
        QDir().mkpath(QFileInfo(userPath).absolutePath());
        QFile f(userPath);
        if (f.open(QIODevice::WriteOnly)) f.write(raw);
    }
    QPixmap px;
    if (px.loadFromData(raw, "PNG")) return QIcon(px);
    return QIcon();
}

struct WriteJob {
    QString path;
    QString value;
    QString okMsg;
    bool restartPowerDevil = false;
    QString followUpValue;
};

class AsyncSysfsWriter : public QThread {
    Q_OBJECT
public:
    explicit AsyncSysfsWriter(QObject *parent = nullptr) : QThread(parent) {}

    void enqueue(const QString &path, const QString &value, const QString &okMsg,
                 bool restartPowerDevil = false, const QString &followUpValue = {}) {
        QMutexLocker lk(&mtx);
        for (int i = 0; i < queue.size(); ++i) {
            if (queue[i].path == path) {
                queue[i].value = value;
                queue[i].okMsg = okMsg;
                queue[i].restartPowerDevil = queue[i].restartPowerDevil || restartPowerDevil;
                queue[i].followUpValue = followUpValue;
                cond.wakeOne();
                return;
            }
        }
        queue.enqueue({path, value, okMsg, restartPowerDevil, followUpValue});
        cond.wakeOne();
    }

    void stop() {
        QMutexLocker lk(&mtx);
        running = false;
        cond.wakeAll();
    }

signals:
    void writeDone(bool ok, QString message);

protected:
    void run() override {
        while (true) {
            WriteJob job;
            {
                QMutexLocker lk(&mtx);
                while (running && queue.isEmpty()) cond.wait(&mtx);
                if (!running && queue.isEmpty()) break;
                job = queue.dequeue();
            }
            if (!QFileInfo::exists(job.path)) {
                emit writeDone(false, "Donanım yolu bulunamadı: " + job.path);
                continue;
            }
            QFile f(job.path);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write((job.value + "\n").toUtf8());
                f.close();
                if (!job.okMsg.isEmpty()) emit writeDone(true, job.okMsg);
                if (!job.followUpValue.isEmpty()) {
                    QFile f2(job.path);
                    if (f2.open(QIODevice::WriteOnly | QIODevice::Text)) {
                        f2.write((job.followUpValue + "\n").toUtf8());
                        f2.close();
                    }
                }
                if (job.restartPowerDevil) {
                    QProcess::startDetached("systemctl", {"--user", "restart", "plasma-powerdevil"});
                }
            } else {
                emit writeDone(false, "Yazma izni yok (./install_tuf_crate_cpp.sh çalıştırın)");
            }
        }
    }

private:
    QMutex mtx;
    QWaitCondition cond;
    QQueue<WriteJob> queue;
    bool running = true;
};

struct UserState {
    int rgbMode = 0;
    QString rgbHex = "#e61938";
    int rgbSpeed = 1;
    bool cachyOsMode = false;
    int batteryLimit = -1;
};

static QString stateFilePath() {
    return QDir::homePath() + "/.config/tuf-crate/state.json";
}

static UserState loadUserState() {
    UserState st;
    QFile f(stateFilePath());
    if (f.open(QIODevice::ReadOnly)) {
        auto doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isObject()) {
            auto o = doc.object();
            st.rgbMode = o.value("rgb_mode").toInt(0);
            st.rgbHex = o.value("rgb_hex").toString("#e61938");
            st.rgbSpeed = o.value("rgb_speed").toInt(1);
            st.cachyOsMode = o.value("cachyos_mode").toBool(false);
            st.batteryLimit = o.value("battery_limit").toInt(-1);
        }
    }
    return st;
}

static void saveUserState(const UserState &st) {
    QFileInfo fi(stateFilePath());
    QDir().mkpath(fi.absolutePath());
    QFile f(stateFilePath());
    if (f.open(QIODevice::WriteOnly)) {
        QJsonObject o;
        o["rgb_mode"] = st.rgbMode;
        o["rgb_hex"] = st.rgbHex;
        o["rgb_speed"] = st.rgbSpeed;
        o["cachyos_mode"] = st.cachyOsMode;
        o["battery_limit"] = st.batteryLimit;
        f.write(QJsonDocument(o).toJson());
    }
}

// ---------------------------------------------------------------------------
// GameVisual ICC v2.4 + VCGT Üreticisi (Pure C++, KDE Plasma 6 Wayland)
// ---------------------------------------------------------------------------

struct GameVisualPreset {
    QString key, title, icon, desc;
    double rGain, gGain, bGain, gamma, contrast, shadowLift;
    bool grayscale;
};

static const std::vector<GameVisualPreset> kGameVisualPresets = {
    {"Default",   "Default",   "D", "Standart sRGB",       1.00, 1.00, 1.00, 1.00, 1.00,  0.00, false},
    {"Racing",    "Racing",    "»", "Keskin netlik",       1.00, 1.00, 1.00, 0.92, 1.06,  0.03, false},
    {"Scenery",   "Scenery",   "▲", "Canlı manzara",       0.98, 1.02, 1.03, 0.96, 1.12,  0.00, false},
    {"RTS/RPG",   "RTS/RPG",   "◈", "Orta ton detayı",     1.02, 1.01, 0.97, 0.90, 1.10,  0.04, false},
    {"FPS",       "FPS",       "◎", "Gölge aydınlatma",    1.00, 1.00, 0.98, 0.80, 1.05,  0.08, false},
    {"Cinema",    "Cinema",    "▣", "Sıcak sinema",        1.00, 0.95, 0.86, 1.08, 1.08, -0.02, false},
    {"Eyecare",   "Eyecare",   "◉", "Mavi ışık filtresi",  1.00, 0.85, 0.60, 1.00, 0.96,  0.00, false},
    {"Vivid",     "Vivid",     "V", "Yüksek kontrast",     1.00, 1.00, 1.00, 0.95, 1.18, -0.01, false},
    {"E-Reading", "E-Reading", "◐", "Siyah-beyaz okuma",   0.95, 0.93, 0.88, 1.04, 0.88,  0.02, true},
};

static void appendBE16(QByteArray &b, uint16_t v) {
    b.append(static_cast<char>((v >> 8) & 0xFF));
    b.append(static_cast<char>(v & 0xFF));
}
static void appendBE32(QByteArray &b, uint32_t v) {
    b.append(static_cast<char>((v >> 24) & 0xFF));
    b.append(static_cast<char>((v >> 16) & 0xFF));
    b.append(static_cast<char>((v >> 8) & 0xFF));
    b.append(static_cast<char>(v & 0xFF));
}
static int32_t s15fixed16(double v) {
    return static_cast<int32_t>(std::llround(v * 65536.0));
}

static std::vector<uint16_t> buildChannelLut(double gain, double gamma, double contrast, double shadowLift) {
    std::vector<uint16_t> lut(256);
    for (int i = 0; i < 256; ++i) {
        double x = static_cast<double>(i) / 255.0;
        if (shadowLift != 0.0) {
            double lift = shadowLift * (1.0 - x) * (x > 0.0 ? std::sqrt(x) : 0.0);
            x = std::clamp(x + lift, 0.0, 1.0);
        }
        double y = (x > 0.0) ? std::pow(x, gamma) : 0.0;
        if (contrast != 1.0) y = 0.5 + (y - 0.5) * contrast;
        y = std::clamp(y * gain, 0.0, 1.0);
        lut[i] = static_cast<uint16_t>(std::llround(y * 65535.0));
    }
    return lut;
}

static bool generateGameVisualIcc(const QString &filepath, const QString &name,
                                  double rG, double gG, double bG,
                                  double gamma, double contrast, double shadowLift, bool grayscale) {
    auto rLut = buildChannelLut(rG, gamma, contrast, shadowLift);
    auto gLut = buildChannelLut(gG, gamma, contrast, shadowLift);
    auto bLut = buildChannelLut(bG, gamma, contrast, shadowLift);

    auto makeText = [](const QByteArray &s) { QByteArray d("text\0\0\0\0", 8); d.append(s); d.append('\0'); return d; };
    auto makeDesc = [](const QByteArray &s) {
        QByteArray d("desc\0\0\0\0", 8);
        appendBE32(d, static_cast<uint32_t>(s.size() + 1));
        d.append(s); d.append('\0'); d.append(QByteArray(78, '\0'));
        return d;
    };
    auto makeXyz = [](double x, double y, double z) {
        QByteArray d("XYZ \0\0\0\0", 8);
        appendBE32(d, static_cast<uint32_t>(s15fixed16(x)));
        appendBE32(d, static_cast<uint32_t>(s15fixed16(y)));
        appendBE32(d, static_cast<uint32_t>(s15fixed16(z)));
        return d;
    };
    auto makeCurv = []() {
        QByteArray d("curv\0\0\0\0", 8);
        appendBE32(d, 1);
        appendBE16(d, static_cast<uint16_t>(std::llround(2.2 * 256.0)));
        return d;
    };
    auto makeVcgt = [&]() {
        QByteArray d("vcgt\0\0\0\0", 8);
        appendBE32(d, 0); appendBE16(d, 3); appendBE16(d, 256); appendBE16(d, 2);
        for (uint16_t v : rLut) appendBE16(d, v);
        for (uint16_t v : gLut) appendBE16(d, v);
        for (uint16_t v : bLut) appendBE16(d, v);
        return d;
    };

    double rx = 0.43607, ry = 0.22249, rz = 0.01392;
    double gx = 0.38515, gy = 0.71687, gz = 0.09708;
    double bx = 0.14307, by = 0.06061, bz = 0.71410;
    if (grayscale) {
        rx = 0.299 * 0.9642; ry = 0.299; rz = 0.299 * 0.8249;
        gx = 0.587 * 0.9642; gy = 0.587; gz = 0.587 * 0.8249;
        bx = 0.114 * 0.9642; by = 0.114; bz = 0.114 * 0.8249;
    }

    std::vector<std::pair<QByteArray, QByteArray>> tags = {
        {"desc", makeDesc(("TUF Crate GameVisual - " + name).toLatin1())},
        {"cprt", makeText("TUF Crate C++ Edition")},
        {"wtpt", makeXyz(0.95045, 1.00000, 1.08905)},
        {"rXYZ", makeXyz(rx, ry, rz)}, {"gXYZ", makeXyz(gx, gy, gz)}, {"bXYZ", makeXyz(bx, by, bz)},
        {"rTRC", makeCurv()}, {"gTRC", makeCurv()}, {"bTRC", makeCurv()}, {"vcgt", makeVcgt()},
    };

    uint32_t tagCount = static_cast<uint32_t>(tags.size());
    uint32_t tableSize = 4 + tagCount * 12;
    uint32_t dataOffset = 128 + tableSize;

    QByteArray entries, blobs;
    for (const auto &t : tags) {
        uint32_t len = static_cast<uint32_t>(t.second.size());
        uint32_t padded = (len + 3U) & ~3U;
        entries.append(t.first);
        appendBE32(entries, dataOffset + static_cast<uint32_t>(blobs.size()));
        appendBE32(entries, len);
        blobs.append(t.second);
        if (padded > len) blobs.append(QByteArray(static_cast<int>(padded - len), '\0'));
    }

    uint32_t totalSize = 128 + tableSize + static_cast<uint32_t>(blobs.size());
    QByteArray header(128, '\0');
    auto put32 = [&](int off, uint32_t v) {
        header[off] = static_cast<char>((v >> 24) & 0xFF);
        header[off + 1] = static_cast<char>((v >> 16) & 0xFF);
        header[off + 2] = static_cast<char>((v >> 8) & 0xFF);
        header[off + 3] = static_cast<char>(v & 0xFF);
    };
    put32(0, totalSize);
    std::memcpy(header.data() + 4, "TUF ", 4);
    put32(8, 0x02400000);
    std::memcpy(header.data() + 12, "mntr", 4);
    std::memcpy(header.data() + 16, "RGB ", 4);
    std::memcpy(header.data() + 20, "XYZ ", 4);
    std::memcpy(header.data() + 36, "acsp", 4);
    std::memcpy(header.data() + 40, "APPL", 4);
    put32(68, static_cast<uint32_t>(s15fixed16(0.9642)));
    put32(72, static_cast<uint32_t>(s15fixed16(1.0000)));
    put32(76, static_cast<uint32_t>(s15fixed16(0.8249)));

    QFileInfo fi(filepath);
    QDir().mkpath(fi.absolutePath());
    QFile f(filepath);
    if (!f.open(QIODevice::WriteOnly)) return false;
    QByteArray cnt;
    appendBE32(cnt, tagCount);
    f.write(header); f.write(cnt); f.write(entries); f.write(blobs);
    return true;
}

class DisplayColorManager {
public:
    DisplayColorManager() {
        iccDir = QDir::homePath() + "/.local/share/icc/tuf-crate";
        hasKscreen = QFileInfo::exists("/usr/bin/kscreen-doctor") || QFileInfo::exists("/bin/kscreen-doctor");
        cachedOutput = detectOutputFastFromSysfs();
    }

    // Sysfs üzerinden 0.1 ms'de eDP ekran adını bulur (kscreen-doctor -j bloklaması YOK!)
    static QString detectOutputFastFromSysfs() {
        QDir drm("/sys/class/drm");
        for (const QString &entry : drm.entryList({"card*-eDP-*"}, QDir::Dirs)) {
            if (readTextFile("/sys/class/drm/" + entry + "/status") == "connected") {
                int dash = entry.indexOf('-');
                if (dash > 0) return entry.mid(dash + 1); // örn: "eDP-1"
            }
        }
        return "eDP-1";
    }

    bool applyAsync(const QString &key, int eyecareStrength, QString &statusMsg) {
        const GameVisualPreset *preset = nullptr;
        for (const auto &p : kGameVisualPresets) {
            if (p.key == key) { preset = &p; break; }
        }
        if (!preset) return false;
        double rG = preset->rGain, gG = preset->gGain, bG = preset->bGain;
        if (key == "Eyecare") {
            double t = std::clamp(eyecareStrength / 100.0, 0.1, 1.0);
            rG = 1.0; gG = 1.0 - 0.22 * t; bG = 1.0 - 0.56 * t;
        }
        if (hasKscreen) {
            if (key == "Default") {
                QProcess::startDetached("kscreen-doctor", {
                    "output." + cachedOutput + ".colorProfileSource.sRGB",
                    "output." + cachedOutput + ".iccprofile."
                });
            } else {
                toggleSlot = 1 - toggleSlot;
                QString path = iccDir + (toggleSlot == 0 ? "/tuf_gv_a.icc" : "/tuf_gv_b.icc");
                generateGameVisualIcc(path, key, rG, gG, bG, preset->gamma, preset->contrast, preset->shadowLift, preset->grayscale);
                QProcess::startDetached("kscreen-doctor", {
                    "output." + cachedOutput + ".colorProfileSource.ICC",
                    "output." + cachedOutput + ".iccprofile." + path
                });
            }
            statusMsg = "GameVisual: " + preset->title + " (" + cachedOutput + ")";
            return true;
        }
        statusMsg = "kscreen-doctor bulunamadı.";
        return false;
    }

private:
    QString iccDir, cachedOutput;
    bool hasKscreen = false;
    int toggleSlot = 0;
};

// ---------------------------------------------------------------------------
// Asus WMI Hotkeys Dinleyicisi (evdev: Fn+Sağ & Fn+Yukarı/Aşağı)
// ---------------------------------------------------------------------------

class AsusHotkeyListener : public QThread {
    Q_OBJECT
public:
    explicit AsusHotkeyListener(QObject *parent = nullptr) : QThread(parent) {}
    void stop() { running.store(false); }

signals:
    void auraCycle(int step);
    void brightnessChanged();
    void brightnessUpdated(int level);

protected:
    void run() override {
        QString devPath = findAsusEventDevice();
        int evFd = devPath.isEmpty() ? -1 : ::open(devPath.toLocal8Bit().constData(), O_RDONLY | O_NONBLOCK);
        int brFd = ::open("/sys/class/leds/asus::kbd_backlight/brightness_hw_changed", O_RDONLY | O_NONBLOCK);
        if (brFd >= 0) {
            char dummy[16];
            (void)::pread(brFd, dummy, sizeof(dummy), 0); // İlk POLLPRI bayrağını temizle
        }
        if (evFd < 0 && brFd < 0) return;

        struct input_event evs[8];
        while (running.load()) {
            struct pollfd pfds[2];
            int nfds = 0;
            int evIdx = -1, brIdx = -1;
            if (evFd >= 0) { evIdx = nfds; pfds[nfds++] = {evFd, POLLIN, 0}; }
            if (brFd >= 0) { brIdx = nfds; pfds[nfds++] = {brFd, POLLPRI | POLLERR, 0}; }

            int ret = ::poll(pfds, nfds, 300);
            if (ret <= 0) continue;

            // 1. Donanım parlaklık değişimi (0 ms çekirdek kesmesi — UI iş parçacığı dosya okumaz)
            if (brIdx >= 0 && (pfds[brIdx].revents & (POLLPRI | POLLERR))) {
                char buf[16]{};
                ssize_t r = ::pread(brFd, buf, sizeof(buf) - 1, 0);
                if (r > 0) {
                    int lv = std::atoi(buf);
                    if (lv >= 0 && lv <= 3) emit brightnessUpdated(lv);
                }
            }

            // 2. evdev kısayol tuşları
            if (evIdx >= 0 && (pfds[evIdx].revents & POLLIN)) {
                ssize_t n = ::read(evFd, evs, sizeof(evs));
                if (n > 0) {
                    int cnt = static_cast<int>(n / static_cast<ssize_t>(sizeof(struct input_event)));
                    for (int i = 0; i < cnt; ++i) {
                        if (evs[i].type == EV_KEY && evs[i].value == 1) {
                            unsigned short c = evs[i].code;
                            if (c == KEY_PROG4) {
                                emit auraCycle(1);       // Fn+Sağ (0xB3)
                            } else if (c == KEY_PROG2 || c == KEY_PROG3 || c == KEY_PROG1 || c == KEY_KBDILLUMTOGGLE) {
                                emit auraCycle(-1);      // Fn+Sol (gelecek çekirdek eşlemeleri için)
                            } else if ((c == KEY_KBDILLUMUP || c == KEY_KBDILLUMDOWN) && brFd < 0) {
                                emit brightnessChanged(); // Yedek yol (brightness_hw_changed yoksa)
                            }
                        }
                    }
                }
            }
        }
        if (evFd >= 0) ::close(evFd);
        if (brFd >= 0) ::close(brFd);
    }

private:
    std::atomic<bool> running{true};

    static QString findAsusEventDevice() {
        QDir dir("/sys/class/input");
        for (const QString &entry : dir.entryList({"event*"}, QDir::Dirs)) {
            QString name = readTextFile("/sys/class/input/" + entry + "/device/name").toLower();
            if (name.contains("asus wmi") || name.contains("asus-wmi")) {
                QString dev = "/dev/input/" + entry;
                if (QFileInfo::exists(dev)) return dev;
            }
        }
        return {};
    }
};

// ---------------------------------------------------------------------------
// Native C++ Donanım Telemetri Katmanı + Tek Kalıcı Arka Plan Döngüsü
// ---------------------------------------------------------------------------

struct SystemSnapshot {
    double cpuPercent = 0.0, cpuFreqMhz = 0.0, cpuTempC = -1.0, cpuPowerW = -1.0;
    int igpuFreqMhz = -1, igpuMaxMhz = 1050, igpuUtilEst = 0;
    QString igpuStatus = "Aktif";
    QString dgpuName = "NVIDIA GeForce GTX 1650";
    double dgpuTempC = -1.0, dgpuUtil = 0.0, dgpuVramUsed = 0.0, dgpuVramTotal = 0.0, dgpuClockMhz = 0.0, dgpuPowerW = 0.0;
    bool dgpuSleeping = true;
    double ramUsedGb = 0.0, ramTotalGb = 16.0, ramPercent = 0.0;
    double diskUsedGb = 0.0, diskTotalGb = 0.0, diskPercent = 0.0;
    int cpuFanRpm = -1, gpuFanRpm = -1;
    QString fanSource = "EC";
    bool ecRpmOk = false;
    QString thermalProfile = "Bilinmiyor";
    int batteryPercent = -1, batteryLimit = -1, kbdBrightness = -1;
    bool batteryPlugged = false;
    QString batteryStatusRaw;
    double batteryPowerW = 0.0;       // Mutlak güç (Watt)
    double batteryVoltageV = 0.0;     // Anlık voltaj (V)
    double batteryEnergyNowWh = 0.0;  // Kalan enerji (Wh)
    double batteryEnergyFullWh = 0.0; // Tam kapasite (Wh)
    double batteryDesignWh = 0.0;     // Fabrika tasarım kapasitesi (Wh)
    double batteryHealthPct = -1.0;   // Pil sağlığı (%)
    int batteryCycles = -1;           // Şarj döngüsü
    QString batteryModel, batteryTech;
};

class AsusBackend {
public:
    QString modelName, cpuBrand, kbdRgbPath, batteryDir, batteryLimitPath, batteryCapPath, batteryStatusPath;
    QString cpuHwmonTempPath, asusHwmonDir, igpuCardDir, nvidiaPowerPath;
    QString ecConfigSummary = "Standart hwmon";

    AsusBackend() {
        modelName = readTextFile("/sys/devices/virtual/dmi/id/product_name");
        if (modelName.isEmpty()) modelName = "ASUS TUF / ROG";
        cpuBrand = readCpuBrand();
        findPaths();
    }

    ~AsusBackend() {
        if (ecProc) {
            ecProc->closeWriteChannel();
            if (!ecProc->waitForFinished(200)) ecProc->kill();
            delete ecProc;
            ecProc = nullptr;
        }
    }

    QString readThermalProfile() const {
        QString raw = readTextFile("/sys/devices/platform/asus-nb-wmi/throttle_thermal_policy");
        if (raw == "2") return "Sessiz";
        if (raw == "0") return "Dengeli";
        if (raw == "1") return "Turbo";
        QString p = readTextFile("/sys/firmware/acpi/platform_profile").toLower();
        if (p == "quiet") return "Sessiz";
        if (p == "balanced") return "Dengeli";
        if (p == "performance") return "Turbo";
        return "Bilinmiyor";
    }

    int readKbdBrightness() const {
        bool ok = false;
        int v = readTextFile("/sys/class/leds/asus::kbd_backlight/brightness").toInt(&ok);
        return ok ? v : -1;
    }

    SystemSnapshot collect(bool pollEc) {
        SystemSnapshot s;
        s.cpuPercent = readCpuUsage();
        s.cpuFreqMhz = readCpuFreqMhz();
        if (!cpuHwmonTempPath.isEmpty()) {
            bool ok = false;
            int mc = readTextFile(cpuHwmonTempPath).toInt(&ok);
            if (ok) s.cpuTempC = mc / 1000.0;
        }
        readMemInfo(s.ramUsedGb, s.ramTotalGb, s.ramPercent);
        readDiskInfo(s.diskUsedGb, s.diskTotalGb, s.diskPercent);
        readIntelIgpu(s);
        readNvidiaGpu(s);

        if (pollEc) readFansAndRapl(s);
        else s.cpuPowerW = lastCpuWatts;

        s.thermalProfile = readThermalProfile();
        readBatteryDetails(s);
        s.kbdBrightness = readKbdBrightness();
        return s;
    }

private:
    uint64_t prevIdle = 0, prevTotal = 0;
    int64_t prevEnergyUj = -1;
    std::chrono::steady_clock::time_point prevEnergyTs;
    double lastCpuWatts = -1.0;
    int tickCount = 0;
    int nvidiaSleepCooldown = 0;
    QProcess *ecProc = nullptr;
    SystemSnapshot lastGpuSnap;

    static QString readCpuBrand() {
        std::ifstream f("/proc/cpuinfo");
        std::string line;
        while (std::getline(f, line)) {
            if (line.rfind("model name", 0) == 0) {
                auto pos = line.find(':');
                if (pos != std::string::npos) return QString::fromStdString(line.substr(pos + 1)).trimmed();
            }
        }
        return "Intel Core Processor";
    }

    void findPaths() {
        for (const char *p : {"/sys/class/leds/asus::kbd_backlight/kbd_rgb_mode",
                              "/sys/devices/platform/asus-nb-wmi/kbd_rgb_mode"}) {
            if (QFileInfo::exists(p)) { kbdRgbPath = p; break; }
        }
        for (const QString &bat : {"BAT0", "BAT1"}) {
            QString base = "/sys/class/power_supply/" + bat;
            if (QFileInfo::exists(base + "/capacity")) {
                batteryDir = base;
                batteryCapPath = base + "/capacity";
                batteryStatusPath = base + "/status";
                if (QFileInfo::exists(base + "/charge_control_end_threshold")) {
                    batteryLimitPath = base + "/charge_control_end_threshold";
                }
                break;
            }
        }
        QDir hw("/sys/class/hwmon");
        for (const QString &h : hw.entryList({"hwmon*"}, QDir::Dirs)) {
            QString dir = "/sys/class/hwmon/" + h;
            QString nm = readTextFile(dir + "/name").toLower();
            if ((nm == "coretemp" || nm == "k10temp" || nm == "acpitz") && cpuHwmonTempPath.isEmpty()) {
                if (QFileInfo::exists(dir + "/temp1_input")) cpuHwmonTempPath = dir + "/temp1_input";
            }
            if ((nm == "asus" || nm == "asus-ec-sensors") && asusHwmonDir.isEmpty()) asusHwmonDir = dir;
        }
        QDir drm("/sys/class/drm");
        for (const QString &c : drm.entryList({"card?"}, QDir::Dirs)) {
            QString dir = "/sys/class/drm/" + c;
            if (readTextFile(dir + "/device/vendor").toLower() == "0x8086") { igpuCardDir = dir; break; }
        }
        QDir pci("/sys/bus/pci/devices");
        for (const QString &d : pci.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            QString dir = "/sys/bus/pci/devices/" + d;
            if (readTextFile(dir + "/vendor").toLower() == "0x10de" && readTextFile(dir + "/class").startsWith("0x03")) {
                if (QFileInfo::exists(dir + "/power/runtime_status")) { nvidiaPowerPath = dir + "/power/runtime_status"; break; }
            }
        }
        QFile cf("/etc/tuf-crate/ec_fans.json");
        if (cf.open(QIODevice::ReadOnly)) {
            auto o = QJsonDocument::fromJson(cf.readAll()).object();
            if (o.contains("cpu_offset") && o.contains("gpu_offset")) {
                ecConfigSummary = QString("EC 0x%1/0x%2")
                    .arg(o.value("cpu_offset").toInt(), 2, 16, QChar('0'))
                    .arg(o.value("gpu_offset").toInt(), 2, 16, QChar('0')).toUpper();
            }
        }
    }

    double readCpuUsage() {
        std::ifstream f("/proc/stat");
        std::string cpu;
        uint64_t u=0, n=0, sy=0, id=0, io=0, irq=0, sirq=0, st=0;
        f >> cpu >> u >> n >> sy >> id >> io >> irq >> sirq >> st;
        uint64_t idle = id + io;
        uint64_t total = idle + u + n + sy + irq + sirq + st;
        double pct = 0.0;
        if (prevTotal > 0 && total > prevTotal) {
            pct = 100.0 * static_cast<double>((total - prevTotal) - (idle - prevIdle)) / static_cast<double>(total - prevTotal);
        }
        prevIdle = idle; prevTotal = total;
        return std::clamp(pct, 0.0, 100.0);
    }

    static double readCpuFreqMhz() {
        bool ok = false;
        double v = readTextFile("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq").toDouble(&ok);
        return ok ? (v / 1000.0) : 0.0;
    }

    static void readMemInfo(double &usedGb, double &totalGb, double &pct) {
        std::ifstream f("/proc/meminfo");
        std::string k, unit;
        uint64_t val = 0, memTotal = 0, memAvail = 0;
        while (f >> k >> val >> unit) {
            if (k == "MemTotal:") memTotal = val;
            else if (k == "MemAvailable:") memAvail = val;
            if (memTotal && memAvail) break;
        }
        if (memTotal > 0) {
            totalGb = memTotal / (1024.0 * 1024.0);
            usedGb = (memTotal - memAvail) / (1024.0 * 1024.0);
            pct = 100.0 * static_cast<double>(memTotal - memAvail) / static_cast<double>(memTotal);
        }
    }

    void readBatteryDetails(SystemSnapshot &s) const {
        if (batteryDir.isEmpty()) return;
        auto readD = [&](const QString &name, bool &ok) -> double {
            return readTextFile(batteryDir + "/" + name).toDouble(&ok);
        };
        bool ok = false;
        int bp = readTextFile(batteryCapPath).toInt(&ok);
        if (ok) s.batteryPercent = bp;
        s.batteryStatusRaw = readTextFile(batteryStatusPath);
        s.batteryPlugged = (s.batteryStatusRaw != "Discharging");

        if (!batteryLimitPath.isEmpty()) {
            int bl = readTextFile(batteryLimitPath).toInt(&ok);
            if (ok) s.batteryLimit = bl;
        }

        double vUv = readD("voltage_now", ok);
        if (ok && vUv > 0) s.batteryVoltageV = vUv / 1e6;

        double pUw = readD("power_now", ok);
        if (ok && pUw >= 0) {
            s.batteryPowerW = pUw / 1e6;
        } else {
            double cUa = readD("current_now", ok);
            if (ok && s.batteryVoltageV > 0) s.batteryPowerW = (std::abs(cUa) / 1e6) * s.batteryVoltageV;
        }

        double eNow = readD("energy_now", ok);
        if (ok && eNow >= 0) {
            s.batteryEnergyNowWh = eNow / 1e6;
            double eFull = readD("energy_full", ok);
            if (ok && eFull > 0) s.batteryEnergyFullWh = eFull / 1e6;
            double eDes = readD("energy_full_design", ok);
            if (ok && eDes > 0) s.batteryDesignWh = eDes / 1e6;
        } else {
            double chNow = readD("charge_now", ok);
            double vNom = readD("voltage_min_design", ok);
            double vRef = (ok && vNom > 0) ? (vNom / 1e6) : (s.batteryVoltageV > 0 ? s.batteryVoltageV : 11.4);
            if (chNow >= 0) s.batteryEnergyNowWh = (chNow / 1e6) * vRef;
            double chFull = readD("charge_full", ok);
            if (ok && chFull > 0) s.batteryEnergyFullWh = (chFull / 1e6) * vRef;
            double chDes = readD("charge_full_design", ok);
            if (ok && chDes > 0) s.batteryDesignWh = (chDes / 1e6) * vRef;
        }

        if (s.batteryDesignWh > 0.1 && s.batteryEnergyFullWh > 0.1) {
            s.batteryHealthPct = std::clamp((s.batteryEnergyFullWh / s.batteryDesignWh) * 100.0, 0.0, 100.0);
        }
        int cyc = readTextFile(batteryDir + "/cycle_count").toInt(&ok);
        if (ok && cyc > 0) s.batteryCycles = cyc;

        QString mfg = readTextFile(batteryDir + "/manufacturer");
        QString mdl = readTextFile(batteryDir + "/model_name");
        s.batteryModel = (mfg + " " + mdl).trimmed();
        s.batteryTech = readTextFile(batteryDir + "/technology");
    }

    static void readDiskInfo(double &usedGb, double &totalGb, double &pct) {
        struct statvfs st{};
        if (::statvfs("/", &st) == 0 && st.f_blocks > 0) {
            double tot = static_cast<double>(st.f_blocks) * st.f_frsize;
            double avail = static_cast<double>(st.f_bavail) * st.f_frsize;
            totalGb = tot / (1024.0 * 1024.0 * 1024.0);
            usedGb = (tot - avail) / (1024.0 * 1024.0 * 1024.0);
            pct = 100.0 * (tot - avail) / tot;
        }
    }

    void readIntelIgpu(SystemSnapshot &s) const {
        if (igpuCardDir.isEmpty()) return;
        QString cur = readTextFile(igpuCardDir + "/gt_act_freq_mhz");
        if (cur.isEmpty()) cur = readTextFile(igpuCardDir + "/gt_cur_freq_mhz");
        QString mx = readTextFile(igpuCardDir + "/gt_max_freq_mhz");
        QString mn = readTextFile(igpuCardDir + "/gt_min_freq_mhz");
        QString pwr = readTextFile(igpuCardDir + "/device/power/runtime_status");
        bool okC = false, okM = false, okN = false;
        int ci = cur.toInt(&okC), mi = mx.toInt(&okM), ni = mn.toInt(&okN);
        if (okM && mi > 0) s.igpuMaxMhz = mi;
        int minF = (okN && ni > 0) ? ni : 300;
        if (okC) {
            s.igpuFreqMhz = ci;
            if (pwr == "suspended" || ci == 0) s.igpuUtilEst = 0;
            else if (s.igpuMaxMhz > minF) s.igpuUtilEst = std::clamp(static_cast<int>(std::lround((ci - minF) * 100.0 / (s.igpuMaxMhz - minF))), 0, 100);
        }
        s.igpuStatus = (pwr == "suspended") ? "Uyku" : "Aktif";
    }

    void copyLastGpu(SystemSnapshot &s) const {
        s.dgpuName = lastGpuSnap.dgpuName; s.dgpuTempC = lastGpuSnap.dgpuTempC; s.dgpuUtil = lastGpuSnap.dgpuUtil;
        s.dgpuVramUsed = lastGpuSnap.dgpuVramUsed; s.dgpuVramTotal = lastGpuSnap.dgpuVramTotal;
        s.dgpuClockMhz = lastGpuSnap.dgpuClockMhz; s.dgpuPowerW = lastGpuSnap.dgpuPowerW; s.dgpuSleeping = lastGpuSnap.dgpuSleeping;
    }

    void readNvidiaGpu(SystemSnapshot &s) {
        if (!nvidiaPowerPath.isEmpty() && readTextFile(nvidiaPowerPath) == "suspended") {
            nvidiaSleepCooldown = 0;
            lastGpuSnap.dgpuSleeping = true;
            copyLastGpu(s);
            return;
        }
        // Boşta olan NVIDIA'nın D3cold uykusuna geçebilmesi için nvidia-smi çağrısına mola ver!
        if (nvidiaSleepCooldown > 0) {
            --nvidiaSleepCooldown;
            copyLastGpu(s);
            return;
        }
        QProcess p;
        p.start("nvidia-smi", {
            "--query-gpu=name,temperature.gpu,utilization.gpu,memory.used,memory.total,clocks.current.graphics,power.draw",
            "--format=csv,noheader,nounits"
        });
        if (!p.waitForFinished(700) || p.exitCode() != 0) {
            lastGpuSnap.dgpuSleeping = true; copyLastGpu(s); return;
        }
        auto parts = QString::fromUtf8(p.readAllStandardOutput()).trimmed().section('\n', 0, 0).split(',');
        if (parts.size() >= 7) {
            lastGpuSnap.dgpuName = parts[0].trimmed();
            lastGpuSnap.dgpuTempC = parts[1].trimmed().toDouble();
            lastGpuSnap.dgpuUtil = parts[2].trimmed().toDouble();
            lastGpuSnap.dgpuVramUsed = parts[3].trimmed().toDouble();
            lastGpuSnap.dgpuVramTotal = parts[4].trimmed().toDouble();
            lastGpuSnap.dgpuClockMhz = parts[5].trimmed().toDouble();
            lastGpuSnap.dgpuPowerW = parts[6].trimmed().toDouble();
            lastGpuSnap.dgpuSleeping = false;
            // Kart boştaysa (<=%2 yük ve <15W), 8 döngü (~16 sn) nvidia-smi çağırma ki D3cold uykusuna geçebilsin
            if (lastGpuSnap.dgpuUtil <= 2.0 && lastGpuSnap.dgpuPowerW < 15.0) {
                nvidiaSleepCooldown = 8;
            }
        }
        copyLastGpu(s);
    }

    void readFansAndRapl(SystemSnapshot &s) {
        // Kalıcı --interactive borusu: her döngüde fork/exec ve JSON/regex yükü YOK (<0.08 ms)!
        if (!ecProc || ecProc->state() != QProcess::Running) {
            delete ecProc;
            ecProc = new QProcess();
            ecProc->start("/usr/local/bin/tuf-ec-rpm", {"--interactive"});
            if (!ecProc->waitForStarted(300)) {
                delete ecProc;
                ecProc = nullptr;
                s.cpuPowerW = lastCpuWatts;
                return;
            }
        }
        ecProc->write("\n");
        if (ecProc->waitForBytesWritten(100) && ecProc->waitForReadyRead(250)) {
            QString line = QString::fromUtf8(ecProc->readLine()).trimmed();
            auto parts = line.split(' ', Qt::SkipEmptyParts);
            if (parts.size() >= 2) {
                s.cpuFanRpm = parts[0].toInt();
                s.gpuFanRpm = parts[1].toInt();
                s.fanSource = ecConfigSummary;
                s.ecRpmOk = true;
            }
            if (parts.size() >= 3) {
                bool ok = false;
                int64_t eNow = parts[2].toLongLong(&ok);
                auto now = std::chrono::steady_clock::now();
                if (ok && eNow > 0) {
                    if (prevEnergyUj >= 0) {
                        double dt = std::chrono::duration<double>(now - prevEnergyTs).count();
                        int64_t delta = eNow - prevEnergyUj;
                        if (dt > 0.2 && delta >= 0) {
                            double w = (delta / 1000000.0) / dt;
                            if (w >= 0.0 && w <= 200.0) lastCpuWatts = std::round(w * 10.0) / 10.0;
                        }
                    }
                    prevEnergyUj = eNow; prevEnergyTs = now;
                }
            }
        }
        s.cpuPowerW = lastCpuWatts;
    }
};

Q_DECLARE_METATYPE(SystemSnapshot)

class TelemetryLoop : public QThread {
    Q_OBJECT
public:
    explicit TelemetryLoop(AsusBackend *b, QObject *parent = nullptr) : QThread(parent), backend(b) {}

    void setIntervalMs(int ms) {
        QMutexLocker lk(&mtx);
        intervalMs = std::max(500, ms);
        cond.wakeOne();
    }
    void setVisible(bool v) {
        QMutexLocker lk(&mtx);
        visible = v;
        if (v) cond.wakeOne();
    }
    void setOnHomePage(bool h) { onHomePage.store(h); }
    void wakeNow() { QMutexLocker lk(&mtx); cond.wakeOne(); }
    void stop() {
        QMutexLocker lk(&mtx);
        running = false;
        cond.wakeAll();
    }

signals:
    void snapshotReady(SystemSnapshot snap);

protected:
    void run() override {
        while (true) {
            {
                QMutexLocker lk(&mtx);
                // Pencere tepside/gizliyken %0.0 CPU: sınırsız uyu, EC ve sensörleri HİÇ uyandırma!
                while (running && !visible) cond.wait(&mtx);
                if (!running) break;
            }
            emit snapshotReady(backend->collect(onHomePage.load()));
            QMutexLocker lk(&mtx);
            if (!running) break;
            if (!visible) continue;
            cond.wait(&mtx, static_cast<unsigned long>(intervalMs));
        }
    }

private:
    AsusBackend *backend;
    QMutex mtx;
    QWaitCondition cond;
    bool running = true;
    bool visible = true;
    int intervalMs = 2000;
    std::atomic<bool> onHomePage{true};
};

// ---------------------------------------------------------------------------
// Özel Armoury Crate Görsel Bileşenleri
// ---------------------------------------------------------------------------

// Gerçekçi pahlı köşeli + karbon dokulu metalik ROG/TUF panel kartı (QPixmap önbellekli)
class ArmouryCard : public QFrame {
public:
    explicit ArmouryCard(QWidget *parent = nullptr) : QFrame(parent) {}
protected:
    void resizeEvent(QResizeEvent *ev) override {
        QFrame::resizeEvent(ev);
        cachedBg = QPixmap();
    }
    void paintEvent(QPaintEvent *) override {
        if (cachedBg.size() != size() && width() > 2 && height() > 2) {
            cachedBg = QPixmap(size());
            cachedBg.fill(Qt::transparent);
            QPainter p(&cachedBg);
            p.setRenderHint(QPainter::Antialiasing);
            const double w = width() - 1.0, h = height() - 1.0, cut = 10.0;
            QPainterPath path;
            path.moveTo(0.5, 0.5);
            path.lineTo(w - cut, 0.5);
            path.lineTo(w, cut);
            path.lineTo(w, h);
            path.lineTo(cut, h);
            path.lineTo(0.5, h - cut);
            path.closeSubpath();

            QLinearGradient bg(0, 0, 0, h);
            bg.setColorAt(0.0, QColor("#1a1e29"));
            bg.setColorAt(0.45, QColor("#13161f"));
            bg.setColorAt(1.0, QColor("#0d0f16"));
            p.fillPath(path, bg);

            p.save();
            p.setClipPath(path);
            p.setPen(QPen(QColor(255, 255, 255, 6), 1.0));
            for (int x = -static_cast<int>(h); x < width(); x += 14) {
                p.drawLine(x, 0, x + static_cast<int>(h), static_cast<int>(h));
            }
            QLinearGradient sheen(0, 0, w, 0);
            sheen.setColorAt(0.0, QColor(230, 25, 56, 200));
            sheen.setColorAt(0.26, QColor(230, 25, 56, 40));
            sheen.setColorAt(0.7, QColor(255, 255, 255, 25));
            sheen.setColorAt(1.0, QColor(0, 210, 255, 65));
            p.setPen(QPen(QBrush(sheen), 1.4));
            p.drawLine(QPointF(1, 1.2), QPointF(w - cut, 1.2));
            p.restore();

            p.setPen(QPen(QColor("#2c3244"), 1.0));
            p.drawPath(path);

            p.setPen(QPen(QColor("#e61938"), 2.0));
            p.drawLine(QPointF(1, 1), QPointF(18, 1));
            p.drawLine(QPointF(1, 1), QPointF(1, 13));
        }
        QPainter p(this);
        if (!cachedBg.isNull()) p.drawPixmap(0, 0, cachedBg);
    }
private:
    QPixmap cachedBg;
};

class ClickableCardTile : public QFrame {
    Q_OBJECT
public:
    ClickableCardTile(const QString &icon, const QString &title, const QString &subtitle, QWidget *parent = nullptr)
        : QFrame(parent) {
        setObjectName("TileCard");
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(82);
        auto *lay = new QVBoxLayout(this);
        lay->setContentsMargins(14, 10, 14, 10); lay->setSpacing(5);
        auto *hdr = new QHBoxLayout();
        auto *ic = new QLabel(icon); ic->setStyleSheet("font-size: 17px; font-weight: 900; color: #ff2a4d;");
        auto *tl = new QLabel(title); tl->setStyleSheet("font-size: 13px; font-weight: 800; color: #f9fafb;");
        hdr->addWidget(ic); hdr->addSpacing(8); hdr->addWidget(tl); hdr->addStretch();
        lay->addLayout(hdr);
        if (!subtitle.isEmpty()) {
            auto *sub = new QLabel(subtitle);
            sub->setWordWrap(true); sub->setStyleSheet("font-size: 11px; color: #9ca3af;");
            lay->addWidget(sub);
        }
        lay->addStretch();
    }
signals:
    void clicked();
protected:
    void mousePressEvent(QMouseEvent *ev) override {
        if (ev->button() == Qt::LeftButton) emit clicked();
        QFrame::mousePressEvent(ev);
    }
};

// Gerçekçi Armoury Crate CPU Takometre Kadranı (numaralı ölçek + neon glow + HUD sıcaklık kutusu)
class ArmouryHeroRing : public QWidget {
public:
    explicit ArmouryHeroRing(QWidget *parent = nullptr) : QWidget(parent) { setMinimumSize(240, 230); }
    void setData(double mhz, double temp, double watts, double usage) {
        double nf = std::round((mhz / 1000.0) * 100.0) / 100.0;
        double nt = std::round(temp);
        double nw = std::round(watts * 10.0) / 10.0;
        double nu = std::round(usage);
        if (nf == freqGhz && nt == tempC && nw == powerW && nu == cpuUsage) return;
        freqGhz = nf; tempC = nt; powerW = nw; cpuUsage = nu; update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double w = width(), h = height();
        const double bw = std::clamp(w * 0.30, 88.0, 112.0), bh = 58.0;
        const double rOut = std::min((w - bw - 30.0) * 0.44, h * 0.36);
        const double cx = std::max(rOut + 26.0, (w - bw - 12.0) * 0.50), cy = h * 0.51;
        const double rIn = rOut * 0.72;

        QRadialGradient dialBg(cx, cy, rOut + 18);
        dialBg.setColorAt(0.0, QColor("#1b202e"));
        dialBg.setColorAt(0.65, QColor("#12151e"));
        dialBg.setColorAt(0.92, QColor("#0b0d13"));
        dialBg.setColorAt(1.0, QColor(11, 13, 19, 0));
        p.setBrush(dialBg);
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(cx, cy), rOut + 18, rOut + 18);

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#2c3347"), 1.2));
        p.drawEllipse(QPointF(cx, cy), rOut + 14, rOut + 14);
        p.setPen(QPen(QColor("#1f2433"), 1.0));
        p.drawEllipse(QPointF(cx, cy), rIn - 10, rIn - 10);

        p.setFont(QFont("Inter", 7, QFont::Bold));
        for (int i = 0; i <= 25; ++i) {
            double deg = 225.0 - (270.0 * i / 25.0);
            double rad = deg * 3.14159265358979323846 / 180.0;
            bool major = (i % 5 == 0);
            double r1 = rOut + (major ? 4.0 : 6.0);
            double r2 = rOut + (major ? 12.0 : 10.0);
            p.setPen(QPen(major ? QColor("#6b7280") : QColor("#2f364a"), major ? 1.5 : 1.0));
            p.drawLine(QPointF(cx + std::cos(rad) * r1, cy - std::sin(rad) * r1),
                       QPointF(cx + std::cos(rad) * r2, cy - std::sin(rad) * r2));
            if (major) {
                int ghz = i / 5;
                double rt = rOut + 21.0;
                QPointF tp(cx + std::cos(rad) * rt, cy - std::sin(rad) * rt);
                p.setPen(ghz >= 4 ? QColor("#e61938") : QColor("#6b7280"));
                p.drawText(QRectF(tp.x() - 10, tp.y() - 7, 20, 14), Qt::AlignCenter, QString::number(ghz));
            }
        }

        QRectF outR(cx - rOut, cy - rOut, rOut * 2, rOut * 2);
        p.setPen(QPen(QColor("#1c202c"), 9, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(outR, 225 * 16, -270 * 16);
        double freqRatio = std::clamp(freqGhz / 5.0, 0.0, 1.0);
        int freqSpan = static_cast<int>(-270.0 * freqRatio * 16);
        if (freqSpan != 0) {
            p.setPen(QPen(QColor(230, 25, 56, 35), 16, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(outR, 225 * 16, freqSpan);
            p.setPen(QPen(QColor(230, 25, 56, 85), 12, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(outR, 225 * 16, freqSpan);
            p.setPen(QPen(QColor("#ff2347"), 7.5, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(outR, 225 * 16, freqSpan);
            double tipRad = (225.0 - 270.0 * freqRatio) * 3.14159265358979323846 / 180.0;
            QPointF tip(cx + std::cos(tipRad) * rOut, cy - std::sin(tipRad) * rOut);
            p.setBrush(QColor("#ffffff")); p.setPen(QPen(QColor("#ff2347"), 2.0));
            p.drawEllipse(tip, 3.5, 3.5);
        }

        QRectF inR(cx - rIn, cy - rIn, rIn * 2, rIn * 2);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#16202e"), 6, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(inR, 225 * 16, -270 * 16);
        int usageSpan = static_cast<int>(-270.0 * std::clamp(cpuUsage / 100.0, 0.0, 1.0) * 16);
        if (usageSpan != 0) {
            p.setPen(QPen(QColor(0, 210, 255, 45), 11, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(inR, 225 * 16, usageSpan);
            p.setPen(QPen(QColor("#00d8ff"), 5.5, Qt::SolidLine, Qt::FlatCap));
            p.drawArc(inR, 225 * 16, usageSpan);
        }

        p.setPen(QColor("#6b7280")); p.setFont(QFont("Inter", 8, QFont::Bold));
        p.drawText(QRectF(cx - 50, cy - 35, 100, 16), Qt::AlignCenter, "CPU CLOCK");
        p.setPen(QColor("#ffffff")); p.setFont(QFont("Inter", 15, QFont::Black));
        p.drawText(QRectF(cx - 65, cy - 16, 130, 26), Qt::AlignCenter, QString::number(freqGhz, 'f', 2) + " GHz");
        p.setPen(QColor("#00d8ff")); p.setFont(QFont("Inter", 10, QFont::Bold));
        p.drawText(QRectF(cx - 55, cy + 14, 110, 20), Qt::AlignCenter, powerW >= 0 ? (QString::number(powerW, 'f', 1) + " W") : "-- W");

        double bx = std::min(w - bw - 4.0, cx + rOut + 12.0), by = cy - bh / 2.0;
        QPainterPath tbox;
        tbox.moveTo(bx, by);
        tbox.lineTo(bx + bw - 8, by);
        tbox.lineTo(bx + bw, by + 8);
        tbox.lineTo(bx + bw, by + bh);
        tbox.lineTo(bx + 8, by + bh);
        tbox.lineTo(bx, by + bh - 8);
        tbox.closeSubpath();

        QColor tempAccent = (tempC >= 80) ? QColor("#ff2347") : (tempC >= 62 ? QColor("#f59e0b") : QColor("#00d8ff"));
        QLinearGradient tbg(bx, by, bx, by + bh);
        tbg.setColorAt(0.0, QColor("#1b202d"));
        tbg.setColorAt(1.0, QColor("#10131b"));
        p.fillPath(tbox, tbg);
        p.setPen(QPen(tempC >= 80 ? QColor("#e61938") : QColor("#363e54"), 1.2));
        p.drawPath(tbox);
        p.fillRect(QRectF(bx + 1, by + 6, 3, bh - 16), tempAccent);

        QRectF box(bx, by, bw, bh);
        p.setPen(QColor("#9ca3af")); p.setFont(QFont("Inter", 8, QFont::DemiBold));
        p.drawText(box.adjusted(10, 6, -8, 0), Qt::AlignLeft, "Temperature");
        p.setPen(QColor("#ffffff")); p.setFont(QFont("Inter", 19, QFont::Black));
        p.drawText(box.adjusted(10, 22, -8, -4), Qt::AlignLeft | Qt::AlignVCenter, tempC >= 0 ? (QString::number(std::llround(tempC)) + "°C") : "--°C");
    }
private:
    double freqGhz = 0.0, tempC = -1.0, powerW = -1.0, cpuUsage = 0.0;
};

class SegmentedBar : public QWidget {
public:
    explicit SegmentedBar(const QColor &c, QWidget *parent = nullptr) : QWidget(parent), accent(c) { setFixedHeight(16); }
    void setPercent(double p) {
        double np = std::clamp(p, 0.0, 100.0);
        if (static_cast<int>(std::lround((np / 100.0) * 26)) == static_cast<int>(std::lround((pct / 100.0) * 26))) return;
        pct = np; update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.fillRect(rect(), QColor("#0c0e14"));
        p.setPen(QColor("#232838"));
        p.drawRect(0, 0, width() - 1, height() - 1);

        int segs = 26, gap = 2;
        double pad = 3.0;
        double sw = std::max(2.0, (width() - 2 * pad - gap * (segs - 1)) / static_cast<double>(segs));
        int filled = static_cast<int>(std::lround((pct / 100.0) * segs));
        for (int i = 0; i < segs; ++i) {
            QRectF sr(pad + i * (sw + gap), 3, sw, height() - 6);
            if (i < filled) {
                QColor base = (i >= static_cast<int>(segs * 0.8)) ? QColor("#ff2347") : accent;
                QLinearGradient lg(sr.topLeft(), sr.bottomLeft());
                lg.setColorAt(0.0, base.lighter(135));
                lg.setColorAt(0.5, base);
                lg.setColorAt(1.0, base.darker(150));
                p.fillRect(sr, lg);
            } else {
                p.fillRect(sr, QColor("#1b1f2c"));
            }
        }
    }
private:
    QColor accent;
    double pct = 0.0;
};

class MiniRingGauge : public QWidget {
public:
    MiniRingGauge(const QString &lbl, const QColor &c, QWidget *parent = nullptr)
        : QWidget(parent), label(lbl), accent(c) { setMinimumSize(130, 74); }
    void setData(double p, const QString &d) {
        double np = std::round(std::clamp(p, 0.0, 100.0) * 10.0) / 10.0;
        if (np == pct && d == detail) return;
        pct = np; detail = d; update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QRectF r(9, 11, 50, 50);
        QRadialGradient bg(r.center(), 26);
        bg.setColorAt(0.0, QColor("#181c28"));
        bg.setColorAt(1.0, QColor("#0e1017"));
        p.setBrush(bg); p.setPen(QPen(QColor("#242a3a"), 5)); p.drawEllipse(r);
        QColor glow = accent; glow.setAlpha(55);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(glow, 8, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(r, 90 * 16, static_cast<int>(-360 * (pct / 100.0) * 16));
        p.setPen(QPen(accent, 4.5, Qt::SolidLine, Qt::FlatCap));
        p.drawArc(r, 90 * 16, static_cast<int>(-360 * (pct / 100.0) * 16));
        p.setPen(QColor("#f9fafb")); p.setFont(QFont("Inter", 11, QFont::Black));
        p.drawText(QRectF(70, 10, width() - 74, 20), Qt::AlignLeft, QString::number(pct, 'f', 1) + "%");
        p.setPen(QColor("#9ca3af")); p.setFont(QFont("Inter", 8, QFont::Bold));
        p.drawText(QRectF(70, 30, width() - 74, 16), Qt::AlignLeft, label);
        p.setPen(QColor("#6b7280")); p.setFont(QFont("Inter", 8));
        p.drawText(QRectF(70, 46, width() - 74, 16), Qt::AlignLeft, detail);
    }
private:
    QString label, detail = "--";
    QColor accent;
    double pct = 0.0;
};

class FanTurbineIcon : public QWidget {
public:
    explicit FanTurbineIcon(QWidget *parent = nullptr) : QWidget(parent) { setFixedSize(68, 68); }
    void setRpm(int r) {
        if (r <= 0 && rpm <= 0) return;
        rpm = r;
        if (r > 0) angle = std::fmod(angle + std::min(48.0, r / 110.0), 360.0);
        update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double cx = width() / 2.0, cy = height() / 2.0;

        if (rpm > 0) {
            p.setPen(QPen(QColor(230, 25, 56, 55), 5.0));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(QPointF(cx, cy), 29, 29);
        }
        QRadialGradient casing(cx, cy, 29);
        casing.setColorAt(0.0, QColor("#1b1f2b"));
        casing.setColorAt(0.82, QColor("#0d0f16"));
        casing.setColorAt(1.0, QColor("#252b3b"));
        p.setBrush(casing);
        p.setPen(QPen(rpm > 0 ? QColor("#ff2347") : QColor("#374151"), 1.8));
        p.drawEllipse(QPointF(cx, cy), 28, 28);

        p.save(); p.translate(cx, cy); p.rotate(angle);
        QLinearGradient bladeGrad(-6, -24, 6, -4);
        bladeGrad.setColorAt(0.0, rpm > 0 ? QColor("#e5e7eb") : QColor("#6b7280"));
        bladeGrad.setColorAt(1.0, rpm > 0 ? QColor("#6b7280") : QColor("#374151"));
        p.setBrush(bladeGrad); p.setPen(Qt::NoPen);
        for (int i = 0; i < 7; ++i) {
            p.rotate(360.0 / 7.0);
            QPainterPath blade;
            blade.moveTo(0, -6);
            blade.quadTo(9, -14, 4, -23);
            blade.quadTo(-2, -24, -4, -17);
            blade.quadTo(-4, -10, 0, -6);
            p.drawPath(blade);
        }
        p.restore();

        QRadialGradient hub(cx - 1.5, cy - 1.5, 9);
        hub.setColorAt(0.0, QColor("#ff4d6d"));
        hub.setColorAt(0.55, QColor("#c81432"));
        hub.setColorAt(1.0, QColor("#450a14"));
        p.setBrush(hub); p.setPen(QPen(QColor("#11131a"), 1.5));
        p.drawEllipse(QPointF(cx, cy), 7.5, 7.5);
    }
private:
    double angle = 0.0;
    int rpm = 0;
};

class TufKeyboardPreview : public QWidget {
public:
    explicit TufKeyboardPreview(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(180);
        connect(&animTimer, &QTimer::timeout, this, [this]() {
            double mult = (speed == 0) ? 0.05 : (speed == 2 ? 0.24 : 0.12);
            phase = std::fmod(phase + mult, 628.3185);
            update();
        });
    }
    void setPageActive(bool a) { pageActive = a; syncTimer(); }
    void setState(const QColor &c, int m, int sp, int br) {
        baseColor = c; modeIndex = m; speed = sp; brightness = br; syncTimer();
        if (pageActive) update();
    }
    void setBrightness(int br) {
        if (brightness == br) return;
        brightness = br; syncTimer();
        if (pageActive) update();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        static const std::vector<std::vector<std::pair<const char *, double>>> rows = {
            {{"ESC",1.1},{"F1",1},{"F2",1},{"F3",1},{"F4",1},{"F5",1},{"F6",1},{"F7",1},{"F8",1},{"F9",1},{"F10",1},{"F11",1},{"F12",1},{"DEL",1.2}},
            {{"é",1},{"1",1},{"2",1},{"3",1},{"4",1},{"5",1},{"6",1},{"7",1},{"8",1},{"9",1},{"0",1},{"*",1},{"-",1},{"BKSP",1.8}},
            {{"TAB",1.4},{"Q",1},{"W",1},{"E",1},{"R",1},{"T",1},{"Y",1},{"U",1},{"I",1},{"O",1},{"P",1},{"Ğ",1},{"Ü",1},{"ENTER",1.4}},
            {{"CAPS",1.7},{"A",1},{"S",1},{"D",1},{"F",1},{"G",1},{"H",1},{"J",1},{"K",1},{"L",1},{"Ş",1},{"İ",1},{",",1},{"",1.1}},
            {{"SHIFT",2.1},{"Z",1},{"X",1},{"C",1},{"V",1},{"B",1},{"N",1},{"M",1},{"Ö",1},{"Ç",1},{".",1},{"SHIFT",1.7},{"▲",1}},
            {{"CTRL",1.3},{"FN",1},{"WIN",1},{"ALT",1.2},{"SPACE",5.3},{"ALTGR",1.2},{"CTRL",1.2},{"◄",0.9},{"▼",0.9},{"►",0.9}},
        };
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QColor glow = baseColor;
        double intensity = (brightness <= 0 || modeIndex == -1) ? 0.0 : (brightness == 1 ? 0.42 : (brightness == 2 ? 0.72 : 1.0));
        if (intensity > 0.0) {
            if (modeIndex == 2) glow = QColor::fromHsv(static_cast<int>(phase * 28) % 360, 235, 255);
            else if (modeIndex == 1) intensity *= (0.15 + 0.85 * (0.5 * (1.0 + std::sin(phase))));
            else if (modeIndex == 10) intensity *= (std::sin(phase * 2.2) > 0.15 ? 1.0 : 0.08);
        }
        QRectF deck(6, 6, width() - 12, height() - 12);
        p.setBrush(QColor("#0d0f15"));
        QColor bc = glow; bc.setAlpha(static_cast<int>(45 + 145 * intensity));
        p.setPen(QPen(bc, 1.5)); p.drawRoundedRect(deck, 8, 8);

        double padX = 16, padY = 14, innerW = width() - 2 * padX, innerH = height() - 2 * padY;
        double rowH = (innerH - (rows.size() - 1) * 5.0) / rows.size();
        p.setFont(QFont("Inter", 7, QFont::Bold));

        for (size_t r = 0; r < rows.size(); ++r) {
            double tot = 0; for (const auto &k : rows[r]) tot += k.second;
            double gap = 4.0, avail = innerW - gap * (rows[r].size() - 1);
            double x = padX, y = padY + r * (rowH + 5.0);
            for (const auto &k : rows[r]) {
                double kw = (k.second / tot) * avail;
                if (k.first[0] == '\0') { x += kw + gap; continue; }
                QRectF kr(x, y, kw, rowH);
                bool wasd = (std::strcmp(k.first, "W") == 0 || std::strcmp(k.first, "A") == 0 ||
                             std::strcmp(k.first, "S") == 0 || std::strcmp(k.first, "D") == 0);
                QColor fill = wasd ? glow : QColor("#151821");
                if (wasd) fill.setAlpha(static_cast<int>(26 + 115 * intensity));
                QColor edge = glow; edge.setAlpha(static_cast<int>((wasd ? 90 : 35) + (wasd ? 165 : 150) * intensity));
                QColor tc = wasd ? (intensity > 0.25 ? QColor("#ffffff") : QColor("#9ca3af"))
                                 : (intensity > 0.2 ? glow : QColor("#6b7280"));
                p.setBrush(fill); p.setPen(QPen(edge, wasd ? 1.2 : 0.8)); p.drawRoundedRect(kr, 3, 3);
                p.setPen(tc); p.drawText(kr, Qt::AlignCenter, QString::fromUtf8(k.first));
                x += kw + gap;
            }
        }
    }
private:
    void syncTimer() {
        bool need = pageActive && (modeIndex == 1 || modeIndex == 2 || modeIndex == 10) && brightness > 0;
        if (need && !animTimer.isActive()) animTimer.start(85);
        else if (!need && animTimer.isActive()) animTimer.stop();
    }
    QColor baseColor{"#e61938"};
    int modeIndex = 0, speed = 1, brightness = 3;
    double phase = 0.0;
    bool pageActive = false;
    QTimer animTimer;
};

// ---------------------------------------------------------------------------
// Ana Pencere (TUF Crate v7.0 — Sıfır Gecikme + Fn+Sol 0xb2 Canlı Yakalama)
// ---------------------------------------------------------------------------

static const char *kArmouryQss = R"(
QMainWindow, QWidget { background-color: #090b10; color: #e5e7eb; font-family: "Inter", "Noto Sans", sans-serif; }
QLabel { background-color: transparent; }
QScrollArea { border: none; background-color: transparent; }
QFrame#Sidebar {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0d1017, stop:1 #111520);
    border-right: 1px solid #232838;
}
QFrame#TileCard {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1c202d, stop:1 #12151e);
    border: 1px solid #2a3042; border-top: 1px solid #394158; border-radius: 3px;
}
QFrame#TileCard:hover {
    border-color: #6b7280;
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #232838, stop:1 #171b26);
}
QFrame#TileCard[active="true"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #32131e, stop:1 #1b0c13);
    border: 1px solid #ff2347; border-top: 2px solid #ff4261;
}
QPushButton#NavBtn {
    background-color: transparent; color: #9ca3af; border: none;
    border-left: 3px solid transparent; padding: 13px 16px;
    text-align: left; font-size: 13px; font-weight: 600;
}
QPushButton#NavBtn:hover { background-color: rgba(255, 255, 255, 10); color: #ffffff; }
QPushButton#NavBtn[active="true"] {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 rgba(230, 25, 56, 65), stop:1 transparent);
    color: #ffffff; border-left: 3px solid #ff2347;
}
QPushButton#ModeTab {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1d2230, stop:1 #131620);
    color: #9ca3af; border: 1px solid #2b3143; border-bottom: 2px solid #1e2330;
    padding: 8px 6px; font-size: 11px; font-weight: 700; border-radius: 2px;
}
QPushButton#ModeTab:hover {
    color: #ffffff; border-color: #525d7a;
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #252b3d, stop:1 #181c28);
}
QPushButton#ModeTab[active="true"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #381320, stop:1 #1d0c13);
    color: #ffffff; border: 1px solid #e61938; border-bottom: 2px solid #ff3b5c;
}
QPushButton#ModeTab:disabled { background: #101219; color: #4b5563; border-color: #1c1f29; }
QPushButton#TileBtn {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1d2230, stop:1 #131620);
    color: #d1d5db; border: 1px solid #2b3143; border-top: 1px solid #394158;
    border-radius: 3px; padding: 10px;
}
QPushButton#TileBtn:hover { border-color: #6b7280; background: #222838; }
QPushButton#TileBtn[active="true"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #381320, stop:1 #1d0c13);
    border: 1px solid #ff2347; color: #ffffff;
}
QComboBox {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1c202d, stop:1 #131620);
    border: 1px solid #2f3649; border-radius: 3px; padding: 5px 10px; color: #f3f4f6;
}
QSlider::groove:horizontal { height: 5px; background: #1e2330; border-radius: 2px; border: 1px solid #2b3143; }
QSlider::sub-page:horizontal { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #b91c1c, stop:1 #ff2347); border-radius: 2px; }
QSlider::handle:horizontal { background: #ffffff; border: 2px solid #ff2347; width: 14px; margin: -5px 0; border-radius: 7px; }
)";

class TufCrateWindow : public QMainWindow {
    Q_OBJECT
public:
    TufCrateWindow() {
        UserState st = loadUserState();
        selectedRgb = QColor(st.rgbHex);
        auraMode = st.rgbMode;
        auraSpeed = st.rgbSpeed;
        cachyOsMode = st.cachyOsMode;
        savedBatteryLimit = st.batteryLimit;
        int br = backend.readKbdBrightness();
        auraBrightness = (br >= 0) ? br : 3;

        setWindowTitle("TUF Crate C++ — Armoury Edition (" + backend.modelName + ")");
        appIcon = loadTufAppIcon();
        if (!appIcon.isNull()) setWindowIcon(appIcon);
        resize(1200, 740);
        setStyleSheet(kArmouryQss);

        sysfsWriter = new AsyncSysfsWriter(this);
        connect(sysfsWriter, &AsyncSysfsWriter::writeDone, this, [this](bool ok, const QString &msg) {
            feedbackLbl->setText((ok ? "✔ " : "✖ ") + msg);
        });
        sysfsWriter->start();







        buildUi();
        syncBrightnessUiOnly(auraBrightness);
        QString curOsProf = readOsPowerProfileDbus();
        if (!curOsProf.isEmpty()) syncOsPowerProfileUi(curOsProf);
        if (savedBatteryLimit >= 40 && savedBatteryLimit <= 100 && !backend.batteryLimitPath.isEmpty()) {
            for (auto it = batBtns.begin(); it != batBtns.end(); ++it) repolish(it.value(), it.key() == savedBatteryLimit);
            for (auto it = batPageBtns.begin(); it != batPageBtns.end(); ++it) repolish(it.value(), it.key() == savedBatteryLimit);
            // ASUS FX506 EC soğuk açılışta sysfs 80 gösterse bile donanım kilidini tutmayabiliyor; her açılışta koşulsuz yeniden yaz!
            sysfsWriter->enqueue(backend.batteryLimitPath, QString::number(savedBatteryLimit),
                                 QString("Kayıtlı Pil Limiti donanıma yeniden uygulandı: %%1").arg(savedBatteryLimit), true);
        }
        setupTray();

        // 1. evdev + brightness_hw_changed (POLLPRI) dinleyicisi: 0 ms parlaklık + Fn+Sağ
        hotkeyListener = new AsusHotkeyListener(this);
        connect(hotkeyListener, &AsusHotkeyListener::auraCycle, this, &TufCrateWindow::cycleAuraHotkey);
        connect(hotkeyListener, &AsusHotkeyListener::brightnessUpdated, this, &TufCrateWindow::onHardwareBrightnessUpdated);
        connect(hotkeyListener, &AsusHotkeyListener::brightnessChanged, this, &TufCrateWindow::syncBrightnessNow);
        hotkeyListener->start();

        // 2. Kernel journal dinleyicisi: asus_wmi'nin haritalamadığı Fn+Sol ("Unknown key code 0xb2") %100 yakalanır!
        journalWatcher = new QProcess(this);
        connect(journalWatcher, &QProcess::readyReadStandardOutput, this, [this]() {
            const QByteArray out = journalWatcher->readAllStandardOutput();
            const auto lines = out.split('\n');
            for (const QByteArray &ln : lines) {
                if (ln.contains("Unknown key code 0xb2") || ln.contains("Unknown key code 0xB2")) {
                    cycleAuraHotkey(-1);
                }
            }
        });
        journalWatcher->start("journalctl", {"-k", "-f", "-n", "0", "-o", "cat", "--grep=0x[bB]2"});

        // 2b. Sistem D-Bus dinleyicisi: KDE görev çubuğundan klavye parlaklığı veya AC/pil değişince 0 ms anlık senkron!
        QDBusConnection sysBus = QDBusConnection::systemBus();
        sysBus.connect("org.freedesktop.UPower",
                       "/org/freedesktop/UPower/KbdBacklight",
                       "org.freedesktop.UPower.KbdBacklight",
                       "BrightnessChanged",
                       this, SLOT(onDbusKbdBrightnessChanged(int)));
        sysBus.connect("org.freedesktop.UPower",
                       QString(),
                       "org.freedesktop.DBus.Properties",
                       "PropertiesChanged",
                       this, SLOT(onDbusPowerStateChanged()));
        sysBus.connect("org.freedesktop.UPower.PowerProfiles",
                       "/org/freedesktop/UPower/PowerProfiles",
                       "org.freedesktop.DBus.Properties",
                       "PropertiesChanged",
                       this, SLOT(onDbusOsPowerProfileChanged(QString,QVariantMap,QStringList)));
        sysBus.connect("net.hadess.PowerProfiles",
                       "/net/hadess/PowerProfiles",
                       "org.freedesktop.DBus.Properties",
                       "PropertiesChanged",
                       this, SLOT(onDbusOsPowerProfileChanged(QString,QVariantMap,QStringList)));

        // 3. Tek kalıcı arka plan telemetri döngüsü (her döngüde yeni QThread açmaz)
        telemetryLoop = new TelemetryLoop(&backend, this);
        connect(telemetryLoop, &TelemetryLoop::snapshotReady, this, &TufCrateWindow::applySnapshot);
        telemetryLoop->start();
    }

private slots:
    void onDbusKbdBrightnessChanged(int level) {
        if (level >= 0 && level <= 3 && level != auraBrightness) {
            syncBrightnessUiOnly(level);
        }
    }

    void onDbusPowerStateChanged() {
        if (telemetryLoop) telemetryLoop->wakeNow();
    }

    void onDbusOsPowerProfileChanged(const QString &, const QVariantMap &changed, const QStringList &) {
        if (!changed.contains("ActiveProfile")) return;
        QString prof = changed.value("ActiveProfile").toString();
        if (!prof.isEmpty() && prof != osPowerProfile) {
            syncOsPowerProfileUi(prof);
        }
    }

protected:
    void showEvent(QShowEvent *ev) override {
        QMainWindow::showEvent(ev);
        relayoutHomeGrid();
        if (telemetryLoop) {
            telemetryLoop->setVisible(true);
            telemetryLoop->wakeNow();
        }
    }

    void resizeEvent(QResizeEvent *ev) override {
        QMainWindow::resizeEvent(ev);
        relayoutHomeGrid();
    }

    void changeEvent(QEvent *ev) override {
        if (telemetryLoop) {
            bool vis = isVisible() && !isMinimized();
            telemetryLoop->setVisible(vis);
            if (vis) telemetryLoop->wakeNow();
        }
        QMainWindow::changeEvent(ev);
    }

    void closeEvent(QCloseEvent *ev) override {
        // Çarpıya basıldığında arka plan iş parçacıklarını ÖLDÜRME, sadece tepsiye gizle!
        if (!reallyQuitting && tray && tray->isVisible()) {
            ev->ignore();
            hide();
            if (kbdPreview) kbdPreview->setPageActive(false);
            if (telemetryLoop) telemetryLoop->setVisible(false);
            return;
        }
        shutdownWorkers();
        QMainWindow::closeEvent(ev);
    }

private:
    AsusBackend backend;
    DisplayColorManager displayMgr;
    AsyncSysfsWriter *sysfsWriter = nullptr;
    TelemetryLoop *telemetryLoop = nullptr;
    AsusHotkeyListener *hotkeyListener = nullptr;
    QProcess *journalWatcher = nullptr;

    QColor selectedRgb{"#e61938"};
    QString lastCustomBtnHex;
    int auraMode = 0, auraSpeed = 1, auraBrightness = 3;
    QString activeGv = "Default";
    bool cachyOsMode = false;
    int savedBatteryLimit = -1;
    QString osPowerProfile = "balanced";
    QWidget *cachyPowerWrap = nullptr;
    QMap<QString, QPushButton *> osPowerBtns;
    bool ecBadgeGreen = false;
    bool reallyQuitting = false;
    QIcon appIcon;

    QFrame *sidebar = nullptr;
    QWidget *brandTextWrap = nullptr;
    QPushButton *sidebarToggleBtn = nullptr;
    bool sidebarCollapsed = false;
    QList<QPushButton *> navBtns;
    QStackedWidget *pages = nullptr;
    QGridLayout *homeGrid = nullptr;
    QFrame *heroCardW = nullptr, *cpuCardW = nullptr, *gpuCardW = nullptr, *memCardW = nullptr;
    QFrame *fanCardW = nullptr, *cfgCardW = nullptr, *appCardW = nullptr;
    int lastHomeCols = 0;
    QLabel *pageTitle = nullptr, *statusPill = nullptr, *sensorBadge = nullptr, *feedbackLbl = nullptr;

    ArmouryHeroRing *heroRing = nullptr;
    QLabel *heroCpuLbl = nullptr, *heroDgpuLbl = nullptr, *heroIgpuLbl = nullptr;
    SegmentedBar *heroCpuBar = nullptr, *heroDgpuBar = nullptr, *heroIgpuBar = nullptr;
    QMap<QString, QPushButton *> modeBtns;
    QLabel *cpuFreqLbl = nullptr, *cpuWattLbl = nullptr, *cpuTempLbl = nullptr;
    SegmentedBar *cpuFreqBar = nullptr;
    QLabel *dgpuTitleLbl = nullptr, *dgpuStatLbl = nullptr, *igpuStatLbl = nullptr;
    MiniRingGauge *ramRing = nullptr, *diskRing = nullptr;
    FanTurbineIcon *fanTurbine = nullptr;
    QLabel *cpuRpmLbl = nullptr, *gpuRpmLbl = nullptr, *fanSrcLbl = nullptr;
    QComboBox *refreshCombo = nullptr;
    QLabel *batHomeLbl = nullptr, *homeAuraLbl = nullptr, *homeGvLbl = nullptr;
    QMap<int, QPushButton *> batBtns, batPageBtns, homeBrBtns;
    QLabel *batBigPctLbl = nullptr, *batStatusBadgeLbl = nullptr, *batPowerBigLbl = nullptr, *batTimeEstLbl = nullptr;
    SegmentedBar *batLevelBar = nullptr, *batHealthBar = nullptr;
    QLabel *batHealthValLbl = nullptr, *batEnergyLbl = nullptr, *batVoltLbl = nullptr, *batCycleLbl = nullptr, *batInfoLbl = nullptr;

    QMap<int, QPushButton *> auraEffectBtns, speedBtns, auraBrBtns;
    QPushButton *customColorBtn = nullptr;
    QLabel *speedTitleLbl = nullptr;
    TufKeyboardPreview *kbdPreview = nullptr;

    QMap<QString, ClickableCardTile *> gvTiles;
    QSlider *eyeSlider = nullptr;
    QLabel *eyeValLbl = nullptr;
    QSystemTrayIcon *tray = nullptr;

    static void repolish(QWidget *w, bool active) {
        if (w->property("active").isValid() && w->property("active").toBool() == active) return;
        w->setProperty("active", active);
        w->style()->unpolish(w);
        w->style()->polish(w);
    }

    static QString osPowerProfileTr(const QString &prof) {
        if (prof == "power-saver") return "Güç Tasarrufu";
        if (prof == "performance") return "Başarım";
        if (prof == "balanced") return "Dengeli";
        return {};
    }

    void syncOsPowerProfileUi(const QString &prof) {
        osPowerProfile = prof;
        for (auto it = osPowerBtns.begin(); it != osPowerBtns.end(); ++it) {
            repolish(it.value(), it.key() == prof);
        }
        if (cachyOsMode && statusPill) {
            QString tr = osPowerProfileTr(prof);
            statusPill->setText(tr.isEmpty() ? "Mod: CachyOS (Oto)" : ("Mod: CachyOS • " + tr));
        }
    }

    void applyOsPowerProfile(const QString &ppd) {
        syncOsPowerProfileUi(ppd);
        QProcess::startDetached("powerprofilesctl", {"set", ppd});
        QString tr = osPowerProfileTr(ppd);
        if (feedbackLbl) {
            feedbackLbl->setText("✔ CachyOS Güç Profili: " + (tr.isEmpty() ? ppd : tr));
        }
    }

    static std::pair<QFrame *, QVBoxLayout *> makeCard(const QString &title) {
        auto *card = new ArmouryCard();
        auto *lay = new QVBoxLayout(card);
        lay->setContentsMargins(14, 12, 14, 12);
        lay->setSpacing(8);
        if (!title.isEmpty()) {
            auto *hdr = new QLabel(title.toUpper());
            hdr->setStyleSheet("font-size: 10px; font-weight: 800; color: #cbd5e1; letter-spacing: 1.1px; padding-bottom: 2px; border-bottom: 1px solid #242a3a;");
            lay->addWidget(hdr);
        }
        return {card, lay};
    }

    void buildUi() {
        auto *root = new QWidget();
        setCentralWidget(root);
        auto *ml = new QHBoxLayout(root);
        ml->setContentsMargins(0, 0, 0, 0); ml->setSpacing(0);

        sidebar = new QFrame();
        sidebar->setObjectName("Sidebar"); sidebar->setFixedWidth(205);
        auto *sl = new QVBoxLayout(sidebar);
        sl->setContentsMargins(0, 12, 0, 14); sl->setSpacing(4);

        auto *brandRow = new QHBoxLayout();
        brandRow->setContentsMargins(10, 0, 10, 10); brandRow->setSpacing(6);
        sidebarToggleBtn = new QPushButton("☰");
        sidebarToggleBtn->setFixedSize(34, 34);
        sidebarToggleBtn->setToolTip("Sol menüyü daralt / genişlet");
        sidebarToggleBtn->setCursor(Qt::PointingHandCursor);
        sidebarToggleBtn->setStyleSheet("QPushButton { background: #171b26; color: #e5e7eb; border: 1px solid #2b3143; border-radius: 3px; font-size: 15px; font-weight: 800; } QPushButton:hover { border-color: #e61938; color: #ffffff; }");
        connect(sidebarToggleBtn, &QPushButton::clicked, this, &TufCrateWindow::toggleSidebar);
        brandRow->addWidget(sidebarToggleBtn);

        brandTextWrap = new QWidget();
        auto *bl = new QVBoxLayout(brandTextWrap);
        bl->setContentsMargins(4, 0, 0, 0); bl->setSpacing(0);
        auto *brand = new QLabel("TUF CRATE");
        brand->setStyleSheet("font-size: 17px; font-weight: 900; color: #e61938; letter-spacing: 1.8px;");
        auto *sub = new QLabel("C++ NATIVE • v8.4");
        sub->setStyleSheet("font-size: 9px; font-weight: 700; color: #6b7280; letter-spacing: 1px;");
        bl->addWidget(brand); bl->addWidget(sub);
        brandRow->addWidget(brandTextWrap, 1);
        sl->addLayout(brandRow);

        const QList<QPair<QString, QString>> navItems = {
            {"⌂", "Home"}, {"✦", "Aura Sync"}, {"▣", "GameVisual"}, {"⚡", "Battery"}, {"⚙", "System"}
        };
        for (int i = 0; i < navItems.size(); ++i) {
            auto *b = new QPushButton(navItems[i].first + "   " + navItems[i].second);
            b->setObjectName("NavBtn");
            b->setProperty("iconOnly", navItems[i].first);
            b->setProperty("fullLabel", navItems[i].first + "   " + navItems[i].second);
            b->setToolTip(navItems[i].second);
            connect(b, &QPushButton::clicked, this, [this, i]() { switchPage(i); });
            sl->addWidget(b); navBtns.append(b);
        }
        sl->addStretch();
        sensorBadge = new QLabel("● C++ Native Hazır");
        sensorBadge->setStyleSheet("font-size: 10px; margin: 0 12px; padding: 8px; background: #14171f; border: 1px solid #242834; color: #9ca3af;");
        sl->addWidget(sensorBadge);
        ml->addWidget(sidebar);

        auto *content = new QWidget();
        auto *cl = new QVBoxLayout(content);
        cl->setContentsMargins(20, 14, 20, 10); cl->setSpacing(12);

        auto *topBar = new QHBoxLayout();
        pageTitle = new QLabel("Home");
        pageTitle->setStyleSheet("font-size: 20px; font-weight: 800; color: #ffffff;");
        auto *hw = new QLabel(backend.cpuBrand + "\n" + backend.modelName);
        hw->setStyleSheet("font-size: 10px; color: #9ca3af; margin-left: 16px;");
        statusPill = new QLabel("Mod: --");
        statusPill->setStyleSheet("background: #241118; color: #ffffff; border: 1px solid #e61938; padding: 5px 14px; font-size: 11px; font-weight: 800;");
        topBar->addWidget(pageTitle); topBar->addWidget(hw); topBar->addStretch(); topBar->addWidget(statusPill);
        cl->addLayout(topBar);

        pages = new QStackedWidget();
        pages->addWidget(buildHomePage());
        pages->addWidget(buildAuraPage());
        pages->addWidget(buildGameVisualPage());
        pages->addWidget(buildBatteryPage());
        pages->addWidget(buildSystemPage());
        cl->addWidget(pages);

        feedbackLbl = new QLabel("Hazır • Fn+Sol / Fn+Sağ ve anlık Aura Sync aktif.");
        feedbackLbl->setStyleSheet("font-size: 11px; color: #9ca3af;");
        cl->addWidget(feedbackLbl);
        ml->addWidget(content);
        switchPage(0);
    }

    QWidget *buildHomePage() {
        auto *scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget();
        homeGrid = new QGridLayout(page);
        auto *grid = homeGrid;
        grid->setContentsMargins(0, 0, 6, 0); grid->setSpacing(12);

        auto [heroCard, hl] = makeCard("");
        heroCardW = heroCard;
        heroRing = new ArmouryHeroRing();
        hl->addWidget(heroRing, 1);

        heroCpuLbl = new QLabel("CPU Usage: --%"); heroCpuBar = new SegmentedBar(QColor("#00d2ff"));
        heroDgpuLbl = new QLabel("Harici GPU (GTX 1650): --%"); heroDgpuBar = new SegmentedBar(QColor("#e61938"));
        heroIgpuLbl = new QLabel("Dahili GPU (Intel UHD): --%"); heroIgpuBar = new SegmentedBar(QColor("#10b981"));
        for (QLabel *l : {heroCpuLbl, heroDgpuLbl, heroIgpuLbl}) l->setStyleSheet("font-size: 11px; color: #9ca3af;");
        hl->addWidget(heroCpuLbl); hl->addWidget(heroCpuBar);
        hl->addWidget(heroDgpuLbl); hl->addWidget(heroDgpuBar);
        hl->addWidget(heroIgpuLbl); hl->addWidget(heroIgpuBar);
        hl->addSpacing(8);

        auto *mr = new QHBoxLayout(); mr->setSpacing(5);
        for (const auto &p : QList<QPair<QString, QString>>{
                {"CachyOS", "CachyOS"}, {"Sessiz", "Silent"}, {"Dengeli", "Performance"}, {"Turbo", "Turbo"}}) {
            auto *b = new QPushButton(p.second); b->setObjectName("ModeTab");
            if (p.first == "CachyOS") b->setToolTip("CachyOS / KDE Plasma otomatik varsayılan fan ve güç yönetimi");
            connect(b, &QPushButton::clicked, this, [this, m = p.first]() { applyProfile(m); });
            mr->addWidget(b); modeBtns[p.first] = b;
        }
        hl->addLayout(mr);

        cachyPowerWrap = new QWidget();
        auto *cpl = new QVBoxLayout(cachyPowerWrap);
        cpl->setContentsMargins(0, 4, 0, 0); cpl->setSpacing(4);
        auto *cpLbl = new QLabel("CachyOS Güç Profili (Serbest Seçim):");
        cpLbl->setStyleSheet("font-size: 10px; font-weight: 700; color: #9ca3af;");
        cpl->addWidget(cpLbl);
        auto *cpr = new QHBoxLayout(); cpr->setSpacing(5);
        for (const auto &pp : QList<QPair<QString, QString>>{
                {"power-saver", "Güç Tasarrufu"}, {"balanced", "Dengeli"}, {"performance", "Başarım"}}) {
            auto *pb = new QPushButton(pp.second); pb->setObjectName("ModeTab");
            connect(pb, &QPushButton::clicked, this, [this, key = pp.first]() { applyOsPowerProfile(key); });
            cpr->addWidget(pb); osPowerBtns[pp.first] = pb;
        }
        cpl->addLayout(cpr);
        cachyPowerWrap->setVisible(cachyOsMode);
        hl->addWidget(cachyPowerWrap);
        grid->addWidget(heroCard, 0, 0, 3, 1);

        auto [cpuCard, cl] = makeCard("CPU Stats");
        cpuCardW = cpuCard;
        cpuFreqLbl = new QLabel("Frequency: -- MHz"); cpuFreqBar = new SegmentedBar(QColor("#00d2ff"));
        cpuWattLbl = new QLabel("Package Power (RAPL): -- W"); cpuWattLbl->setStyleSheet("font-size: 13px; font-weight: 800; color: #00d2ff;");
        cpuTempLbl = new QLabel("Temperature: -- °C");
        cl->addWidget(cpuFreqLbl); cl->addWidget(cpuFreqBar); cl->addWidget(cpuWattLbl); cl->addWidget(cpuTempLbl);
        grid->addWidget(cpuCard, 0, 1);

        auto [gpuCard, gl] = makeCard("GPU Stats (Dahili & Harici Ayrı)");
        gpuCardW = gpuCard;
        dgpuTitleLbl = new QLabel("Harici GPU (NVIDIA GTX 1650)"); dgpuTitleLbl->setStyleSheet("font-size: 11px; font-weight: 800; color: #e61938;");
        dgpuStatLbl = new QLabel("Güç Tasarrufu / Uyku Modunda (D3cold)"); dgpuStatLbl->setWordWrap(true); dgpuStatLbl->setStyleSheet("font-size: 11px; color: #d1d5db;");
        auto *igTitle = new QLabel("Dahili GPU (Intel UHD Graphics)"); igTitle->setStyleSheet("font-size: 11px; font-weight: 800; color: #10b981; margin-top: 6px;");
        igpuStatLbl = new QLabel("Clock: -- MHz | Est. Load: --%"); igpuStatLbl->setWordWrap(true); igpuStatLbl->setStyleSheet("font-size: 11px; color: #d1d5db;");
        gl->addWidget(dgpuTitleLbl); gl->addWidget(dgpuStatLbl); gl->addWidget(igTitle); gl->addWidget(igpuStatLbl);
        grid->addWidget(gpuCard, 1, 1);

        auto [memCard, meml] = makeCard("Memory and Storage");
        memCardW = memCard;
        auto *memr = new QHBoxLayout();
        ramRing = new MiniRingGauge("RAM", QColor("#e61938")); diskRing = new MiniRingGauge("Storage", QColor("#00d2ff"));
        memr->addWidget(ramRing); memr->addWidget(diskRing); meml->addLayout(memr);
        grid->addWidget(memCard, 2, 1);

        auto [fanCard, fl] = makeCard("Fan Speed");
        fanCardW = fanCard;
        auto *fr = new QHBoxLayout();
        fanTurbine = new FanTurbineIcon();
        auto *fi = new QVBoxLayout();
        cpuRpmLbl = new QLabel("CPU Fan: -- RPM"); gpuRpmLbl = new QLabel("GPU Fan: -- RPM");
        cpuRpmLbl->setStyleSheet("font-size: 14px; font-weight: 800; color: #ffffff;");
        gpuRpmLbl->setStyleSheet("font-size: 14px; font-weight: 800; color: #00d2ff;");
        fanSrcLbl = new QLabel("Kaynak: --"); fanSrcLbl->setStyleSheet("font-size: 10px; color: #6b7280;");
        fi->addWidget(cpuRpmLbl); fi->addWidget(gpuRpmLbl); fi->addWidget(fanSrcLbl);
        fr->addWidget(fanTurbine); fr->addSpacing(10); fr->addLayout(fi); fl->addLayout(fr);

        auto *rr = new QHBoxLayout();
        rr->addWidget(new QLabel("Yenileme:"));
        refreshCombo = new QComboBox();
        refreshCombo->addItem("1.0 sn", 1000); refreshCombo->addItem("2.0 sn (Önerilen)", 2000); refreshCombo->addItem("3.0 sn", 3000);
        refreshCombo->setCurrentIndex(1);
        connect(refreshCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() {
            if (telemetryLoop) telemetryLoop->setIntervalMs(refreshCombo->currentData().toInt());
        });
        rr->addWidget(refreshCombo); fl->addLayout(rr);
        grid->addWidget(fanCard, 0, 2);

        auto [cfgCard, cfgl] = makeCard("System Configuration");
        cfgCardW = cfgCard;
        batHomeLbl = new QLabel("Pil: --% | Limit: --%"); batHomeLbl->setStyleSheet("font-size: 11px; color: #9ca3af;");
        cfgl->addWidget(batHomeLbl);
        auto *br = new QHBoxLayout();
        for (int pct : {60, 80, 100}) {
            auto *b = new QPushButton(QString("%%1").arg(pct)); b->setObjectName("ModeTab");
            connect(b, &QPushButton::clicked, this, [this, pct]() { applyBatteryLimit(pct); });
            br->addWidget(b); batBtns[pct] = b;
        }
        cfgl->addLayout(br);
        auto *kl = new QLabel("Klavye Parlaklığı"); kl->setStyleSheet("font-size: 11px; color: #9ca3af; margin-top: 6px;");
        cfgl->addWidget(kl);
        auto *kbr = new QHBoxLayout();
        for (int lv = 0; lv <= 3; ++lv) {
            auto *b = new QPushButton(QString::number(lv)); b->setObjectName("ModeTab");
            connect(b, &QPushButton::clicked, this, [this, lv]() { applyBrightness(lv); });
            kbr->addWidget(b); homeBrBtns[lv] = b;
        }
        cfgl->addLayout(kbr);
        grid->addWidget(cfgCard, 1, 2);

        auto [appCard, appl] = makeCard("App Configuration");
        appCardW = appCard;
        homeAuraLbl = new QLabel("Aura Sync: Static"); homeGvLbl = new QLabel("GameVisual: Default");
        homeAuraLbl->setStyleSheet("font-size: 12px; font-weight: 700; color: #e61938;");
        homeGvLbl->setStyleSheet("font-size: 12px; font-weight: 700; color: #00d2ff;");
        appl->addWidget(homeAuraLbl); appl->addWidget(homeGvLbl); appl->addStretch();
        grid->addWidget(appCard, 2, 2);
        scroll->setWidget(page);
        return scroll;
    }

    QWidget *buildAuraPage() {
        auto *scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget();
        auto *lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 6, 0); lay->setSpacing(12);

        auto *topSplit = new QHBoxLayout(); topSplit->setSpacing(12);

        auto [effCard, el] = makeCard("Basic Effects (Static → Breathing → Color Cycle → Strobing)");
        auto *eg = new QGridLayout(); eg->setSpacing(10);
        const QList<QPair<int, QString>> effs = {
            {0, "◉\nStatic"},
            {1, "∿\nBreathing"},
            {2, "◌\nColor Cycle"},
            {10, "❖\nStrobing"},
            {-1, "⊘\nDark (Off)"}
        };
        for (int i = 0; i < effs.size(); ++i) {
            auto *b = new QPushButton(effs[i].second);
            b->setObjectName("TileBtn"); b->setMinimumHeight(82);
            b->setStyleSheet("font-size: 12px; font-weight: 700; text-align: center;");
            int mid = effs[i].first;
            connect(b, &QPushButton::clicked, this, [this, mid]() {
                auraMode = mid; syncAuraUi(); applyAuraFast();
            });
            eg->addWidget(b, i / 3, i % 3);
            auraEffectBtns[mid] = b;
        }
        el->addLayout(eg); el->addStretch();
        topSplit->addWidget(effCard, 3);

        auto [rightCard, rl] = makeCard("Effect Settings");
        auto *sg = new QGridLayout(); sg->setSpacing(8);
        const QStringList swatches = {"#e61938","#f59e0b","#00d2ff","#a855f7","#10b981","#f8fafc","#ec4899","#3b82f6"};
        for (int i = 0; i < swatches.size(); ++i) {
            auto *sw = new QPushButton(); sw->setFixedSize(32, 32);
            sw->setStyleSheet("background: " + swatches[i] + "; border: 2px solid #2b303e; border-radius: 3px;");
            QString hx = swatches[i];
            connect(sw, &QPushButton::clicked, this, [this, hx]() {
                selectedRgb = QColor(hx);
                if (auraMode == -1) auraMode = 0;
                syncAuraUi(); applyAuraFast();
            });
            sg->addWidget(sw, i / 4, i % 4);
        }
        rl->addLayout(sg);

        customColorBtn = new QPushButton("Özel Renk"); customColorBtn->setFixedHeight(32);
        connect(customColorBtn, &QPushButton::clicked, this, [this]() {
            QColor c = QColorDialog::getColor(selectedRgb, this, "Aura Sync Renk Seç");
            if (c.isValid()) {
                selectedRgb = c;
                if (auraMode == -1) auraMode = 0;
                syncAuraUi(); applyAuraFast();
            }
        });
        rl->addWidget(customColorBtn);

        rl->addSpacing(6);
        speedTitleLbl = new QLabel("Speed (Breathing & Color Cycle)");
        speedTitleLbl->setStyleSheet("font-size: 11px; color: #9ca3af;");
        rl->addWidget(speedTitleLbl);
        auto *spr = new QHBoxLayout(); spr->setSpacing(6);
        const QStringList spNames = {"Yavaş", "Orta", "Hızlı"};
        for (int s = 0; s < 3; ++s) {
            auto *sb = new QPushButton(spNames[s]); sb->setObjectName("ModeTab");
            connect(sb, &QPushButton::clicked, this, [this, s]() {
                auraSpeed = s; syncAuraUi();
                if (auraMode == 1 || auraMode == 2) applyAuraFast();
            });
            spr->addWidget(sb); speedBtns[s] = sb;
        }
        rl->addLayout(spr);

        rl->addSpacing(6);
        rl->addWidget(new QLabel("Brightness (Fn+Yukarı/Aşağı Senkron)"));
        auto *brr = new QHBoxLayout(); brr->setSpacing(6);
        const QStringList brNames = {"Kapalı", "1", "2", "3"};
        for (int lv = 0; lv <= 3; ++lv) {
            auto *bb = new QPushButton(brNames[lv]); bb->setObjectName("ModeTab");
            connect(bb, &QPushButton::clicked, this, [this, lv]() { applyBrightness(lv); });
            brr->addWidget(bb); auraBrBtns[lv] = bb;
        }
        rl->addLayout(brr); rl->addStretch();
        topSplit->addWidget(rightCard, 2);
        lay->addLayout(topSplit);

        auto [prevCard, pl] = makeCard("Live Keyboard Preview");
        kbdPreview = new TufKeyboardPreview();
        pl->addWidget(kbdPreview);
        lay->addWidget(prevCard);

        scroll->setWidget(page);
        syncAuraUi();
        return scroll;
    }

    QWidget *buildGameVisualPage() {
        auto *scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget();
        auto *lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 6, 0); lay->setSpacing(12);

        auto [gvCard, gl] = makeCard("GameVisual");
        auto *grid = new QGridLayout(); grid->setSpacing(10);
        for (size_t i = 0; i < kGameVisualPresets.size(); ++i) {
            const auto &p = kGameVisualPresets[i];
            auto *tile = new ClickableCardTile(p.icon, p.title, p.desc);
            QString k = p.key;
            connect(tile, &ClickableCardTile::clicked, this, [this, k]() { applyGameVisual(k); });
            grid->addWidget(tile, static_cast<int>(i / 3), static_cast<int>(i % 3));
            gvTiles[k] = tile;
        }
        gl->addLayout(grid); lay->addWidget(gvCard);

        auto [eyeCard, el] = makeCard("Eyecare Mavi Işık Filtresi");
        auto *er = new QHBoxLayout();
        eyeSlider = new QSlider(Qt::Horizontal); eyeSlider->setRange(15, 100); eyeSlider->setValue(60);
        eyeValLbl = new QLabel("%60");
        connect(eyeSlider, &QSlider::valueChanged, this, [this](int v) { eyeValLbl->setText(QString("%%1").arg(v)); });
        connect(eyeSlider, &QSlider::sliderReleased, this, [this]() { applyGameVisual("Eyecare"); });
        er->addWidget(new QLabel("Şiddet:")); er->addWidget(eyeSlider); er->addWidget(eyeValLbl);
        el->addLayout(er); lay->addWidget(eyeCard); lay->addStretch();

        scroll->setWidget(page);
        updateGvTiles();
        return scroll;
    }

    QWidget *buildBatteryPage() {
        auto *scroll = new QScrollArea();
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *page = new QWidget();
        auto *lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 6, 0); lay->setSpacing(12);

        // Üst Satır: Canlı Şarj / Deşarj Watt + Yüzde
        auto [heroCard, hl] = makeCard("Canlı Pil & Güç Akışı");
        auto *topRow = new QHBoxLayout();
        batBigPctLbl = new QLabel("--%");
        batBigPctLbl->setStyleSheet("font-size: 36px; font-weight: 900; color: #ffffff;");
        batStatusBadgeLbl = new QLabel("Durum okunuyor...");
        batStatusBadgeLbl->setStyleSheet("font-size: 13px; font-weight: 800; color: #00d2ff; padding: 4px 10px; background: #141925; border: 1px solid #2b354b; border-radius: 3px;");
        topRow->addWidget(batBigPctLbl);
        topRow->addSpacing(14);
        topRow->addWidget(batStatusBadgeLbl);
        topRow->addStretch();
        hl->addLayout(topRow);

        batLevelBar = new SegmentedBar(QColor("#10b981"));
        hl->addWidget(batLevelBar);

        auto *wattRow = new QHBoxLayout();
        batPowerBigLbl = new QLabel("Güç Akışı: -- W");
        batPowerBigLbl->setStyleSheet("font-size: 18px; font-weight: 900; color: #10b981; margin-top: 6px;");
        batTimeEstLbl = new QLabel("Tahmini Süre: --");
        batTimeEstLbl->setStyleSheet("font-size: 13px; font-weight: 700; color: #cbd5e1; margin-top: 6px;");
        wattRow->addWidget(batPowerBigLbl);
        wattRow->addStretch();
        wattRow->addWidget(batTimeEstLbl);
        hl->addLayout(wattRow);
        lay->addWidget(heroCard);

        // Orta Satır: Pil Sağlığı & Teknik Detaylar
        auto *midRow = new QHBoxLayout(); midRow->setSpacing(12);

        auto [healthCard, htl] = makeCard("Pil Sağlığı & Kapasite");
        batHealthValLbl = new QLabel("Pil Sağlığı: --%");
        batHealthValLbl->setStyleSheet("font-size: 16px; font-weight: 800; color: #00d2ff;");
        batHealthBar = new SegmentedBar(QColor("#00d2ff"));
        batEnergyLbl = new QLabel("Anlık Enerji: -- Wh / -- Wh (Tasarım: -- Wh)");
        batEnergyLbl->setStyleSheet("font-size: 12px; color: #cbd5e1;");
        htl->addWidget(batHealthValLbl);
        htl->addWidget(batHealthBar);
        htl->addWidget(batEnergyLbl);
        htl->addStretch();
        midRow->addWidget(healthCard, 1);

        auto [specCard, spl] = makeCard("Elektriksel & Donanım Bilgileri");
        batVoltLbl = new QLabel("Anlık Voltaj: -- V");
        batCycleLbl = new QLabel("Şarj Döngüsü: --");
        batInfoLbl = new QLabel("Model / Teknoloji: --");
        for (QLabel *l : {batVoltLbl, batCycleLbl, batInfoLbl}) {
            l->setStyleSheet("font-size: 12px; color: #d1d5db; padding: 2px 0;");
            spl->addWidget(l);
        }
        spl->addStretch();
        midRow->addWidget(specCard, 1);
        lay->addLayout(midRow);

        // Alt Satır: Pil Şarj Limiti Kontrolü
        auto [limCard, lml] = makeCard("Pil Ömrü Koruma (Şarj Limiti)");
        auto *limDesc = new QLabel("Limiti seçtiğinde hem ASUS donanımına yazılır hem KDE Güç ve Pil anında güncellenir.");
        limDesc->setStyleSheet("font-size: 11px; color: #9ca3af;");
        lml->addWidget(limDesc);
        auto *lbr = new QHBoxLayout(); lbr->setSpacing(8);
        const QList<QPair<int, QString>> lims = {
            {60, "%60  •  Maksimum Ömür"},
            {80, "%80  •  Dengeli (Önerilen)"},
            {100, "%100  •  Tam Kapasite"}
        };
        for (const auto &pr : lims) {
            auto *b = new QPushButton(pr.second); b->setObjectName("ModeTab");
            int pct = pr.first;
            connect(b, &QPushButton::clicked, this, [this, pct]() { applyBatteryLimit(pct); });
            lbr->addWidget(b); batPageBtns[pct] = b;
        }
        lml->addLayout(lbr);
        lay->addWidget(limCard);
        lay->addStretch();

        scroll->setWidget(page);
        return scroll;
    }

    QWidget *buildSystemPage() {
        auto *page = new QWidget();
        auto *lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 0, 0);
        auto [card, cl] = makeCard("System & Native C++ Diagnostics");
        struct utsname u{}; ::uname(&u);
        const QStringList lines = {
            "Motor: Native C++17 + Qt6 (v8.1 — Kapanabilir Sol Menü + Yarım Ekran Uyumlu + QPixmap Önbellek)",
            "Model: " + backend.modelName,
            "CPU: " + backend.cpuBrand,
            QString("Kernel: %1 %2").arg(u.sysname, u.release),
            "Fan EC Yapılandırması: " + backend.ecConfigSummary,
            "Klavye RGB Yolu: " + (backend.kbdRgbPath.isEmpty() ? "Bulunamadı" : backend.kbdRgbPath),
            "Fn+Sol / Fn+Sağ: evdev (0xB3) + journalctl -k (0xB2) Aktif",
            "NVIDIA D3cold Kontrolü: " + (backend.nvidiaPowerPath.isEmpty() ? "Standart" : backend.nvidiaPowerPath),
            "Dahili GPU Yolu: " + (backend.igpuCardDir.isEmpty() ? "Bulunamadı" : backend.igpuCardDir),
        };
        for (const QString &ln : lines) {
            auto *l = new QLabel(ln);
            l->setStyleSheet("font-size: 12px; color: #d1d5db; padding: 3px 0;");
            cl->addWidget(l);
        }
        cl->addStretch(); lay->addWidget(card);
        return page;
    }

    void restoreFromTray() {
        show();
        setWindowState((windowState() & ~Qt::WindowMinimized) | Qt::WindowActive);
        raise();
        activateWindow();
        if (kbdPreview && pages) kbdPreview->setPageActive(pages->currentIndex() == 1);
        if (telemetryLoop) {
            telemetryLoop->setVisible(true);
            telemetryLoop->wakeNow();
        }
    }

    void shutdownWorkers() {
        if (journalWatcher && journalWatcher->state() != QProcess::NotRunning) {
            journalWatcher->terminate();
            journalWatcher->waitForFinished(300);
        }
        if (telemetryLoop) { telemetryLoop->stop(); telemetryLoop->wait(500); }
        if (hotkeyListener) { hotkeyListener->stop(); hotkeyListener->wait(500); }
        if (sysfsWriter) { sysfsWriter->stop(); sysfsWriter->wait(500); }
    }

    void setupTray() {
        tray = new QSystemTrayIcon(this);
        tray->setIcon(!appIcon.isNull() ? appIcon : style()->standardIcon(QStyle::SP_ComputerIcon));
        connect(tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
            if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
                if (isVisible() && !isMinimized()) {
                    hide();
                    if (telemetryLoop) telemetryLoop->setVisible(false);
                } else {
                    restoreFromTray();
                }
            }
        });
        auto *menu = new QMenu(this);
        auto *showAct = menu->addAction("Göster");
        connect(showAct, &QAction::triggered, this, &TufCrateWindow::restoreFromTray);
        menu->addSeparator();
        for (const QString &m : {"CachyOS", "Sessiz", "Dengeli", "Turbo"}) {
            auto *a = menu->addAction("Mod: " + m);
            connect(a, &QAction::triggered, this, [this, m]() { applyProfile(m); });
        }
        menu->addSeparator();
        auto *quitAct = menu->addAction("Çıkış");
        connect(quitAct, &QAction::triggered, this, [this]() {
            reallyQuitting = true;
            shutdownWorkers();
            qApp->quit();
        });
        tray->setContextMenu(menu); tray->show();
    }

    void toggleSidebar() {
        sidebarCollapsed = !sidebarCollapsed;
        sidebar->setFixedWidth(sidebarCollapsed ? 56 : 205);
        brandTextWrap->setVisible(!sidebarCollapsed);
        sensorBadge->setVisible(!sidebarCollapsed);
        for (QPushButton *b : navBtns) {
            b->setText(sidebarCollapsed ? b->property("iconOnly").toString() : b->property("fullLabel").toString());
        }
        relayoutHomeGrid();
    }

    void relayoutHomeGrid() {
        if (!homeGrid || !heroCardW) return;
        int availW = width() - (sidebar ? sidebar->width() : 0) - 48;
        int cols = (availW >= 900) ? 3 : (availW >= 540 ? 2 : 1);
        if (cols == lastHomeCols) return;
        lastHomeCols = cols;

        for (QWidget *w : {heroCardW, cpuCardW, gpuCardW, memCardW, fanCardW, cfgCardW, appCardW}) {
            if (w) homeGrid->removeWidget(w);
        }
        for (int c = 0; c < 3; ++c) homeGrid->setColumnStretch(c, 0);

        if (cols == 3) {
            homeGrid->setColumnStretch(0, 4); homeGrid->setColumnStretch(1, 4); homeGrid->setColumnStretch(2, 3);
            homeGrid->addWidget(heroCardW, 0, 0, 3, 1);
            homeGrid->addWidget(cpuCardW, 0, 1);
            homeGrid->addWidget(gpuCardW, 1, 1);
            homeGrid->addWidget(memCardW, 2, 1);
            homeGrid->addWidget(fanCardW, 0, 2);
            homeGrid->addWidget(cfgCardW, 1, 2);
            homeGrid->addWidget(appCardW, 2, 2);
        } else if (cols == 2) {
            homeGrid->setColumnStretch(0, 1); homeGrid->setColumnStretch(1, 1);
            homeGrid->addWidget(heroCardW, 0, 0, 1, 2);
            homeGrid->addWidget(cpuCardW, 1, 0);
            homeGrid->addWidget(fanCardW, 1, 1);
            homeGrid->addWidget(gpuCardW, 2, 0);
            homeGrid->addWidget(cfgCardW, 2, 1);
            homeGrid->addWidget(memCardW, 3, 0);
            homeGrid->addWidget(appCardW, 3, 1);
        } else {
            homeGrid->setColumnStretch(0, 1);
            homeGrid->addWidget(heroCardW, 0, 0);
            homeGrid->addWidget(cpuCardW, 1, 0);
            homeGrid->addWidget(fanCardW, 2, 0);
            homeGrid->addWidget(gpuCardW, 3, 0);
            homeGrid->addWidget(cfgCardW, 4, 0);
            homeGrid->addWidget(memCardW, 5, 0);
            homeGrid->addWidget(appCardW, 6, 0);
        }
    }

    void switchPage(int idx) {
        static const char *titles[5] = {"Home", "Aura Sync", "Display Settings", "Battery & Power", "System"};
        pages->setCurrentIndex(idx);
        pageTitle->setText(titles[idx]);
        kbdPreview->setPageActive(idx == 1);
        if (telemetryLoop) telemetryLoop->setOnHomePage(idx == 0);
        for (int i = 0; i < navBtns.size(); ++i) repolish(navBtns[i], i == idx);
    }

    void cycleAuraHotkey(int step) {
        static const QList<int> order = {0, 1, 2, 10};
        int idx = order.indexOf(auraMode);
        if (idx < 0) idx = 0;
        auraMode = order[(idx + step + order.size()) % order.size()];
        syncAuraUi();
        applyAuraFast();
    }

    void syncBrightnessUiOnly(int lv) {
        auraBrightness = lv;
        for (auto it = auraBrBtns.begin(); it != auraBrBtns.end(); ++it) repolish(it.value(), it.key() == lv);
        for (auto it = homeBrBtns.begin(); it != homeBrBtns.end(); ++it) repolish(it.value(), it.key() == lv);
        if (kbdPreview) kbdPreview->setBrightness(lv);
    }

    void onHardwareBrightnessUpdated(int lv) {
        if (lv >= 0 && lv != auraBrightness) syncBrightnessUiOnly(lv);
    }

    void syncBrightnessNow() {
        int lv = backend.readKbdBrightness();
        if (lv >= 0 && lv != auraBrightness) syncBrightnessUiOnly(lv);
    }

    void syncAuraUi() {
        for (auto it = auraEffectBtns.begin(); it != auraEffectBtns.end(); ++it) repolish(it.value(), it.key() == auraMode);
        bool spOk = (auraMode == 1 || auraMode == 2);
        speedTitleLbl->setText(spOk ? "Speed (Aktif)" : "Speed (Strobing/Static donanımdan sabit)");
        for (auto it = speedBtns.begin(); it != speedBtns.end(); ++it) {
            it.value()->setEnabled(spOk);
            repolish(it.value(), spOk && it.key() == auraSpeed);
        }
        for (auto it = auraBrBtns.begin(); it != auraBrBtns.end(); ++it) repolish(it.value(), it.key() == auraBrightness);

        QString hex = selectedRgb.name();
        if (hex != lastCustomBtnHex) {
            lastCustomBtnHex = hex;
            double lum = 0.299 * selectedRgb.red() + 0.587 * selectedRgb.green() + 0.114 * selectedRgb.blue();
            QString tc = (lum > 140) ? "#0b0c10" : "#ffffff";
            customColorBtn->setText("Özel Renk (" + hex.toUpper() + ")");
            customColorBtn->setStyleSheet("background: " + hex + "; color: " + tc + "; font-weight: 700; font-size: 11px; border-radius: 3px;");
        }

        QString mn = (auraMode == 1) ? "Breathing" : (auraMode == 2 ? "Color Cycle" : (auraMode == 10 ? "Strobing" : (auraMode == -1 ? "Dark (Off)" : "Static")));
        homeAuraLbl->setText("Aura Sync: " + mn);
        kbdPreview->setState(selectedRgb, auraMode, auraSpeed, auraBrightness);
    }

    void applyAuraFast() {
        if (auraMode == -1) {
            sysfsWriter->enqueue("/sys/class/leds/asus::kbd_backlight/brightness", "0", "Klavye kapatıldı.");
            return;
        }
        if (auraBrightness == 0) {
            auraBrightness = 2;
            sysfsWriter->enqueue("/sys/class/leds/asus::kbd_backlight/brightness", "2", "");
            syncAuraUi();
        }
        if (backend.kbdRgbPath.isEmpty()) return;
        QString instantPayload = QString("0 %1 %2 %3 %4 %5")
            .arg(auraMode).arg(selectedRgb.red()).arg(selectedRgb.green()).arg(selectedRgb.blue()).arg(auraSpeed);
        QString nvramPayload = QString("1 %1 %2 %3 %4 %5")
            .arg(auraMode).arg(selectedRgb.red()).arg(selectedRgb.green()).arg(selectedRgb.blue()).arg(auraSpeed);
        sysfsWriter->enqueue(backend.kbdRgbPath, instantPayload, "Aura Sync anında uygulandı.", false, nvramPayload);
        saveUserState({auraMode, selectedRgb.name(), auraSpeed, cachyOsMode, savedBatteryLimit});
    }

    void applyBrightness(int lv) {
        syncBrightnessUiOnly(lv);
        sysfsWriter->enqueue("/sys/class/leds/asus::kbd_backlight/brightness", QString::number(lv),
                             QString("Klavye Parlaklığı: %1/3").arg(lv));
    }

    void updateGvTiles() {
        homeGvLbl->setText("GameVisual: " + activeGv);
        for (auto it = gvTiles.begin(); it != gvTiles.end(); ++it) repolish(it.value(), it.key() == activeGv);
    }

    void applyGameVisual(const QString &key) {
        QString msg;
        bool ok = displayMgr.applyAsync(key, eyeSlider->value(), msg);
        feedbackLbl->setText((ok ? "✔ " : "✖ ") + msg);
        if (ok) { activeGv = key; updateGvTiles(); }
    }

    void applyProfile(const QString &mode) {
        if (mode == "CachyOS") {
            cachyOsMode = true;
            saveUserState({auraMode, selectedRgb.name(), auraSpeed, cachyOsMode, savedBatteryLimit});
            QString curProf = readOsPowerProfileDbus();
            syncOsPowerProfileUi(curProf.isEmpty() ? osPowerProfile : curProf);
            if (cachyPowerWrap) cachyPowerWrap->setVisible(true);
            for (auto it = modeBtns.begin(); it != modeBtns.end(); ++it) repolish(it.value(), it.key() == "CachyOS");
            sysfsWriter->enqueue("/sys/devices/platform/asus-nb-wmi/throttle_thermal_policy", "0",
                                 "CachyOS Modu: Anakart varsayılan fanı aktif (güç profili serbest).");
            if (telemetryLoop) telemetryLoop->wakeNow();
            return;
        }
        cachyOsMode = false;
        saveUserState({auraMode, selectedRgb.name(), auraSpeed, cachyOsMode, savedBatteryLimit});
        if (cachyPowerWrap) cachyPowerWrap->setVisible(false);
        QString val = (mode == "Sessiz") ? "2" : (mode == "Turbo" ? "1" : "0");
        QString ppd = (mode == "Sessiz") ? "power-saver" : (mode == "Turbo" ? "performance" : "balanced");
        QString ppdTr = osPowerProfileTr(ppd);
        statusPill->setText("Mod: " + mode);
        for (auto it = modeBtns.begin(); it != modeBtns.end(); ++it) repolish(it.value(), it.key() == mode);
        syncOsPowerProfileUi(ppd);
        sysfsWriter->enqueue("/sys/devices/platform/asus-nb-wmi/throttle_thermal_policy", val,
                             "Mod: " + mode + " (Güç Profili: " + ppdTr + ")");
        QProcess::startDetached("powerprofilesctl", {"set", ppd});
        if (telemetryLoop) telemetryLoop->wakeNow();
    }

    void applyBatteryLimit(int pct) {
        if (backend.batteryLimitPath.isEmpty()) return;
        savedBatteryLimit = pct;
        saveUserState({auraMode, selectedRgb.name(), auraSpeed, cachyOsMode, savedBatteryLimit});
        for (auto it = batBtns.begin(); it != batBtns.end(); ++it) repolish(it.value(), it.key() == pct);
        for (auto it = batPageBtns.begin(); it != batPageBtns.end(); ++it) repolish(it.value(), it.key() == pct);
        sysfsWriter->enqueue(backend.batteryLimitPath, QString::number(pct),
                             QString("Pil Şarj Limiti kaydedildi: %%1").arg(pct), true);
        if (telemetryLoop) telemetryLoop->wakeNow();
    }

    void applySnapshot(const SystemSnapshot &s) {
        heroRing->setData(s.cpuFreqMhz, s.cpuTempC, s.cpuPowerW, s.cpuPercent);
        heroCpuLbl->setText(QString("CPU Usage: %1%").arg(std::llround(s.cpuPercent)));
        heroCpuBar->setPercent(s.cpuPercent);

        cpuFreqLbl->setText(QString("Frequency: %1 MHz").arg(std::llround(s.cpuFreqMhz)));
        cpuFreqBar->setPercent(std::min(100.0, s.cpuFreqMhz / 45.0));
        QString wStr = (s.cpuPowerW >= 0) ? (QString::number(s.cpuPowerW, 'f', 1) + " W") : "-- W";
        cpuWattLbl->setText("Package Power (RAPL): " + wStr);
        QString tStr = (s.cpuTempC >= 0) ? (QString::number(std::llround(s.cpuTempC)) + "°C") : "--";
        cpuTempLbl->setText("Temperature: " + tStr);

        dgpuTitleLbl->setText("Harici GPU (" + s.dgpuName + ")");
        if (s.dgpuSleeping) {
            heroDgpuLbl->setText("Harici GPU (GTX 1650): Uyku (0%)");
            heroDgpuBar->setPercent(0.0);
            dgpuStatLbl->setText("Güç Tasarrufu / Uyku Modunda (D3cold)");
        } else {
            heroDgpuLbl->setText(QString("Harici GPU (GTX 1650): %1%").arg(std::llround(s.dgpuUtil)));
            heroDgpuBar->setPercent(s.dgpuUtil);
            dgpuStatLbl->setText(QString("Clock: %1 MHz  |  Usage: %2%  |  Temp: %3°C  |  TGP: %4 W  |  VRAM: %5/%6 MB")
                .arg(std::llround(s.dgpuClockMhz)).arg(std::llround(s.dgpuUtil)).arg(std::llround(s.dgpuTempC))
                .arg(s.dgpuPowerW, 0, 'f', 1).arg(std::llround(s.dgpuVramUsed)).arg(std::llround(s.dgpuVramTotal)));
        }

        heroIgpuLbl->setText(QString("Dahili GPU (Intel UHD): %1%").arg(s.igpuUtilEst));
        heroIgpuBar->setPercent(s.igpuUtilEst);
        igpuStatLbl->setText(QString("Clock: %1 / %2 MHz  |  Tahmini Yük: %%3  |  Durum: %4")
            .arg(s.igpuFreqMhz >= 0 ? QString::number(s.igpuFreqMhz) : "--")
            .arg(s.igpuMaxMhz).arg(s.igpuUtilEst).arg(s.igpuStatus));

        ramRing->setData(s.ramPercent, QString("%1/%2 GB").arg(s.ramUsedGb, 0, 'f', 1).arg(s.ramTotalGb, 0, 'f', 1));
        diskRing->setData(s.diskPercent, QString("%1/%2 GB").arg(std::llround(s.diskUsedGb)).arg(std::llround(s.diskTotalGb)));

        int cr = std::max(0, s.cpuFanRpm), gr = std::max(0, s.gpuFanRpm);
        cpuRpmLbl->setText(s.cpuFanRpm >= 0 ? QString("CPU Fan: %1 RPM").arg(s.cpuFanRpm) : "CPU Fan: --");
        gpuRpmLbl->setText(s.gpuFanRpm >= 0 ? QString("GPU Fan: %1 RPM").arg(s.gpuFanRpm) : "GPU Fan: --");
        fanSrcLbl->setText("Kaynak: " + s.fanSource);
        fanTurbine->setRpm(std::max(cr, gr));

        if (s.ecRpmOk) {
            sensorBadge->setText("● Fan: " + s.fanSource + "\n● CPU Güç: " + wStr);
            if (!ecBadgeGreen) {
                ecBadgeGreen = true;
                sensorBadge->setStyleSheet("font-size: 10px; margin: 0 12px; padding: 8px; background: #14171f; border: 1px solid #10b981; color: #10b981;");
            }
        }

        QString displayMode = s.thermalProfile;
        if (cachyOsMode) {
            if (s.thermalProfile == "Dengeli" || s.thermalProfile == "Bilinmiyor") {
                displayMode = "CachyOS";
            } else {
                cachyOsMode = false;
                saveUserState({auraMode, selectedRgb.name(), auraSpeed, cachyOsMode, savedBatteryLimit});
            }
        }
        if (cachyPowerWrap) cachyPowerWrap->setVisible(displayMode == "CachyOS");
        if (displayMode == "CachyOS") {
            QString tr = osPowerProfileTr(osPowerProfile);
            statusPill->setText(tr.isEmpty() ? "Mod: CachyOS (Oto)" : ("Mod: CachyOS • " + tr));
        } else {
            statusPill->setText("Mod: " + displayMode);
        }
        for (auto it = modeBtns.begin(); it != modeBtns.end(); ++it) repolish(it.value(), it.key() == displayMode);

        QString batShortState = (s.batteryStatusRaw == "Charging") ? "Şarj Oluyor"
                              : (s.batteryStatusRaw == "Discharging" ? "Pilde"
                              : (s.batteryStatusRaw == "Full" ? "Dolu" : "Şarjda / Limitli"));
        batHomeLbl->setText(QString("Pil: %%1 (%2)  •  Limit: %%3")
            .arg(s.batteryPercent >= 0 ? QString::number(s.batteryPercent) : "--")
            .arg(batShortState)
            .arg(s.batteryLimit >= 0 ? QString::number(s.batteryLimit) : "--"));
        for (auto it = batBtns.begin(); it != batBtns.end(); ++it) repolish(it.value(), it.key() == s.batteryLimit);
        for (auto it = batPageBtns.begin(); it != batPageBtns.end(); ++it) repolish(it.value(), it.key() == s.batteryLimit);

        if (batBigPctLbl) {
            batBigPctLbl->setText(s.batteryPercent >= 0 ? QString("%%1").arg(s.batteryPercent) : "--%");
            batLevelBar->setPercent(s.batteryPercent >= 0 ? s.batteryPercent : 0);

            auto fmtHours = [](double hrs) -> QString {
                if (hrs <= 0.01 || hrs > 48.0) return "--";
                int totalMin = static_cast<int>(std::llround(hrs * 60.0));
                int h = totalMin / 60, m = totalMin % 60;
                return (h > 0) ? QString("%1 sa %2 dk").arg(h).arg(m) : QString("%1 dk").arg(m);
            };

            if (s.batteryStatusRaw == "Charging") {
                batStatusBadgeLbl->setText("⚡ Şarj Oluyor");
                batPowerBigLbl->setText(QString("+%1 W ile Şarj Oluyor").arg(s.batteryPowerW, 0, 'f', 1));
                double targetWh = (s.batteryLimit > 0 && s.batteryLimit < 100 && s.batteryEnergyFullWh > 0)
                                ? (s.batteryEnergyFullWh * (s.batteryLimit / 100.0))
                                : s.batteryEnergyFullWh;
                double remWh = std::max(0.0, targetWh - s.batteryEnergyNowWh);
                QString eta = (s.batteryPowerW > 0.5) ? fmtHours(remWh / s.batteryPowerW) : "Hesaplanıyor...";
                batTimeEstLbl->setText(QString("Dolmaya Kalan (%%1): %2").arg(s.batteryLimit > 0 ? s.batteryLimit : 100).arg(eta));
            } else if (s.batteryStatusRaw == "Discharging") {
                batStatusBadgeLbl->setText("🔋 Pilde Çalışıyor");
                batPowerBigLbl->setText(QString("-%1 W Harcanıyor").arg(s.batteryPowerW, 0, 'f', 1));
                QString eta = (s.batteryPowerW > 0.5 && s.batteryEnergyNowWh > 0) ? fmtHours(s.batteryEnergyNowWh / s.batteryPowerW) : "Hesaplanıyor...";
                batTimeEstLbl->setText("Tahmini Pil Ömrü: " + eta);
            } else {
                batStatusBadgeLbl->setText(s.batteryStatusRaw == "Full" ? "✔ Şarj Dolu" : "● AC Adaptör (Limit Aktif)");
                batPowerBigLbl->setText("0.0 W (Pil Beklemede • Doğrudan Adaptörden Besleniyor)");
                batTimeEstLbl->setText(s.batteryLimit > 0 ? QString("Aktif Limit: %%1").arg(s.batteryLimit) : "Tam Kapasite");
            }

            if (s.batteryHealthPct >= 0) {
                batHealthValLbl->setText(QString("Pil Sağlığı: %%%1").arg(s.batteryHealthPct, 0, 'f', 1));
                batHealthBar->setPercent(s.batteryHealthPct);
            }
            batEnergyLbl->setText(QString("Anlık Enerji: %1 Wh  /  Tam: %2 Wh  (Tasarım: %3 Wh)")
                .arg(s.batteryEnergyNowWh, 0, 'f', 1)
                .arg(s.batteryEnergyFullWh, 0, 'f', 1)
                .arg(s.batteryDesignWh, 0, 'f', 1));
            batVoltLbl->setText(s.batteryVoltageV > 0 ? QString("Anlık Voltaj: %1 V").arg(s.batteryVoltageV, 0, 'f', 2) : "Anlık Voltaj: --");
            batCycleLbl->setText(s.batteryCycles > 0 ? QString("Şarj Döngüsü: %1").arg(s.batteryCycles) : "Şarj Döngüsü: BIOS bildirmiyor");
            batInfoLbl->setText(QString("Model / Teknoloji: %1 %2")
                .arg(s.batteryModel.isEmpty() ? "ASUS Pil" : s.batteryModel)
                .arg(s.batteryTech.isEmpty() ? "" : ("(" + s.batteryTech + ")")));
        }

        if (s.kbdBrightness >= 0 && s.kbdBrightness != auraBrightness) {
            syncBrightnessUiOnly(s.kbdBrightness);
        }
        tray->setToolTip(QString("TUF Crate C++ • CPU: %1 (%2) | Fan: %3/%4 RPM | %5").arg(tStr, wStr).arg(cr).arg(gr).arg(displayMode));
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("TUF Crate");
    app.setDesktopFileName("tuf-crate");
    app.setQuitOnLastWindowClosed(false);
    QIcon ic = loadTufAppIcon();
    if (!ic.isNull()) app.setWindowIcon(ic);
    qRegisterMetaType<SystemSnapshot>("SystemSnapshot");
    TufCrateWindow win;
    win.show();
    return app.exec();
}

#include "main.moc"