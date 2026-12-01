// Bodycam County - Red Dead Redemption 2 x Bodycam.
//
// RDR2 is the host. Bodycam is a required companion: at runtime we read the
// player's own Bodycam install (its manifest) for the weapon set names, then
// put a bodycam over RDR2's world: first-person lens, REC overlay, dispatch
// calls and a footage rating. Story mode only.
//
// Loader: Ultimate ASI Loader. No Script Hook RDR2, no game files shipped.
// Native invocation + own script thread are the proven RDR2 paths from the
// public rdr2scripthook work (MIT), credited in CREDITS.md.
#include <windows.h>
#include <MinHook.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "bodycam.hpp"
#include "log.hpp"
#include "natives.hpp"
#include "pattern.hpp"
#include "thread.hpp"

// ---- natives used by this build (sheets/natives.json) ----------------------
namespace N {
constexpr uint64_t GET_GAME_TIMER = 0x4F67E8ECA7D3F667;
constexpr uint64_t PLAYER_PED_ID = 0x096275889B8E0EE0;
constexpr uint64_t PLAYER_ID = 0x217E9DC48139933D;
constexpr uint64_t GET_HASH_KEY = 0xFD340785ADF8CFB7;

constexpr uint64_t VAR_STRING = 0xFA925AC00EB830B9;
constexpr uint64_t DISPLAY_TEXT = 0xD79334A4BB99BAD1;
constexpr uint64_t SET_TEXT_COLOR = 0x50A41AD966910F03;
constexpr uint64_t SET_TEXT_SCALE = 0x4170B650590B3B00;
constexpr uint64_t BG_DISPLAY_TEXT = 0x16794E044C9EFB58;
constexpr uint64_t BG_SET_TEXT_COLOR = 0x16FA5CE47F184F1E;
constexpr uint64_t BG_SET_TEXT_SCALE = 0xA1253A3C870B6843;

constexpr uint64_t DRAW_RECT = 0x405224591DF02025;
constexpr uint64_t DRAW_MARKER = 0x2A32FAA57B937173;

constexpr uint64_t GET_ENTITY_COORDS = 0xA86D5F069399F44D;
constexpr uint64_t GET_DISTANCE_BETWEEN_COORDS = 0x0BE7F4E3CDBAFB28;
constexpr uint64_t GET_GROUND_Z_FOR_3D_COORD = 0x24FA4267BB8D2431;
constexpr uint64_t GET_ENTITY_HEALTH = 0x82368787EA73C0F7;
constexpr uint64_t IS_PED_DEAD_OR_DYING = 0x3317DEDB88C95038;

constexpr uint64_t REQUEST_MODEL = 0xFA28FE3A6246FC30;
constexpr uint64_t HAS_MODEL_LOADED = 0x1283B8B89DD5D1B6;
constexpr uint64_t IS_MODEL_VALID = 0x392C8D8E07B70EFC;
constexpr uint64_t SET_MODEL_AS_NO_LONGER_NEEDED = 0x4AD96EF928BD4F9A;
constexpr uint64_t CREATE_PED = 0xD49F9B0955C367DE;
constexpr uint64_t SET_PED_AS_NO_LONGER_NEEDED = 0x2595DD4236549CE3;

constexpr uint64_t GIVE_WEAPON_TO_PED = 0x5E3BDDBCB83F3D84;
constexpr uint64_t TASK_COMBAT_PED = 0xF166E48407BAC484;
constexpr uint64_t SET_PED_ACCURACY = 0x7AEFB85C1D49DEB6;
constexpr uint64_t SET_PED_SHOOT_RATE = 0x614DA022990752DC;
constexpr uint64_t SET_PED_KEEP_TASK = 0x971D38760FBC02EF;
constexpr uint64_t SET_BLOCKING_OF_NON_TEMPORARY_EVENTS = 0x9F8AA94D6D97DBF4;
constexpr uint64_t SET_PED_RELATIONSHIP_GROUP_HASH = 0xC80A74AC829DDD92;
constexpr uint64_t SET_RELATIONSHIP_BETWEEN_GROUPS = 0xBF25EB89375A37AD;
constexpr uint64_t ADD_RELATIONSHIP_GROUP = 0xF372BC22FCB88606;
constexpr uint64_t GET_PED_RELATIONSHIP_GROUP_HASH = 0x7DBDD04862D95F04;

constexpr uint64_t SET_PLAYER_WEAPON_DAMAGE_MODIFIER = 0x94D529F7B73D7A85;
constexpr uint64_t SET_PED_MOVE_RATE_OVERRIDE = 0x085BF80FA50A39D1;
constexpr uint64_t IS_PLAYER_CONTROL_ON = 0x7964097FCE4C244B;
constexpr uint64_t FORCE_FIRST_PERSON = 0x90DA5BA5C2635416;
constexpr uint64_t IS_FULL_FIRST_PERSON = 0xD1BA66940E94C547;

constexpr uint64_t GET_CLOCK_HOURS = 0xC82CF208C2B19199;
constexpr uint64_t GET_CLOCK_MINUTES = 0x4E162231B823DBBF;
constexpr uint64_t GET_CLOCK_SECONDS = 0xB6101ABE62B5F080;
constexpr uint64_t GET_CLOCK_DAY_OF_MONTH = 0xDF2FD796C54480A5;
constexpr uint64_t GET_CLOCK_MONTH = 0x2D44E8FC79EAB1AC;
constexpr uint64_t GET_CLOCK_YEAR = 0xE136DCA28C4A48BA;
}  // namespace N

namespace {

using UpdateSingleScripts_t = bool (*)(void*);
UpdateSingleScripts_t o_update_single_scripts = nullptr;

uintptr_t g_getNativeAddress = 0;
uintptr_t g_tick = 0;
uintptr_t g_tick_fallback = 0;
uintptr_t g_threadGlobal = 0;

void (*g_initScriptThread)(rage::scrThread*) = nullptr;
rage::eThreadState (*g_tickScriptThread)(rage::scrThread*, uint32_t) = nullptr;
void (*g_killScriptThread)(rage::scrThread*) = nullptr;
void* g_scriptHandlerMgr = nullptr;
bool* g_isInSession = nullptr;
rage::scrThread* g_thread = nullptr;
bool g_loggedOnline = false;

uint64_t g_ticks = 0;
bool g_worldReady = false;
uint32_t g_worldReadyAt = 0;
uint32_t g_controlOnAt = 0;
int g_drawFrames = 0;

bool g_bodycamOn = true;
bool g_firstPersonOk = false;
bool g_shiftActive = false;
uint32_t g_nextCallAt = 0;
int g_battery = 100;
uint32_t g_lastBatteryTick = 0;

bc::BodycamInfo g_bodycam;

using Vec3 = ac::NativeContext::Vec3;

struct CallState {
    bool active = false;
    bool engaged = false;
    bool modelRequested = false;
    uint32_t startedAt = 0;
    uint32_t modelRequestedAt = 0;
    int modelHash = 0;
    Vec3 point{};
    int type = 0;
    int suspect[2] = {0, 0};
    int spawned = 0;
    int healthAtStart = 0;
    int rating = 0;  // 0 none, 1 A, 2 B, 3 C
    uint32_t engagedAt = 0;
};

CallState g_call;

char g_banner[160] = {};
uint32_t g_bannerUntil = 0;

bool g_testMode = false;
std::string g_testChecksPath;
std::string g_testStatePath;
uint32_t g_lastStateAt = 0;
std::string g_reported;

const char* kCallTypes[] = {
    "ARMED DISTURBANCE",
    "SUSPICIOUS PERSON",
    "FIGHT IN PROGRESS",
    "SHOTS FIRED",
};

const char* kPedModels[] = {
    "a_m_m_valtownfolk_01",
    "a_m_m_rhddeputyresident_01",
    "player_zero",
};

int Hash(const char* name) {
    return (int)ac::Invoke<uint32_t>(N::GET_HASH_KEY, (uintptr_t)name);
}

const char* Lit(const char* text) {
    return (const char*)ac::Invoke<uint64_t>(
        N::VAR_STRING, (uint32_t)10, (uintptr_t)"LITERAL_STRING", (uintptr_t)text);
}

void DrawText(const char* text, float x, float y, float scale, int r, int g, int b) {
    const char* s = Lit(text);
    if (!s) return;
    ac::Invoke<void>(N::SET_TEXT_SCALE, scale, scale);
    ac::Invoke<void>(N::SET_TEXT_COLOR, r, g, b, 255);
    ac::Invoke<void>(N::DISPLAY_TEXT, (uintptr_t)s, x, y);
    // The main HUD text queue is suppressed in some gameplay states (the
    // proven ArthurContracts stack keeps a second copy on the background
    // queue for exactly this reason). Draw both so the overlay always shows.
    ac::Invoke<void>(N::BG_SET_TEXT_SCALE, scale, scale);
    ac::Invoke<void>(N::BG_SET_TEXT_COLOR, r, g, b, 255);
    ac::Invoke<void>(N::BG_DISPLAY_TEXT, (uintptr_t)s, x, y);
}

void DrawTextBg(const char* text, float x, float y, float scale, int r, int g, int b) {
    const char* s = Lit(text);
    if (!s) return;
    ac::Invoke<void>(N::BG_SET_TEXT_SCALE, scale, scale);
    ac::Invoke<void>(N::BG_SET_TEXT_COLOR, r, g, b, 255);
    ac::Invoke<void>(N::BG_DISPLAY_TEXT, (uintptr_t)s, x, y);
}

void DrawRect(float x, float y, float w, float h, int r, int g, int b, int a) {
    ac::Invoke<void>(N::DRAW_RECT, x, y, w, h, r, g, b, a, 0, 0);
}

Vec3 GetCoords(int entity) {
    return ac::Invoke<ac::NativeContext::Vec3>(N::GET_ENTITY_COORDS, entity, 1, 1);
}

float Distance(const Vec3& a, const Vec3& b) {
    return ac::Invoke<float>(N::GET_DISTANCE_BETWEEN_COORDS, a.x, a.y, a.z, b.x, b.y, b.z, 0);
}

bool GroundAt(float x, float y, float zRef, float& outZ) {
    float gz = 0.0f;
    int ok = ac::Invoke<int>(N::GET_GROUND_Z_FOR_3D_COORD, x, y, zRef, (uintptr_t)&gz, 0);
    if (ok) { outZ = gz; return true; }
    return false;
}

bool KeyPressed(int vk) {
    static bool down[256] = {};
    bool now = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool edge = now && !down[vk & 0xFF];
    down[vk & 0xFF] = now;
    return edge;
}

bool AlreadyReported(const char* name) {
    return g_reported.find(std::string("|") + name + "|") != std::string::npos;
}

void TestReport(const char* name, bool pass, const char* why = "") {
    if (g_testChecksPath.empty() || AlreadyReported(name)) return;
    g_reported += std::string("|") + name + "|";
    FILE* f = nullptr;
    fopen_s(&f, g_testChecksPath.c_str(), "a");
    if (!f) {
        AC_LOG("test: could not append to %s", g_testChecksPath.c_str());
        return;
    }
    if (pass) fprintf(f, "pass %s\n", name);
    else fprintf(f, "fail %s: %s\n", name, why ? why : "");
    fclose(f);
    AC_LOG("test: %s %s", pass ? "pass" : "fail", name);
}

std::string ParseTestChecksFile(const std::string& path, const std::string& dir) {
    std::string j = bc::ReadWholeFile(path, 1u * 1024u * 1024u);
    size_t k = j.find("\"checks\"");
    if (k == std::string::npos) return "";
    size_t colon = j.find(':', k);
    if (colon == std::string::npos) return "";
    size_t q1 = j.find('"', colon);
    if (q1 == std::string::npos) return "";
    size_t q2 = j.find('"', q1 + 1);
    if (q2 == std::string::npos) return "";
    std::string v = j.substr(q1 + 1, q2 - q1 - 1);
    std::string u;
    for (size_t i = 0; i < v.size(); i++) {
        if (v[i] == '\\' && i + 1 < v.size()) { u += v[i + 1]; i++; }
        else u += v[i];
    }
    // Melty's file is always inside %LOCALAPPDATA%\Melty\test; keep only the
    // name so a bad value can never make the mod write elsewhere.
    size_t slash = u.find_last_of("\\/");
    std::string name = slash == std::string::npos ? u : u.substr(slash + 1);
    if (name.empty() || name.find("..") != std::string::npos) return "";
    return dir + "\\" + name;
}

std::string FindTestChecksPath() {
    char base[MAX_PATH];
    DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", base, MAX_PATH);
    if (!n || n >= MAX_PATH) return "";
    std::string dir = std::string(base, n) + "\\Melty\\test";
    std::string preferred = dir + "\\bodycam-county.json";
    if (bc::FileExists(preferred)) {
        std::string p = ParseTestChecksFile(preferred, dir);
        if (!p.empty()) return p;
    }
    std::string pattern = dir + "\\*.json";
    WIN32_FIND_DATAA fd{};
    HANDLE h = FindFirstFileA(pattern.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return "";
    std::string found;
    FILETIME newest{};
    bool have = false;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        if (have && CompareFileTime(&fd.ftLastWriteTime, &newest) <= 0) continue;
        std::string p = ParseTestChecksFile(dir + "\\" + fd.cFileName, dir);
        if (p.empty()) continue;
        found = p;
        newest = fd.ftLastWriteTime;
        have = true;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    return found;
}

void Banner(const char* text, uint32_t now, uint32_t ms) {
    snprintf(g_banner, sizeof(g_banner), "%s", text);
    g_bannerUntil = now + ms;
    AC_LOG("banner: %s", text);
}

void SetWeapon(int ped, const char* name, int ammo) {
    int hash = Hash(name);
    int got = (int)ac::Invoke<uint32_t>(
        N::GIVE_WEAPON_TO_PED, ped, hash, ammo, 1, 0, 0, 0, 0.0f, 0.0f, 0, 1, 0.0f, 0);
    AC_LOG("weapon: %s hash=0x%X -> 0x%X ammo=%d", name, hash, got, ammo);
}

void GiveLoadout() {
    int ped = (int)ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
    int player = (int)ac::Invoke<uint32_t>(N::PLAYER_ID);
    if (!ped) return;
    SetWeapon(ped, "WEAPON_PISTOL_M1899", 200);
    SetWeapon(ped, "WEAPON_REPEATER_WINCHESTER", 200);
    SetWeapon(ped, "WEAPON_SHOTGUN_SEMIAUTO", 60);
    ac::Invoke<void>(N::SET_PLAYER_WEAPON_DAMAGE_MODIFIER, player, 1.15f);
    ac::Invoke<void>(N::SET_PED_MOVE_RATE_OVERRIDE, ped, 1.05f);
    AC_LOG("loadout: bodycam kit granted");
}

void StartShift(uint32_t now) {
    if (g_shiftActive) return;
    g_shiftActive = true;
    g_battery = 100;
    g_lastBatteryTick = now;
    g_nextCallAt = now + 2500;
    GiveLoadout();
    Banner("SHIFT START // BODYCAM ONLINE", now, 5000);
    AC_LOG("shift: started");
}

void ReleaseSuspects() {
    for (int i = 0; i < 2; i++) {
        int ped = g_call.suspect[i];
        if (!ped) continue;
        ac::Invoke<void>(N::SET_PED_AS_NO_LONGER_NEEDED, (uintptr_t)&ped);
        g_call.suspect[i] = 0;
    }
    g_call.spawned = 0;
    if (g_call.modelRequested) {
        if (g_call.modelHash) ac::Invoke<void>(N::SET_MODEL_AS_NO_LONGER_NEEDED, g_call.modelHash);
        g_call.modelRequested = false;
    }
}

void ResolveCall(bool abandoned, uint32_t now) {
    if (!g_call.active) return;
    int ped = (int)ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
    int health = ped ? ac::Invoke<int>(N::GET_ENTITY_HEALTH, ped) : 0;
    int damage = g_call.healthAtStart > 0 ? g_call.healthAtStart - health : 0;
    if (damage < 0) damage = 0;
    uint32_t elapsed = now - g_call.startedAt;
    int rating;
    if (abandoned) rating = 3;
    else if (elapsed < 25000 && damage <= 0) rating = 1;
    else if (elapsed < 45000 && damage < 40) rating = 2;
    else rating = 3;
    g_call.rating = rating;
    const char* letter = rating == 1 ? "A" : rating == 2 ? "B" : "C";
    char line[160];
    if (abandoned)
        snprintf(line, sizeof(line), "CALL CLOSED // NO FOOTAGE // RATING C");
    else
        snprintf(line, sizeof(line), "CODE 4 // FOOTAGE RATING %s", letter);
    Banner(line, now, 8000);
    AC_LOG("call: resolved abandoned=%d elapsed=%ums damage=%d rating=%s",
           (int)abandoned, elapsed, damage, letter);
    ReleaseSuspects();
    g_call.active = false;
    g_call.engaged = false;
    g_nextCallAt = now + 20000;
}

void SpawnSuspects(uint32_t now) {
    int model = g_call.modelHash;
    if (!model || !ac::Invoke<int>(N::HAS_MODEL_LOADED, model)) return;
    int playerPed = (int)ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
    if (!playerPed) return;

    static int group = 0;
    if (!group) {
        int g = 0;
        ac::Invoke<int>(N::ADD_RELATIONSHIP_GROUP, (uintptr_t)"BODYCAM_SUSPECTS", (uintptr_t)&g);
        group = g ? g : Hash("BODYCAM_SUSPECTS");
    }
    int playerGroup = (int)ac::Invoke<uint32_t>(N::GET_PED_RELATIONSHIP_GROUP_HASH, playerPed);
    if (!playerGroup) playerGroup = Hash("PLAYER");
    ac::Invoke<void>(N::SET_RELATIONSHIP_BETWEEN_GROUPS, 5, group, playerGroup);
    ac::Invoke<void>(N::SET_RELATIONSHIP_BETWEEN_GROUPS, 5, playerGroup, group);

    int weapon = Hash("WEAPON_REVOLVER_CATTLEMAN");
    int spawned = 0;
    for (int i = 0; i < 2; i++) {
        float ang = (float)(rand() % 628) / 100.0f;
        float dist = 2.0f + (float)(rand() % 4);
        float x = g_call.point.x + cosf(ang) * dist;
        float y = g_call.point.y + sinf(ang) * dist;
        float z = g_call.point.z;
        float gz = 0.0f;
        if (GroundAt(x, y, z + 5.0f, gz)) z = gz;
        int ped = (int)ac::Invoke<uint64_t>(
            N::CREATE_PED, model, x, y, z, 0.0f, 0, 1, 0, 0);
        if (!ped) {
            AC_LOG("spawn: CREATE_PED failed at %.1f %.1f %.1f", x, y, z);
            continue;
        }
        ac::Invoke<void>(N::SET_PED_RELATIONSHIP_GROUP_HASH, ped, group);
        ac::Invoke<uint32_t>(N::GIVE_WEAPON_TO_PED, ped, weapon, 60, 1, 0, 0, 0, 0.0f, 0.0f, 0, 1, 0.0f, 0);
        if (g_testMode) {
            // Test footage needs armed suspects on scene, not a firefight
            // that kills a driver who is not playing back.
            ac::Invoke<void>(N::SET_PED_ACCURACY, ped, 0);
            ac::Invoke<void>(N::SET_PED_SHOOT_RATE, ped, 0);
            ac::Invoke<void>(N::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, ped, 1);
        } else {
            ac::Invoke<void>(N::SET_PED_ACCURACY, ped, 35);
            ac::Invoke<void>(N::SET_PED_SHOOT_RATE, ped, 90);
            ac::Invoke<void>(N::SET_PED_KEEP_TASK, ped, 1);
            ac::Invoke<void>(N::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, ped, 1);
            ac::Invoke<void>(N::TASK_COMBAT_PED, ped, playerPed, 0, 0);
        }
        g_call.suspect[i] = ped;
        spawned++;
        AC_LOG("spawn: suspect %d ped=0x%X at %.1f %.1f %.1f", i, ped, x, y, z);
    }
    g_call.spawned = spawned;
    g_call.engaged = spawned > 0;
    g_call.engagedAt = now;
    TestReport("suspects-spawned", spawned > 0, spawned > 0 ? "" : "CREATE_PED failed");
    if (spawned > 0) {
        Banner("CODE 3 // SUSPECTS ON SCENE", now, 5000);
        AC_LOG("call: engaged with %d suspects", spawned);
    }
}

void BeginCall(uint32_t now) {
    if (!g_shiftActive || g_call.active) return;
    int ped = (int)ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
    if (!ped) return;
    Vec3 pc = GetCoords(ped);
    if (fabsf(pc.x) < 0.01f && fabsf(pc.y) < 0.01f) {
        AC_LOG("call: player coords not ready, retrying");
        g_nextCallAt = now + 1000;
        return;
    }
    float ang = (float)(rand() % 628) / 100.0f;
    float dist = g_testMode ? 10.0f : 55.0f + (float)(rand() % 25);
    float x, y;
    if (g_testMode) {
        // The Valentine spawn faces north; put the call straight ahead so
        // the test footage always shows the suspects.
        x = pc.x;
        y = pc.y + dist;
    } else {
        x = pc.x + cosf(ang) * dist;
        y = pc.y + sinf(ang) * dist;
    }
    float z = pc.z;
    float gz = 0.0f;
    if (!GroundAt(x, y, pc.z + 60.0f, gz) && !GroundAt(x, y, pc.z + 10.0f, gz)) {
        x = pc.x + cosf(ang) * 18.0f;
        y = pc.y + sinf(ang) * 18.0f;
        z = pc.z;
        AC_LOG("call: no ground at 60m, using near point");
    } else {
        z = gz;
    }

    memset(&g_call, 0, sizeof(g_call));
    g_call.active = true;
    g_call.startedAt = now;
    g_call.point = {x, y, z};
    g_call.type = rand() % 4;
    g_call.healthAtStart = ac::Invoke<int>(N::GET_ENTITY_HEALTH, ped);

    int model = Hash(kPedModels[0]);
    if (!ac::Invoke<int>(N::IS_MODEL_VALID, model)) {
        AC_LOG("call: model %s invalid, trying fallback", kPedModels[0]);
        model = Hash(kPedModels[2]);
    }
    if (!ac::Invoke<int>(N::IS_MODEL_VALID, model)) {
        AC_LOG("call: no valid suspect model (0x%X), call cancelled", model);
        memset(&g_call, 0, sizeof(g_call));
        g_nextCallAt = now + 15000;
        return;
    }
    g_call.modelHash = model;
    ac::Invoke<void>(N::REQUEST_MODEL, model, 0);
    g_call.modelRequested = true;
    g_call.modelRequestedAt = now;

    char line[160];
    snprintf(line, sizeof(line), "DISPATCH // %s", kCallTypes[g_call.type]);
    Banner(line, now, 5000);
    AC_LOG("call: %s at %.1f %.1f %.1f (dist %.1f from player)",
           kCallTypes[g_call.type], x, y, z, dist);
    TestReport("call-started", true);
}

void UpdateCall(uint32_t now) {
    if (!g_shiftActive) return;
    if (!g_call.active) {
        if (now >= g_nextCallAt) BeginCall(now);
        return;
    }
    if (g_call.modelRequested && !g_call.engaged) {
        if (!ac::Invoke<int>(N::HAS_MODEL_LOADED, g_call.modelHash)) {
            if (now - g_call.modelRequestedAt > 6000) {
                AC_LOG("call: model load timeout, cancelling");
                ResolveCall(true, now);
                return;
            }
        }
    }
    if (!g_call.engaged && g_call.modelRequested &&
        ac::Invoke<int>(N::HAS_MODEL_LOADED, g_call.modelHash)) {
        int ped = (int)ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
        Vec3 pc = ped ? GetCoords(ped) : Vec3{};
        float d = ped ? Distance(pc, g_call.point) : 0.0f;
        float radius = g_testMode ? 200.0f : 18.0f;
        if (d <= radius) SpawnSuspects(now);
    }
    if (g_call.engaged) {
        int alive = 0;
        for (int i = 0; i < 2; i++) {
            int ped = g_call.suspect[i];
            if (ped && !ac::Invoke<int>(N::IS_PED_DEAD_OR_DYING, ped, 1)) alive++;
        }
        if (alive == 0) {
            ResolveCall(false, now);
            return;
        }
        // In test mode, close the call after 30 s of footage and roll
        // straight into the next one, so a six-minute run shows several
        // dispatch/encounter/rating cycles instead of one long firefight.
        if (g_testMode && now - g_call.engagedAt > 30000) {
            AC_LOG("test: closing call after 30s for footage");
            ResolveCall(true, now);
            g_nextCallAt = now + 9000;
            return;
        }
    }
    if (now - g_call.startedAt > 180000) {
        AC_LOG("call: timeout");
        ResolveCall(true, now);
    }
}

void StopShift(uint32_t now) {
    if (!g_shiftActive) return;
    if (g_call.active) ResolveCall(true, now);
    g_shiftActive = false;
    Banner("SHIFT END // BODYCAM OFFLINE", now, 5000);
    AC_LOG("shift: ended");
}

void DrawHud(uint32_t now) {
    if (!g_bodycamOn) return;
    g_drawFrames++;

    // The overlay has to survive Melty's contact sheets (one frame every two
    // seconds, four frames per 1920px sheet), so every line is short, large,
    // and sits on its own dark plate. Rect x/y are the centre of the plate.

    // Top-left: REC, camera id, battery and the Bodycam link.
    if ((now / 600) % 2 == 0)
        DrawRect(0.017f, 0.046f, 0.012f, 0.020f, 255, 55, 45, 240);
    DrawText("REC", 0.032f, 0.030f, 0.40f, 255, 70, 60);
    DrawText("BODYCAM 01", 0.032f, 0.078f, 0.32f, 225, 240, 225);
    char link[96];
    if (g_bodycam.found)
        snprintf(link, sizeof(link), "BATT %d%% // LINK %d", g_battery, g_bodycam.weaponCount);
    else
        snprintf(link, sizeof(link), "BATT %d%% // NO LINK", g_battery);
    DrawText(link, 0.032f, 0.122f, 0.26f, 185, 220, 185);

    // Timestamp, top right.
    int h = ac::Invoke<int>(N::GET_CLOCK_HOURS);
    int m = ac::Invoke<int>(N::GET_CLOCK_MINUTES);
    int s = ac::Invoke<int>(N::GET_CLOCK_SECONDS);
    int day = ac::Invoke<int>(N::GET_CLOCK_DAY_OF_MONTH);
    int mon = ac::Invoke<int>(N::GET_CLOCK_MONTH);
    int year = ac::Invoke<int>(N::GET_CLOCK_YEAR);
    char ts[80];
    snprintf(ts, sizeof(ts), "%04d-%02d-%02d  %02d:%02d:%02d", year, mon, day, h, m, s);
    DrawText(ts, 0.676f, 0.040f, 0.28f, 225, 240, 225);

    // Center lens dot.
    DrawRect(0.4993f, 0.4984f, 0.0013f, 0.0024f, 255, 255, 255, 110);

    // Call plate, upper centre: dispatch, distance, suspects, rating.
    if (g_call.active) {
        int ped = (int)ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
        Vec3 pc = ped ? GetCoords(ped) : Vec3{};
        float d = ped ? Distance(pc, g_call.point) : 0.0f;
        char l1[160], l2[160];
        snprintf(l1, sizeof(l1), "DISPATCH // %s", kCallTypes[g_call.type]);
        if (g_call.engaged)
            snprintf(l2, sizeof(l2), "CODE 3 // %d SUSPECTS", g_call.spawned);
        else
            snprintf(l2, sizeof(l2), "RESPOND // %d M", (int)d);
        DrawText(l1, 0.225f, 0.188f, 0.36f, 255, 190, 70);
        DrawText(l2, 0.225f, 0.238f, 0.32f, 240, 240, 240);
        // The in-world marker native crashed on 1.0.1491.50 during the first
        // test (0xC0000005 right after the first call); the distance line above
        // carries the same information until a proven marker call exists.
    } else if (now < g_bannerUntil) {
        DrawText(g_banner, 0.225f, 0.188f, 0.36f, 255, 210, 90);
    } else if (!g_shiftActive) {
        DrawText("F5 START SHIFT // F7 BODYCAM", 0.260f, 0.205f, 0.30f, 200, 225, 200);
    }

    if (g_drawFrames == 30) TestReport("overlay-drawn", true);
}

// ---- own script thread (proven RDR2 path, see thread.hpp) ------------------
void SetActiveThread(rage::scrThread* t) {
    if (g_threadGlobal) *reinterpret_cast<rage::scrThread**>(g_threadGlobal) = t;
}
rage::scrThread* GetActiveThread() {
    return g_threadGlobal ? *reinterpret_cast<rage::scrThread**>(g_threadGlobal) : nullptr;
}

void OnTick();

void V_Dtor(rage::scrThread*) {}

rage::eThreadState V_Reset(rage::scrThread* self, rage::scrProgramId hash,
                            const void*, int) {
    memset(&self->context, 0, sizeof(self->context));
    self->context.scriptState = rage::ThreadStateIdle;
    self->context.scriptHash = hash;
    self->context.unk1 = (uint32_t)-1;
    self->context.unk2 = (uint32_t)-1;
    self->context.unk3 = 1;

    auto* base = reinterpret_cast<uint8_t*>(self);
    *reinterpret_cast<uint64_t*>(base + 0x720) = 0;
    *reinterpret_cast<uint32_t*>(base + 0x728) = 0;
    *reinterpret_cast<uint64_t*>(base + 0x730) = 0;
    *reinterpret_cast<uint32_t*>(base + 0x738) = 0;
    *reinterpret_cast<uint64_t*>(base + 0x740) = 0;
    *reinterpret_cast<uint32_t*>(base + 0x748) = 0;
    *reinterpret_cast<uint64_t*>(base + 0x750) = 0;
    *reinterpret_cast<uint32_t*>(base + 0x758) = 0;
    *reinterpret_cast<uint64_t*>(base + 0x760) = 0;
    *reinterpret_cast<uint32_t*>(base + 0x768) = 0;
    *reinterpret_cast<uint8_t*>(base + 0x770) = 0;
    *reinterpret_cast<uint64_t*>(base + 0x6E0) = 0;
    *reinterpret_cast<bool*>(base + 0x71A) = false;

    if (g_initScriptThread) g_initScriptThread(self);
    self->exitMessage = const_cast<char*>("Not aborted yet?");
    self->context.threadId = hash;

    ac::RegisterScriptOnMgr(g_scriptHandlerMgr, self);
    AC_LOG("script thread RESET+registered id=0x%X mgr=%p", hash, g_scriptHandlerMgr);
    return self->context.scriptState;
}

rage::eThreadState V_Run(rage::scrThread* self, int) {
    rage::scrThread* prev = GetActiveThread();
    SetActiveThread(self);
    if (self->context.scriptState != rage::ThreadStateKilled) OnTick();
    SetActiveThread(prev);
    return self->context.scriptState;
}

rage::eThreadState V_Update(rage::scrThread* self, int operationCount) {
    if (!g_tickScriptThread) return rage::ThreadStateKilled;
    return g_tickScriptThread(self, (uint32_t)operationCount);
}

void V_Kill(rage::scrThread* self) {
    if (g_killScriptThread) g_killScriptThread(self);
}

void DriveThread() {
    if (g_isInSession && *g_isInSession) {
        if (!g_loggedOnline) {
            AC_LOG("ONLINE SESSION detected - mod idles (story mode only)");
            g_loggedOnline = true;
        }
        return;
    }
    if (!g_thread) {
        const bool pathOk = g_initScriptThread && g_tickScriptThread &&
                            g_scriptHandlerMgr && g_threadGlobal;
        if (!pathOk) {
            OnTick();
            return;
        }
        if (!ac::Invoke<uint64_t>(N::PLAYER_PED_ID)) return;
        static void* vt[5];
        if (!vt[0]) {
            vt[0] = (void*)&V_Dtor;
            vt[1] = (void*)&V_Reset;
            vt[2] = (void*)&V_Run;
            vt[3] = (void*)&V_Update;
            vt[4] = (void*)&V_Kill;
        }
        g_thread = (rage::scrThread*)calloc(1, 0x788);
        if (!g_thread) return;
        g_thread->vptr_ = vt;
        uint32_t id = 0x10002;
        g_thread->scriptHash = id;
        V_Reset(g_thread, id, nullptr, 0);
        AC_LOG("thread path ACTIVE (own script thread)");
    }
    if (g_thread && g_tickScriptThread)
        g_tickScriptThread(g_thread, 13000000);
}

bool __fastcall HookedUpdateSingleScripts(void* collection) {
    bool r = o_update_single_scripts ? o_update_single_scripts(collection) : false;
    DriveThread();
    return r;
}

using IsDlcPresent_t = int(__fastcall*)(__int64, uint32_t);
IsDlcPresent_t o_is_dlc_present = nullptr;
int __fastcall HookedIsDlcPresent(__int64 a1, uint32_t dlc) {
    DriveThread();
    return o_is_dlc_present ? o_is_dlc_present(a1, dlc) : 0;
}

void WriteTestState(uint32_t now) {
    if (g_testStatePath.empty()) return;
    if (g_lastStateAt && now - g_lastStateAt < 1000) return;
    g_lastStateAt = now;
    int ped = (int)ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
    Vec3 p = ped ? GetCoords(ped) : Vec3{};
    int health = ped ? ac::Invoke<int>(N::GET_ENTITY_HEALTH, ped) : 0;
    int alive = 0;
    for (int i = 0; i < 2; i++) {
        int s = g_call.suspect[i];
        if (s && !ac::Invoke<int>(N::IS_PED_DEAD_OR_DYING, s, 1)) alive++;
    }
    const char* rating = g_call.rating == 1 ? "A" : g_call.rating == 2 ? "B" :
                         g_call.rating == 3 ? "C" : "";
    FILE* f = nullptr;
    fopen_s(&f, g_testStatePath.c_str(), "w");
    if (!f) return;
    fprintf(f,
            "{\"player\":[%.1f,%.1f,%.1f],\"health\":%d,\"shift\":%s,\"call\":%s,"
            "\"callPoint\":[%.1f,%.1f,%.1f],\"engaged\":%s,\"suspects\":%d,"
            "\"rating\":\"%s\",\"bodycam\":%s,\"weapons\":%d}\n",
            p.x, p.y, p.z, health, g_shiftActive ? "true" : "false",
            g_call.active ? "true" : "false",
            g_call.point.x, g_call.point.y, g_call.point.z,
            g_call.engaged ? "true" : "false",
            alive, rating, g_bodycamOn ? "true" : "false", g_bodycam.weaponCount);
    fclose(f);
}

void OnWorldReady() {
    AC_LOG("WORLD READY ped=0x%llX", (unsigned long long)ac::Invoke<uint64_t>(N::PLAYER_PED_ID));
    g_bodycam = bc::Load();
    g_testChecksPath = FindTestChecksPath();
    g_testMode = !g_testChecksPath.empty();
    if (g_testMode) {
        size_t slash = g_testChecksPath.find_last_of("\\/");
        if (slash != std::string::npos)
            g_testStatePath = g_testChecksPath.substr(0, slash + 1) + "bodycam-county-state.json";
        AC_LOG("test mode: checks file = %s", g_testChecksPath.c_str());
    }
    TestReport("bodycam-linked", g_bodycam.found && g_bodycam.weaponCount > 0,
               g_bodycam.err.c_str());
}

void OnTick() {
    g_ticks++;
    if (!ac::NativeResolver()) return;

    if (!g_worldReady) {
        // Wait for actual gameplay, not a menu or a loading screen: a ped
        // exists in some menus, but player control is only on in the world.
        uint64_t ped = ac::Invoke<uint64_t>(N::PLAYER_PED_ID);
        int player = (int)ac::Invoke<uint32_t>(N::PLAYER_ID);
        if (ped && ac::Invoke<int>(N::IS_PLAYER_CONTROL_ON, player)) {
            g_worldReady = true;
            g_worldReadyAt = ac::Invoke<uint32_t>(N::GET_GAME_TIMER);
            OnWorldReady();
        }
        return;
    }

    uint32_t now = ac::Invoke<uint32_t>(N::GET_GAME_TIMER);
    if (g_ticks % 600 == 0)
        AC_LOG("tick=%llu timer=%u shift=%d call=%d engaged=%d",
               (unsigned long long)g_ticks, now, (int)g_shiftActive, (int)g_call.active,
               (int)g_call.engaged);

    if (KeyPressed(VK_F7)) {
        g_bodycamOn = !g_bodycamOn;
        AC_LOG("bodycam: %s", g_bodycamOn ? "on" : "off");
    }
    if (KeyPressed(VK_F5)) {
        if (g_shiftActive) StopShift(now);
        else StartShift(now);
    }
    if (KeyPressed(VK_F6) && g_shiftActive && !g_call.active) BeginCall(now);
    if (KeyPressed(VK_F8) && g_call.active) ResolveCall(true, now);

    if (g_shiftActive) {
        if (now - g_lastBatteryTick > 40000 && g_battery > 1) {
            g_battery--;
            g_lastBatteryTick = now;
        }
    }

    if (g_testMode) {
        // Wait until the player has had control for a moment: world-ready
        // fires during the loading screen, when the coords are still moving.
        int player = (int)ac::Invoke<uint32_t>(N::PLAYER_ID);
        if (ac::Invoke<int>(N::IS_PLAYER_CONTROL_ON, player))
            g_controlOnAt = g_controlOnAt ? g_controlOnAt : now;
        else
            g_controlOnAt = 0;
        if (g_controlOnAt && now - g_controlOnAt > 1500) {
            if (!g_shiftActive) StartShift(now);
            if (g_shiftActive && !g_call.active && now - g_worldReadyAt > 4500 &&
                now >= g_nextCallAt)
                BeginCall(now);
        }
    }

    UpdateCall(now);

    if (g_bodycamOn) {
        int player = (int)ac::Invoke<uint32_t>(N::PLAYER_ID);
        if (ac::Invoke<int>(N::IS_PLAYER_CONTROL_ON, player)) {
            int forced = ac::Invoke<int>(N::FORCE_FIRST_PERSON);
            int full = ac::Invoke<int>(N::IS_FULL_FIRST_PERSON);
            if ((forced || full) && !g_firstPersonOk) {
                g_firstPersonOk = true;
                AC_LOG("first-person: forced=%d full=%d", forced, full);
                TestReport("first-person", true);
            }
        }
    }

    if (g_testMode) WriteTestState(now);

    DrawHud(now);
}

}  // namespace

DWORD WINAPI InitThread(LPVOID) {
    AC_LOG("=== Bodycam County starting ===");

    AC_LOG("step: scanning native resolver pattern");
    g_getNativeAddress = ac::FindPattern("48 8B 15 ? ? ? ? 4C 8B C9 49 F7 D1");
    AC_LOG("step: scan done -> %p", (void*)g_getNativeAddress);
    if (!g_getNativeAddress) {
        AC_LOG("NATIVE_RESOLVER_MISSING - mod disabled, game unaffected");
        return 0;
    }
    ac::NativeResolver() = (ac::GetNativeAddressFn)g_getNativeAddress;
    AC_LOG("RESOLVED get_native_address = %p", (void*)g_getNativeAddress);

    if (MH_Initialize() != MH_OK) {
        AC_LOG("MH_Initialize FAILED - mod disabled");
        return 0;
    }

    g_tick = ac::FindPattern(
        "48 89 5C 24 ? 48 89 6C 24 ? 48 89 74 24 ? 57 41 56 41 57 48 83 EC ? 45 33 F6 BD ? ? ? ?");
    if (g_tick) {
        if (MH_CreateHook((void*)g_tick, (void*)HookedUpdateSingleScripts,
                          (void**)&o_update_single_scripts) == MH_OK &&
            MH_EnableHook((void*)g_tick) == MH_OK) {
            AC_LOG("RESOLVED tick update_single_scripts = %p", (void*)g_tick);
        } else {
            AC_LOG("tick hook install FAILED (MH error)");
            g_tick = 0;
        }
    }
    if (!g_tick) {
        g_tick_fallback = ac::FindPattern("81 FA 00 00 00 00 75 0B 8A", -0x1E);
        if (g_tick_fallback &&
            MH_CreateHook((void*)g_tick_fallback, (void*)HookedIsDlcPresent,
                          (void**)&o_is_dlc_present) == MH_OK &&
            MH_EnableHook((void*)g_tick_fallback) == MH_OK) {
            AC_LOG("RESOLVED tick fallback is_dlc_present = %p", (void*)g_tick_fallback);
        } else {
            AC_LOG("TICK_NOT_FOUND - mod idles, game unaffected");
        }
    }

    uintptr_t curThread = ac::FindPattern("48 39 1D ? ? ? ? 75 ? 48 8D 05 ? ? ? ?");
    if (curThread) g_threadGlobal = ac::ResolveRipRelative<uintptr_t>(curThread, 3);
    AC_LOG("current_script_thread sig: %s global=%p",
           curThread ? "RESOLVED" : "not found", (void*)g_threadGlobal);

    uintptr_t p = ac::FindPattern("48 89 5C 24 ? 57 48 83 EC ? 83 89 ? ? ? ? ? 33 FF 83 A1");
    if (p) g_initScriptThread = (void (*)(rage::scrThread*))p;
    AC_LOG("init_script_thread: %s (%p)", p ? "RESOLVED" : "not found", (void*)p);

    p = ac::FindPattern("48 89 5C 24 ? 57 48 83 EC ? 80 B9 ? ? ? ? ? 8B FA 48 8B D9 74 ? 8B 41");
    if (p) g_tickScriptThread = (rage::eThreadState (*)(rage::scrThread*, uint32_t))p;
    AC_LOG("tick_script_thread: %s (%p)", p ? "RESOLVED" : "not found", (void*)p);

    p = ac::FindPattern("48 89 5C 24 ? 48 89 74 24 ? 57 48 83 EC ? 48 8B F9 8B 49");
    if (p) g_killScriptThread = (void (*)(rage::scrThread*))p;
    AC_LOG("kill_script_thread: %s (%p)", p ? "RESOLVED" : "not found", (void*)p);

    p = ac::FindPattern("48 8D 0D ? ? ? ? E8 ? ? ? ? 84 C0 75 ? 8B 8B ? ? ? ?");
    if (p) g_scriptHandlerMgr = (void*)ac::ResolveRipRelative<uintptr_t>(p, 3);
    AC_LOG("script_handler_mgr: %s (%p)", p ? "RESOLVED" : "not found", g_scriptHandlerMgr);

    p = ac::FindPattern("80 3D ? ? ? ? ? 74 ? 48 8B 0D ? ? ? ? E8 ? ? ? ? 0F B6 40 ?");
    if (p) g_isInSession = (bool*)ac::ResolveRipRelative<uintptr_t>(p, 2);
    AC_LOG("is_in_session: %s (%p value=%d)", p ? "RESOLVED" : "not found",
           (void*)g_isInSession, (g_isInSession && p) ? (int)*g_isInSession : -1);

    AC_LOG("self-test GET_GAME_TIMER = %u", ac::Invoke<uint32_t>(N::GET_GAME_TIMER));
    AC_LOG("=== init done ===");
    return 0;
}

LONG WINAPI VehLog(EXCEPTION_POINTERS* e) {
    if (!e || !e->ExceptionRecord) return EXCEPTION_CONTINUE_SEARCH;
    DWORD code = e->ExceptionRecord->ExceptionCode;
    bool fatal = code == 0xC0000005 || code == 0xC00000FD || code == 0xC000001D ||
                 code == 0xC0000094 || code == 0xC0000025 || code == 0xC0000409 ||
                 code == 0xE06D7363;
    if (!fatal) return EXCEPTION_CONTINUE_SEARCH;
    static volatile LONG busy = 0;
    if (InterlockedCompareExchange(&busy, 1, 0) != 0) return EXCEPTION_CONTINUE_SEARCH;
    AC_LOG("CRASH exception=0x%lX at %p", (unsigned long)code,
           e->ExceptionRecord->ExceptionAddress);
    busy = 0;
    return EXCEPTION_CONTINUE_SEARCH;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        char base[MAX_PATH] = {};
        DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", base, MAX_PATH);
        if (n && n < MAX_PATH) {
            std::string dir = std::string(base, n) + "\\BodycamCounty";
            CreateDirectoryA(dir.c_str(), nullptr);
            FILE* f = nullptr;
            fopen_s(&f, (dir + "\\log.txt").c_str(), "a");
            if (f) { fprintf(f, "[boot] DllMain PROCESS_ATTACH static-loaded\n"); fclose(f); }
        }
        DisableThreadLibraryCalls(hModule);
        AddVectoredExceptionHandler(1, VehLog);
        HANDLE th = CreateThread(nullptr, 0, InitThread, hModule, 0, nullptr);
        if (th) CloseHandle(th);
    }
    return TRUE;
}
