// Config and IPC checks for FakeMissile through the real swhook.dll (built from CORE_ROOT\src\hook\dllmain.cpp).
// run.bat copies WebMap and FakeMissile into <case>\plugins\, writes <case>\swhook.ini, then this program
// LoadLibrary's <case>\swhook.dll and drives its control plane (127.0.0.1, JSON lines) like swctl or the GUI does.
// The config.set / config.reload commands live in dllmain.cpp, so the in-process host in test_fakemissile.cpp
// cannot run these checks.
// usage: test_fakemissile_ipc <swhook.dll> <ipcPort> <case-dir>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "common/json.h"

namespace {
int failures = 0;

// The FakeMissile INI fixture. The retired standbyDepthM line must survive every save verbatim.
const char kInitial[] = "# FakeMissile INI compatibility fixture\r\n"
    "parkDepthM = 437.5\r\nstandbyDepthM = 777\r\ntrailM = 12.5\r\nstaleTicks = 200\r\n";

struct Plugin {
    std::string raw, id, state, reason;
};

void check(bool pass, const char* label) {
    std::printf("  %-96s %s\n", label, pass ? "ok" : "FAIL");
    if (!pass) ++failures;
}
bool send_all(SOCKET s, const char* p, size_t n) {
    while (n) { int r = send(s, p, (int)n, 0); if (r <= 0) return false; p += r; n -= (size_t)r; }
    return true;
}
std::string call(SOCKET s, const std::string& req) {
    std::string line = req + "\n";
    if (!send_all(s, line.data(), line.size())) return {};
    std::string out; char b[4096];
    while (out.find('\n') == std::string::npos) {
        int n = recv(s, b, sizeof b, 0);
        if (n <= 0) return {};
        out.append(b, (size_t)n);
    }
    out.resize(out.find('\n'));
    if (!out.empty() && out.back() == '\r') out.pop_back();
    return out;
}
bool ok(const std::string& r) { bool v = false; json::get_bool(r.c_str(), "ok", v); return v; }
double number(const char* obj, const char* key, double fallback = -1) {
    double v = fallback; if (obj) json::get_num(obj, key, v); return v;
}
std::string error_of(const std::string& r) {
    std::string e; json::get_str(r.c_str(), "error", e); return e;
}
std::vector<Plugin> plugins(const char* array) {
    std::vector<Plugin> out; if (!array) return out;
    json::for_each_elem(array, [&](const char* p) {
        Plugin q; q.raw = p;
        json::get_str(p, "id", q.id); json::get_str(p, "state", q.state); json::get_str(p, "reasonCode", q.reason);
        out.push_back(std::move(q));
    });
    return out;
}
const Plugin* by_id(const std::vector<Plugin>& p, const char* id) {
    for (const Plugin& q : p) if (q.id == id) return &q;
    return nullptr;
}
bool connect_ipc(int port, SOCKET& s) {
    s = INVALID_SOCKET;
    for (int i = 0; i < 150 && s == INVALID_SOCKET; ++i) {
        s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port);
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (connect(s, (sockaddr*)&a, sizeof a) == SOCKET_ERROR) { closesocket(s); s = INVALID_SOCKET; Sleep(100); }
    }
    if (s == INVALID_SOCKET) return false;
    DWORD timeout = 5000; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof timeout);
    return true;
}
bool wait_unmapped(const std::vector<std::string>& moduleNames) {
    bool gone = false;
    for (int i = 0; i < 150; ++i) {
        gone = GetModuleHandleA("swhook.dll") == nullptr;
        for (const std::string& name : moduleNames) if (GetModuleHandleA(name.c_str())) gone = false;
        if (gone) return true;
        Sleep(100);
    }
    return gone;
}
std::string read_bytes(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), {});
}
bool write_bytes(const std::string& path, const std::string& bytes) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write(bytes.data(), (std::streamsize)bytes.size());
    return (bool)f;
}
bool get_config_value(const std::string& response, const char* key, double expected) {
    const char* cfg = json::find_value(response.c_str(), "config");
    return number(cfg, key) == expected;
}
bool config_has_key(const std::string& response, const char* key) {
    const char* cfg = json::find_value(response.c_str(), "config");
    return cfg && json::find_value(cfg, key) != nullptr;
}
bool has_plugin_field(const std::string& response, const char* plugin, const char* name) {
    const char* fields = json::find_value(response.c_str(), "fields");
    bool found = false;
    if (fields) json::for_each_elem(fields, [&](const char* field) {
        std::string owner, fieldName;
        if (json::get_str(field, "plugin", owner) && json::get_str(field, "name", fieldName) &&
            owner == plugin && fieldName == name) found = true;
    });
    return found;
}
}

int main(int argc, char** argv) {
    if (argc != 4) {
        std::puts("usage: test_fakemissile_ipc <swhook.dll> <ipcPort> <case-dir>");
        return 2;
    }
    const std::string hookPath = argv[1], caseDir = argv[3];
    const int port = std::atoi(argv[2]);
    const std::string fakeIni = caseDir + "\\plugins\\fakemissile.ini";
    check(write_bytes(fakeIni, kInitial), "fixture: FakeMissile INI is written before the host loads");

    WSADATA wd{};
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) { std::puts("WSAStartup failed"); return 2; }
    HMODULE hook = LoadLibraryA(hookPath.c_str());
    if (!hook) {
        std::printf("LoadLibrary failed: %lu\n", GetLastError());
        WSACleanup();
        return 2;
    }
    SOCKET s = INVALID_SOCKET;
    if (!connect_ipc(port, s)) {
        std::puts("IPC connect failed");
        WSACleanup();
        return 2;
    }
    check(ok(call(s, "{\"cmd\":\"ping\"}")), "IPC ping responds");
    const std::string status = call(s, "{\"cmd\":\"status\"}");
    check(ok(status) && json::find_value(status.c_str(), "plugins") != nullptr &&
          json::find_value(status.c_str(), "mods") == nullptr,
          "status exposes plugins and no old mods array");
    const std::string stats = call(s, "{\"cmd\":\"stats.get\"}");
    check(ok(stats) && json::find_value(stats.c_str(), "plugins") != nullptr, "stats.get exposes plugins array");
    const std::vector<Plugin> p = plugins(json::find_value(status.c_str(), "plugins"));
    const Plugin* webmap = by_id(p, "webmap");
    const Plugin* fake = by_id(p, "fakemissile");
    check(webmap && webmap->state == "active" && fake && fake->state == "active",
          "WebMap and FakeMissile load together in dependency order");

    // The configuration checks, in the order of the original run_fakemissile_config_tests in SW_MultiSync's
    // tools\rectest\test_plugin_dllload.cpp (before the split). F1 to F4 are the cases of this migration; "start" and "save" are the
    // original load and save checks.
    std::string r = call(s, "{\"cmd\":\"config.get\"}");
    int fakeFields = 0;
    const char* fields = json::find_value(r.c_str(), "fields");
    if (fields) json::for_each_elem(fields, [&](const char* field) {
        std::string owner;
        if (json::get_str(field, "plugin", owner) && owner == "fakemissile") ++fakeFields;
    });
    check(ok(r) && read_bytes(fakeIni) == kInitial &&
          get_config_value(r, "fakemissile.enabled", 1) &&
          get_config_value(r, "fakemissile.parkUnderShip", 1) &&
          get_config_value(r, "fakemissile.parkDepthM", 437.5) &&
          get_config_value(r, "fakemissile.trailM", 12.5) &&
          get_config_value(r, "fakemissile.staleTicks", 200) &&
          !config_has_key(r, "fakemissile.standbyDepthM") && fakeFields == 5 &&
          has_plugin_field(r, "fakemissile", "fakemissile.parkDepthM") &&
          !has_plugin_field(r, "fakemissile", "fakemissile.standbyDepthM"),
          "start: FakeMissile loads the shared parkDepthM, defaults enabled, and omits retired standbyDepthM");

    r = call(s, "{\"cmd\":\"config.set\",\"key\":\"fakemissile.standbyDepthM\",\"value\":777}");
    check(!ok(r) && error_of(r) == "unknown_key",
          "F1 IPC rejects retired fakemissile.standbyDepthM as unknown_key");

    r = call(s, "{\"cmd\":\"config.set\",\"key\":\"fakemissile.parkDepthM\",\"value\":625.25}");
    const std::string saved = read_bytes(fakeIni);
    check(ok(r) && get_config_value(call(s, "{\"cmd\":\"config.get\"}"), "fakemissile.parkDepthM", 625.25) &&
          saved.find("# FakeMissile INI compatibility fixture\r\n") != std::string::npos &&
          saved.find("parkDepthM = 625.25") != std::string::npos &&
          saved.find("standbyDepthM = 777") != std::string::npos && saved.find("trailM = 12.5") != std::string::npos,
          "save: shared depth changes persist while the comment, retired key, and unrelated setting stay verbatim");

    const std::string standbyOnly = "# hand edit keeps the retired line opaque\r\n"
        "standbyDepthM = 777\r\ntrailM = 12.5\r\nstaleTicks = 200\r\n";
    const bool edited = write_bytes(fakeIni, standbyOnly);
    r = call(s, "{\"cmd\":\"config.reload\"}");
    check(edited && ok(r) && get_config_value(r, "fakemissile.enabled", 1) &&
          get_config_value(r, "fakemissile.parkDepthM", 300) &&
          get_config_value(r, "fakemissile.trailM", 12.5) &&
          get_config_value(r, "fakemissile.staleTicks", 200) &&
          !config_has_key(r, "fakemissile.standbyDepthM"),
          "F3 reload ignores standbyDepthM when parkDepthM is absent and uses the 300 m default");

    r = call(s, "{\"cmd\":\"config.set\",\"plugin\":\"fakemissile\",\"defaults\":true}");
    const bool defaultsOk = ok(r) &&
        get_config_value(r, "fakemissile.enabled", 1) && get_config_value(r, "fakemissile.trailM", 5) &&
        get_config_value(r, "fakemissile.parkDepthM", 300) && get_config_value(r, "fakemissile.parkUnderShip", 1) &&
        get_config_value(r, "fakemissile.staleTicks", 300);
    const std::string afterDefaults = read_bytes(fakeIni);
    check(defaultsOk && afterDefaults.find("# hand edit keeps the retired line opaque\r\n") != std::string::npos &&
          afterDefaults.find("standbyDepthM = 777") != std::string::npos &&
          afterDefaults.find("parkDepthM = 300") != std::string::npos,
          "F3 one defaults request restores all five values and retains the old row and comment");
    r = call(s, "{\"cmd\":\"config.reload\"}");
    check(ok(r) && get_config_value(r, "fakemissile.enabled", 1) &&
          get_config_value(r, "fakemissile.trailM", 5) && get_config_value(r, "fakemissile.parkDepthM", 300) &&
          get_config_value(r, "fakemissile.parkUnderShip", 1) && get_config_value(r, "fakemissile.staleTicks", 300) &&
          !config_has_key(r, "fakemissile.standbyDepthM"),
          "F3 all FakeMissile defaults remain effective after config.reload");

    const std::string beforeRangeReject = read_bytes(fakeIni);
    r = call(s, "{\"cmd\":\"config.set\",\"key\":\"fakemissile.parkDepthM\",\"value\":10001}");
    const std::string afterReject = call(s, "{\"cmd\":\"config.get\"}");
    check(!ok(r) && error_of(r) == "config_invalid" && read_bytes(fakeIni) == beforeRangeReject &&
          get_config_value(afterReject, "fakemissile.parkDepthM", 300),
          "F2 out-of-range shared depth is rejected with config_invalid, leaving the file and effective value unchanged");
    check(get_config_value(afterReject, "webmap.addonTank", 0),
          "F4 FakeMissile configuration changes leave WebMap configuration unchanged");

    const std::string unloadReply = call(s, "{\"cmd\":\"unload\"}");
    closesocket(s);
    s = INVALID_SOCKET;
    const bool unmapped = ok(unloadReply) && wait_unmapped({ "webmap.dll", "fakemissile.dll" });
    check(unmapped, "host and candidate DLLs are unmapped after unload");
    WSACleanup();

    if (failures) {
        std::printf("RESULT: FAIL (%d checks)\n", failures);
        return 1;
    }
    std::puts("RESULT: ok");
    return 0;
}
