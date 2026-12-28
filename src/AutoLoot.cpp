// AutoLoot for Red Dead Redemption (PC), normal game and Undead Nightmare. Hands-free looting and picking, on foot and from horseback.
// On foot: every use of an object in the game has a switch, "auto play for player", that starts it without the button as soon as the
// button hint would appear. The game leaves it off for bodies and plants. This turns it on, so the game does everything else itself.
// Riding past: the game is asked to use the body or plant if it allows that from the saddle.
// Horse standing still next to it, no weapon drawn, no fight: hop off, let the game use it, hop back on.
// The game itself hands out the loot. Everything it tries goes to AutoLoot.log. Needs RedHook.
#include "common.h"
#include <algorithm>
#include <map>
#include <set>

static bool g_On = true, g_Hop = true, g_Foot = true; static float g_Range = 4.5f;
static int g_SaddleOk = 0, g_SaddleFail = 0, g_HopFail = 0;
static Actor g_Horse = 0; static uint64_t g_MountUntil = 0; static Vector3 g_MountFrom;      // a horse still to get back on
struct Try { uint64_t at = 0, next = 0; int saddle = 0; bool plant = false, hopped = false, done = false, allowed = false; };
static std::map<int, Try> g_Tried;
struct Target { int obj = 0, gringo = 0; bool plant = false; float d = 999; Vector3 pos; std::string name; };

static bool Riding(Actor a) { return RIDING::IS_ACTOR_RIDING(a); }                               // not IS_ACTOR_MOUNTED: that one is asked about the horse
static float Dist(const Vector3& a, const Vector3& b) { return std::hypot(a.x - b.x, a.z - b.z); }
static bool Fresh(int obj, uint64_t now) {
    auto i = g_Tried.find(obj); if (i == g_Tried.end()) return true;
    if (now - i->second.at > (i->second.plant ? 3000000u : 600000u)) { g_Tried.erase(i); return true; }   // plants grow back after a day in the game, numbers get reused
    return !i->second.done && now >= i->second.next;
}
// Called directly because the SDK declares these text arguments as int, which would cut the pointer in half.
static bool CanUse(int gringo, const char* how, Actor a) { return (Invoke<0xFA37C0FA, int>(gringo, how, a) & 0xFF) != 0; }     // GRINGO_ACTOR_CAN_USE

// The ways a body or plant can be used, by the names the game's scripts have for them.
static const char* const kWays[] = { "UseCase1", "UseCase", "nPlayerUse", "PlayerUse", "Male", "Human", "Loot" };
static bool HasWay(int gringo, const char* how) { return Invoke<0xBD503DC2, bool>(Invoke<0xECD4F604, int>(gringo, how)); }     // IS_GRINGO_COMPONENT_VALID, GRINGO_GET_USE_COMPONENT_EXT
static const char* How(const Target& t, Actor me, bool& can) {                                 // one that is allowed right now, otherwise one that exists
    const char* first = nullptr;
    for (const char* w : kWays) { if (CanUse(t.gringo, w, me)) { can = true; return w; } if (!first && HasWay(t.gringo, w)) first = w; }
    can = false; return first ? first : t.plant ? "UseCase" : "UseCase1";
}

// Plants go by names like "Player_Herb_RedSage", but some are only called "DIR_RedSage".
static bool Herb(const std::string& low) {
    for (const char* w : { "player_herb", "feverfew", "desertsage", "redsage", "hummingbirdsage", "butterflyweed", "goldencurrant", "prairiepoppy", "bluecurls", "snowdrop", "pricklypear" }) if (low.find(w) != std::string::npos) return true;
    return false;
}

static char* g_Exe = nullptr;
static bool Get(const void* from, void* to, size_t n);
static bool KnownGame() {                                                                       // three pieces of the code this depends on
    static const unsigned char upd[] = { 0x40, 0x55, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xC8, 0x48, 0x81, 0xEC, 0x38, 0x01, 0x00, 0x00 }, copy[] = { 0x41, 0x0F, 0xB6, 0x86, 0xCA, 0x00, 0x00, 0x00, 0x88, 0x07 }, spot[] = { 0x8B, 0x87, 0x04, 0x04, 0x00, 0x00 };
    unsigned char m[16]; auto same = [&](int at, const unsigned char* want, size_t n) { return Get(g_Exe + at, m, n) && !memcmp(m, want, n); };
    return same(0x371520, upd, sizeof upd) && same(0x3712CD, copy, sizeof copy) && same(0x371ACD, spot, sizeof spot);
}

// All reading and writing of the game's memory goes through Windows, which answers "no" for a bad address. Touching a bad address
// directly makes the game's crash handler close the game, even when the mod would have caught the error itself.
static bool Get(const void* from, void* to, size_t n) { SIZE_T g = 0; return (uintptr_t)from > 0xFFFF && ReadProcessMemory(GetCurrentProcess(), from, to, n, &g) && g == n; }
template<class T> static bool Get(const void* from, T& to) { return Get(from, &to, sizeof(T)); }
static bool Put(void* to, unsigned char v) { SIZE_T g = 0; return WriteProcessMemory(GetCurrentProcess(), to, &v, 1, &g) && g == 1; }

// The game's own list of things with a place: {pointer, number} pairs, 0x2000 of them. It holds several kinds, only kind 8 is something
// that can be used. The others are shorter and have something else where the parts below would be.
struct Slot { char* item; unsigned short number, free; unsigned pad; };
struct Spot { int obj; unsigned char* use; };
static Slot g_Slots[0x2000];
static bool Usable(const Slot& s, char** inst, unsigned char** use) {
    char* kind = nullptr; unsigned flags = 0; if (!s.item || !Get(s.item + 0x30, kind) || !Get(kind + 8, flags) || !(flags & 8)) return false;
    return Get(s.item + 0x60, *inst) && Get(s.item + 0x68, *use) && *inst && *use;
}
static int ReadSpots(Spot* out, int max) {
    char *pool = nullptr, *list = nullptr, *same = nullptr; int size = 0;
    if (!Get(g_Exe + 0x2C8ADC8, pool) || !Get(pool, list) || !Get(pool + 0x10, size) || !Get(g_Exe + 0x2C82150, same) || list != same || size != 0x2000) return -1;
    if (!Get(list, g_Slots, sizeof g_Slots)) return -2;
    int n = 0;
    for (const Slot& s : g_Slots) { char* inst; unsigned char* use; int obj; if (n < max && Usable(s, &inst, &use) && Get(inst + 0x44, obj)) out[n++] = { obj, use }; }
    return n;
}
static bool Switch(unsigned char* use, bool on, unsigned char* was) {                           // m_bAutoPlayForPlayer, only where the player may use it at all (m_bPlayerUsable)
    if (!Get(use + 0xBC, was, 19)) return false;
    for (int i = 0; i < 19; i++) if (was[i] > 1) return false;                                  // 19 yes/no values in a row, otherwise this is not what it should be
    if (was[0] == 1 && was[14] != (on ? 1 : 0)) Put(use + 0xCA, on ? 1 : 0);
    return true;
}
struct Offer { int spot = 0, taken = 0, obj = 0; unsigned char autoUse = 0; };                 // what the game would use if the button was pressed now
static bool ReadOffer(Offer* o) {
    char *pl = nullptr, *u = nullptr, *list = nullptr; unsigned char there = 0;
    if (!Get(g_Exe + 0x22DAF30, pl) || !Get(pl + 0x5E9, there) || !there || !Get(pl + 0x118, u)) return false;
    if (!Get(u + 0x404, o->spot) || !Get(u + 0x190, o->taken) || !Get(u + 0x400, o->autoUse)) return false;
    int h = o->spot ? o->spot : o->taken, i = h & 0xFFFF; Slot s; char* inst; unsigned char* use;
    if (h && i < 0x2000 && Get(g_Exe + 0x2C82150, list) && Get(list + i * 16, s) && s.number == (unsigned short)((unsigned)h >> 16) && Usable(s, &inst, &use) && !Get(inst + 0x44, o->obj)) o->obj = 0;
    return true;
}

static std::vector<Target> g_Near;                                                              // bodies and plants the game has ready, with their place
static std::map<int, int> g_Used; static uint64_t g_Fight = 0; static int g_Lines = 0;
static bool Fighting() { return (Invoke<0x6576AD43, int>(0) & 0xFF) != 0; }
static int Kind(const std::string& low) { return low == "loot" || low == "loot_corpse" ? 1 : Herb(low) ? 2 : 0; }
static void Scan(Actor me) {
    static Spot spots[0x2000]; static std::set<int> seen; uint64_t now = GetTickCount64(); g_Near.clear(); if (!Playing(me)) return;
    if (Fighting()) g_Fight = now;
    Offer o; bool ok = ReadOffer(&o); int n = ReadSpots(spots, 0x2000), bodies = 0, plants = 0; Vector3 p = ACTOR::GET_POSITION(me);
    bool want = g_On && g_Foot && now - g_Fight > 1500 && !(o.obj && g_Used.count(o.obj) && g_Used[o.obj] >= 2);      // twice on the same thing is enough
    if (seen.size() > 3000) seen.clear(); if (g_Used.size() > 3000) g_Used.clear();
    for (int i = 0; i < n; i++) {
        int obj = spots[i].obj; if (!OBJECT::IS_OBJECT_VALID(obj)) continue;
        std::string name = ObjName(obj); int kind = Kind(Low(name)); if (!kind) continue; (kind == 1 ? bodies : plants)++;
        unsigned char f[19] = {}; if (!Switch(spots[i].use, want, f)) continue;
        Target t; t.obj = obj; t.gringo = OBJECT::GET_GRINGO_FROM_OBJECT(obj); t.plant = kind == 2; t.pos = OBJECT::GET_OBJECT_POSITION(obj); t.d = Dist(p, t.pos); t.name = name;
        if (t.d < 8 && seen.insert(obj).second && g_Lines++ < 400) Log("%s '%s' %.1f m away (height %.1f), usable by the player %d, was automatic %d, in a fight %d", kind == 1 ? "body" : "plant", name.c_str(), t.d, t.pos.y - p.y, f[0], f[14], f[5]);
        if (f[0] == 1 && CORE::IS_GRINGO_VALID(t.gringo)) g_Near.push_back(t);
    }
    static int lastObj = 0, lastUse = 0; int use = ENTITY::GET_CURRENT_GRINGO(me); if (!CORE::IS_GRINGO_VALID(use)) use = 0;
    if (ok && o.obj != lastObj) { lastObj = o.obj; if (o.obj && g_Lines++ < 400) Log("the game offers '%s', automatic %d, taken %d, weapon out %d, riding %d", ObjName(o.obj).c_str(), o.autoUse, o.taken != 0, INVENTORY::IS_WEAPON_DRAWN(me) != 0, Riding(me)); }
    if (use != lastUse) {
        if (use) { std::string name = ObjName(use); int kind = Kind(Low(name)); if (kind) g_Used[use]++; if (g_Lines++ < 400) Log("%s '%s'", kind == 1 ? "LOOTING" : kind == 2 ? "PICKING" : "using", name.c_str()); }
        lastUse = use;
    }
    static uint64_t told = 0; if (now - told > 30000) {
        told = now; float d = 999; std::string name = "nothing"; for (auto& t : g_Near) if (t.d < d) { d = t.d; name = t.name; }
        Log("around: %d usable things, %d bodies, %d plants, nearest %s %.0f m, automatic %d, player info %d", n, bodies, plants, name.c_str(), d, want, ok);
    }
}
static bool Find(Target& best) {
    uint64_t now = GetTickCount64(); for (auto& t : g_Near) if (t.d < g_Range && t.d < best.d && Fresh(t.obj, now)) best = t;
    return best.d < 900;
}

// Waits until the player is using exactly this target, then until that ends. Stops early on death or a fade.
static bool WaitUse(Actor me, int gringo, int startMs) {
    uint64_t t0 = GetTickCount64();
    while (ENTITY::GET_CURRENT_GRINGO(me) != gringo) { if (!Playing(me) || GetTickCount64() - t0 > (uint64_t)startMs) return false; ScriptWait(20); }
    t0 = GetTickCount64();
    while (Playing(me) && ENTITY::GET_CURRENT_GRINGO(me) == gringo && GetTickCount64() - t0 < 12000) ScriptWait(20);
    return true;
}
static bool Use(Actor me, const Target& t, const char* how, int startMs) {
    TASKS::TASK_USE_GRINGO(me, t.gringo, how, 1, 1);
    if (WaitUse(me, t.gringo, startMs)) return true;
    if (Playing(me)) TASKS::TASK_CLEAR(me);                                                     // don't leave a refused order behind
    return false;
}

static bool InVehicle(Actor a) { return Invoke<0xDE19A1F9, bool>(a) || Invoke<0xDC99C124, bool>(a) || Invoke<0x12325AE7, bool>(a); }   // riding, driving or inside one
static bool Wet(Actor a) { return Invoke<0x7D65D9C7, bool>(a); }
static bool Calm(Actor me) {   // never in the middle of a scene or in a vehicle
    return Playing(me) && !CORE::IS_GAME_PAUSED() && !Invoke<0xA61FA36B, bool>() && !InVehicle(me) && (Invoke<0x9613C2D0, int>(0) & 0xFF);
}
static void Remount(Actor me) {   // keeps trying for a few seconds; gives up if you walk away, a fight starts or the horse is gone
    static uint64_t next = 0; uint64_t now = GetTickCount64(); if (!g_MountUntil) return;
    if (Riding(me)) { g_MountUntil = 0; return; }
    if (now > g_MountUntil || !Calm(me) || Fighting() || !ENTITY::IS_ACTOR_VALID(g_Horse) || HEALTH::IS_ACTOR_DEAD(g_Horse) ||
        Dist(ACTOR::GET_POSITION(me), g_MountFrom) > 4 || Dist(ACTOR::GET_POSITION(me), ACTOR::GET_POSITION(g_Horse)) > 15) { g_MountUntil = 0; Log("  not getting back on the horse"); return; }
    if (now < next || Using(me)) return; next = now + 500;
    RIDING::ACTOR_MOUNT_ACTOR(me, g_Horse);
}
static void WantHorse(Actor me, Actor horse) { g_Horse = horse; g_MountFrom = ACTOR::GET_POSITION(me); g_MountUntil = GetTickCount64() + 6000; }

static bool Gone(Actor me) { return !Playing(me) || me != Me(); }   // died, or another save was loaded while waiting

static void Hop(Actor me, Actor horse, const Target& t, Try& tr) {
    tr.hopped = true; tr.done = true;
    ACTOR::ACTOR_DISMOUNT_NOW(me);
    for (int i = 0; i < 40 && Riding(me); i++) ScriptWait(25);
    if (Gone(me)) return;
    if (Riding(me)) { Log("  hop: could not get off"); g_HopFail++; return; }
    ScriptWait(150); if (Gone(me)) return;
    bool can = false, moved = false, ok = false; const char* how = How(t, me, can);
    if (!can && CORE::IS_GRINGO_VALID(t.gringo)) {                                              // just out of reach: step next to it
        Vector3 s = ACTOR::GET_POSITION(me); float dx = s.x - t.pos.x, dz = s.z - t.pos.z, l = std::hypot(dx, dz);
        if (l > 1.0f && l < 4.0f) { s.x = t.pos.x + dx / l * .8f; s.z = t.pos.z + dz / l * .8f; s.y = (std::max)(s.y, t.pos.y); ACTOR::TELEPORT_ACTOR(me, &s, true, true, true); moved = true; ScriptWait(250); if (Gone(me)) return; how = How(t, me, can); }
    }
    if (g_Foot) {
        uint64_t t0 = GetTickCount64(); while (Playing(me) && !Using(me) && GetTickCount64() - t0 < 1200) { Scan(me); ScriptWait(50); }
        t0 = GetTickCount64(); while (Playing(me) && Using(me) && GetTickCount64() - t0 < 12000) { ok = true; ScriptWait(20); }
        if (Gone(me)) return; if (ok) Scan(me);
    }
    if (!ok && (can || HasWay(t.gringo, how))) { ok = Use(me, t, how, 1500); if (Gone(me)) return; }   // refused: most likely picked already
    g_HopFail = ok ? 0 : g_HopFail + 1;
    Log("  hop: allowed %d with %s, stepped closer %d, used %d", can, how, moved, ok);
    WantHorse(me, horse);
}

static void Tick() {
    static Vector3 last; static uint64_t lastAt = 0, still = 0;
    Actor me = Me(); if (!Calm(me)) {
        static uint64_t told = 0; uint64_t now = GetTickCount64();                              // say why it is waiting, for bug reports
        if (Playing(me) && now - told > 60000) { told = now; Log("waiting: paused %d, scene %d, vehicle %d, controllable %d", CORE::IS_GAME_PAUSED(), Invoke<0xA61FA36B, bool>(), InVehicle(me), Invoke<0x9613C2D0, int>(0)); }
        still = 0; lastAt = 0; return;
    }
    if (!Riding(me)) { still = 0; lastAt = 0; if (g_MountUntil) Remount(me); return; }
    if (g_MountUntil) { g_MountUntil = 0; Log("  back on the horse"); }
    Actor horse = RIDING::GET_MOUNT(me); Vector3 p = ACTOR::GET_POSITION(me); uint64_t now = GetTickCount64();
    float speed = lastAt && now > lastAt ? Dist(p, last) * 1000.0f / (now - lastAt) : 99.0f; last = p; lastAt = now;
    if (speed > 1.0f) still = 0; else if (!still) still = now;
    bool saddle = g_SaddleOk > 0 || g_SaddleFail < 6, hop = g_Hop && still && now - still > 700;
    if ((!saddle && !hop) || Using(me)) return;
    Target t; if (!Find(t)) return;
    if (g_Tried.size() > 2000) g_Tried.clear();
    bool first = !g_Tried.count(t.obj), can = false; Try& tr = g_Tried[t.obj]; tr.at = now; tr.plant = t.plant;
    const char* how = How(t, me, can); bool drawn = INVENTORY::IS_WEAPON_DRAWN(me) != 0;
    if (first) Log("%s '%s' %.1f m, speed %.1f, allowed from the saddle %d (%s), gait %d, weapon out %d", t.plant ? "plant" : "body", t.name.c_str(), t.d, speed, can, how, (int)ENTITY::GET_ACTOR_GAIT_TYPE(me), drawn);
    if (can && !tr.allowed) { tr.allowed = true; Log("  allowed at %.1f m", t.d); }
    if (saddle && tr.saddle < 2 && can && !drawn && !Fighting()) {                    // the game puts the weapon away for this, so never in a fight
        tr.saddle++; tr.next = now + 700;
        bool ok = Use(me, t, how, 350); if (Gone(me)) return; bool on = Riding(me);
        Log("  from the saddle: used %d, still riding %d", ok, on);
        if (ok) { g_SaddleOk++; tr.done = true; }
        else if (can && ++g_SaddleFail == 6 && !g_SaddleOk) Log("the game refuses from the saddle, only hopping off from now on");
        if (!on) WantHorse(me, horse);
        if (ok || !on) return;
    }
    if (tr.saddle >= 2 && !hop) tr.next = now + 700;                                            // let something else nearby have a turn
    if (hop && !drawn && !tr.hopped && !Fighting() && Calm(me) && t.d < 3 && std::fabs(p.y - t.pos.y) < 2 && !Wet(me) && !Wet(horse)) Hop(me, horse, t, tr);
}

static void Script() {
    g_Name = "AutoLoot"; g_On = Cfg("Enabled", 1) != 0; g_Hop = Cfg("HopOffWhenStopped", 1) != 0; g_Foot = Cfg("OnFoot", 1) != 0; g_Range = Cfg("RangeCentimetres", 450) / 100.0f;
    int key = Cfg("KeyToggle", VK_F7), pad = Cfg("ControllerToggle", 1);
    g_Exe = (char*)GetModuleHandleA(nullptr); bool known = KnownGame(); if (!known) g_On = false;
    Log("--- AutoLoot 0.10.1 started, enabled %d, game version %s", g_On, known ? "known" : "NOT known, so it does nothing"); ScriptWait(8000); if (!known) { for (;;) ScriptWait(1000); }
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); double worst = 0;
    for (uint64_t next = 0, scan = 0;;) {
        if ((Tap(key) || (pad && BothSticks() == 2)) && Playing(Me())) { g_On = !g_On; CfgSet("Enabled", g_On); Say(g_On ? "Auto loot on" : "Auto loot off"); }
        if (GetTickCount64() >= scan) { LARGE_INTEGER a, b; QueryPerformanceCounter(&a); Scan(Me()); QueryPerformanceCounter(&b); double ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart; static double most = 0; if (ms > most + 2) { most = ms; Log("slowest scan: %.1f ms", ms); } scan = GetTickCount64() + (uint64_t)(std::max)(100.0, ms * 40); }
        if (g_On && GetTickCount64() >= next) {
            size_t tried = g_Tried.size(); LARGE_INTEGER a, b; QueryPerformanceCounter(&a); Tick(); QueryPerformanceCounter(&b);
            double ms = (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart; bool plain = tried == g_Tried.size() && ms < 100;
            if (plain && ms > worst + 1) { worst = ms; Log("slowest look around: %.1f ms", ms); }
            next = GetTickCount64() + (uint64_t)(plain ? (std::max)(250.0, ms * 60) : 250.0);      // look less often if looking is slow
        }
        ScriptWait(0);
    }
}
