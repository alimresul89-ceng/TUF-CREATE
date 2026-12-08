// tuf_ec_rpm.cpp — v8.0 Ultra-Hafif Sıfır-Regex, Kalıcı Borulu (--interactive) EC RPM + Intel RAPL Okuyucu (<0.08 ms)
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <unistd.h>

static bool parseJsonIntFast(const std::string &text, const std::string &key, long long &out) {
    std::string needle = "\"" + key + "\"";
    size_t pos = text.find(needle);
    if (pos == std::string::npos) return false;
    pos = text.find(':', pos + needle.size());
    if (pos == std::string::npos) return false;
    ++pos;
    while (pos < text.size() && (std::isspace(static_cast<unsigned char>(text[pos])))) ++pos;
    if (pos >= text.size() || !std::isdigit(static_cast<unsigned char>(text[pos]))) return false;
    long long val = 0;
    while (pos < text.size() && std::isdigit(static_cast<unsigned char>(text[pos]))) {
        val = val * 10 + (text[pos] - '0');
        ++pos;
    }
    out = val;
    return true;
}

static uint32_t readEcRpmFd(int fd, long long offset, uint64_t rpmConst) {
    if (fd < 0 || offset < 0 || offset > 254) return 0;
    unsigned char buf[2] = {0, 0};
    if (::pread(fd, buf, 2, static_cast<off_t>(offset)) != 2) return 0;
    uint16_t rawLe = static_cast<uint16_t>(buf[0] | (buf[1] << 8));
    if (rawLe == 0) return 0;
    uint32_t rpmLe = static_cast<uint32_t>(rpmConst / rawLe);
    if (rpmLe >= 300 && rpmLe <= 9500) return rpmLe;
    uint16_t rawBe = static_cast<uint16_t>((buf[0] << 8) | buf[1]);
    if (rawBe > 0) {
        uint32_t rpmBe = static_cast<uint32_t>(rpmConst / rawBe);
        if (rpmBe >= 300 && rpmBe <= 9500) return rpmBe;
    }
    return rpmLe;
}

static std::string readRaplFast(int raplFd) {
    if (raplFd < 0) return "0";
    char buf[64]{};
    ssize_t n = ::pread(raplFd, buf, sizeof(buf) - 1, 0);
    if (n <= 0) return "0";
    std::string s(buf, static_cast<size_t>(n));
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s.empty() ? "0" : s;
}

int main(int argc, char *argv[]) {
    std::ifstream cfgFile("/etc/tuf-crate/ec_fans.json");
    if (!cfgFile) return 1;
    std::ostringstream ss;
    ss << cfgFile.rdbuf();
    std::string cfgText = ss.str();

    long long cpuOff = -1, gpuOff = -1, rpmConst = 0x0020E6DA;
    parseJsonIntFast(cfgText, "cpu_offset", cpuOff);
    parseJsonIntFast(cfgText, "gpu_offset", gpuOff);
    parseJsonIntFast(cfgText, "rpm_const", rpmConst);
    if (rpmConst <= 0) rpmConst = 0x0020E6DA;

    int ecFd = ::open("/sys/kernel/debug/ec/ec0/io", O_RDONLY);
    if (ecFd < 0) return 1;
    int raplFd = ::open("/sys/class/powercap/intel-rapl:0/energy_uj", O_RDONLY);

    auto emitOnce = [&]() {
        uint32_t cpuRpm = readEcRpmFd(ecFd, cpuOff, static_cast<uint64_t>(rpmConst));
        uint32_t gpuRpm = readEcRpmFd(ecFd, gpuOff, static_cast<uint64_t>(rpmConst));
        std::string energy = readRaplFast(raplFd);
        std::cout << cpuRpm << " " << gpuRpm << " " << energy << "\n" << std::flush;
    };

    if (argc == 2 && std::strcmp(argv[1], "--interactive") == 0) {
        std::string line;
        while (std::getline(std::cin, line)) {
            emitOnce();
        }
    } else {
        emitOnce();
    }

    if (raplFd >= 0) ::close(raplFd);
    ::close(ecFd);
    return 0;
}