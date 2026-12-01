// Bodycam County - find the player's own Bodycam install and read its weapon
// list from the install's manifest. Nothing from Bodycam is copied into the
// mod: we only read the file names of the weapons the player already owns.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "log.hpp"

namespace bc {

inline bool FileExists(const std::string& p) {
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool DirExists(const std::string& p) {
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

inline std::string ReadWholeFile(const std::string& p, size_t maxBytes = 64u * 1024u * 1024u) {
    HANDLE f = CreateFileA(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    LARGE_INTEGER sz{};
    GetFileSizeEx(f, &sz);
    if (sz.QuadPart <= 0 || (uint64_t)sz.QuadPart > maxBytes) {
        CloseHandle(f);
        return "";
    }
    std::string s((size_t)sz.QuadPart, '\0');
    DWORD got = 0;
    BOOL ok = ReadFile(f, &s[0], (DWORD)s.size(), &got, nullptr);
    CloseHandle(f);
    if (!ok) return "";
    s.resize(got);
    return s;
}

// Steam libraryfolders.vdf: "path" "<dir>" pairs, old and new formats.
inline void VdfPaths(const std::string& vdf, std::vector<std::string>& out) {
    size_t from = 0;
    while (true) {
        size_t p = vdf.find("\"path\"", from);
        if (p == std::string::npos) break;
        size_t q = vdf.find('"', p + 6);
        if (q == std::string::npos) break;
        size_t e = vdf.find('"', q + 1);
        if (e == std::string::npos) break;
        std::string v = vdf.substr(q + 1, e - q - 1);
        std::string u;
        for (size_t i = 0; i < v.size(); i++) {
            if (v[i] == '\\' && i + 1 < v.size() && v[i + 1] == '\\') { u += '\\'; i++; }
            else u += v[i];
        }
        out.push_back(u);
        from = e + 1;
    }
}

inline std::string Join(const std::string& root, const char* tail) {
    std::string c = root;
    if (!c.empty() && c.back() != '\\' && c.back() != '/') c += '\\';
    return c + tail;
}

// A candidate library root qualifies if Bodycam's manifest is there.
inline std::string BodycamIn(const std::string& root) {
    std::string h = Join(root, "steamapps\\common\\Bodycam");
    if (FileExists(h + "\\Manifest_UFSFiles_Win64.txt")) return h;
    return "";
}

inline std::string SteamRegistryPath() {
    HKEY k = nullptr;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &k) != ERROR_SUCCESS)
        return "";
    char buf[MAX_PATH] = {};
    DWORD size = sizeof(buf), type = 0;
    LONG r = RegQueryValueExA(k, "SteamPath", nullptr, &type, (LPBYTE)buf, &size);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || type != REG_SZ || size == 0) return "";
    return std::string(buf);
}

inline std::string FindBodycamInstall() {
    std::vector<std::string> roots;
    roots.push_back("D:\\SteamLibrary");
    std::string reg = SteamRegistryPath();
    if (!reg.empty()) roots.push_back(reg);
    char buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("ProgramFiles(x86)", buf, MAX_PATH);
    if (n && n < MAX_PATH) roots.push_back(std::string(buf) + "\\Steam");
    n = GetEnvironmentVariableA("ProgramFiles", buf, MAX_PATH);
    if (n && n < MAX_PATH) roots.push_back(std::string(buf) + "\\Steam");

    for (const auto& r : roots) {
        std::string h = BodycamIn(r);
        if (!h.empty()) return h;
    }
    for (const auto& r : roots) {
        std::string vdfPath = Join(r, "steamapps\\libraryfolders.vdf");
        if (!FileExists(vdfPath)) continue;
        std::string vdf = ReadWholeFile(vdfPath, 4u * 1024u * 1024u);
        if (vdf.empty()) continue;
        std::vector<std::string> libs;
        VdfPaths(vdf, libs);
        for (const auto& lib : libs) {
            std::string h = BodycamIn(lib);
            if (!h.empty()) return h;
        }
    }
    return "";
}

struct BodycamInfo {
    bool found = false;
    std::string root;
    std::string err;
    int weaponCount = 0;
    std::vector<std::string> weapons;
};

// Reads the manifest and collects the unique weapon folder names under
// BodycamWeapons/Guns/. These are Bodycam's own model folder names, read from
// the player's install; the mod ships none of them.
inline BodycamInfo Load() {
    BodycamInfo info;
    std::string root = FindBodycamInstall();
    if (root.empty()) {
        info.err = "NOT_FOUND";
        AC_LOG("bodycam: install not found (Steam registry + libraryfolders.vdf)");
        return info;
    }
    info.root = root;
    std::string manifest = root + "\\Manifest_UFSFiles_Win64.txt";
    std::string data = ReadWholeFile(manifest);
    if (data.empty()) {
        info.err = "MANIFEST_UNREADABLE";
        AC_LOG("bodycam: manifest unreadable at %s", manifest.c_str());
        return info;
    }
    const std::string needle = "BodycamWeapons/Guns/";
    size_t pos = 0;
    while ((pos = data.find(needle, pos)) != std::string::npos) {
        pos += needle.size();
        size_t end = data.find_first_of("/\r\n", pos);
        if (end == std::string::npos) break;
        // Only a directory segment is a weapon set. Files directly under Guns/
        // (materials, FOV assets) end at a tab or newline, not a slash.
        if (data[end] != '/') { pos = end; continue; }
        std::string name = data.substr(pos, end - pos);
        if (!name.empty() && name != "00_Icon" && name != "Ammunition") {
            bool seen = false;
            for (const auto& w : info.weapons) {
                if (w == name) { seen = true; break; }
            }
            if (!seen) info.weapons.push_back(name);
        }
        pos = end;
    }
    info.found = true;
    info.weaponCount = (int)info.weapons.size();
    AC_LOG("bodycam: install = %s", root.c_str());
    AC_LOG("bodycam: manifest %.1f MB, %d weapon sets",
           (double)data.size() / (1024.0 * 1024.0), info.weaponCount);
    for (size_t i = 0; i < info.weapons.size() && i < 8; i++)
        AC_LOG("bodycam:   weapon[%zu] = %s", i, info.weapons[i].c_str());
    return info;
}

}  // namespace bc
