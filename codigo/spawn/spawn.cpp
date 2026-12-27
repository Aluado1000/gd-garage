// Kerosene - entity creation that works when ViceHook's spawn* calls can't.
//
// GTA VI creates entities through async natives that need a token for the *calling script program's*
// create-task type (vicehook/docs/SPAWNING.md). ViceHook finds that program through the game's TLS
// block at gs:[0x58][16]. On VIctory builds where the game's TLS slot is a different one, ViceHook finds no
// program and every spawnVehicle / spawnPed fails with "no ... task type in this script program".
// Seen in game on 2026-12-02: slot 16 had no script context, slot 33 had the context, a program with
// 4 type ranges, and the vehicle / ped / object task types (tokens 32118 / 30611 / 30751).
//
// So Kerosene finds the slot itself: the TLS slot whose block has a script context at +0x1478 whose vtable
// and fn[4] lie in the game image, and whose fn[4] returns a program with type ranges. Everything after
// that is ViceHook's own sequence (spawn.cpp): token lookup, create native, pin the task with the engine's
// strong-handle helper, wait for status 5, read the entity at +0x28, release the pin. Addresses are for
// build 1.0.2.1 (the only build ViceHook supports).
#include "kerosene.h"

#ifdef _WIN32
#include <intrin.h>
#endif

namespace vspawn {
namespace {
constexpr uint32_t kBuild = 1794606036u;
constexpr uint64_t kPinRva = 0x381A110, kUnpinRva = 0x205D410;
constexpr uint64_t kVehicleTask = 0xB160382E3F59FF92ull, kPedTask = 0x50C400F33D4A0D55ull;
constexpr uint64_t kCreateVehicle = 0xE964952958DEF7B3ull, kCreatePed = 0x84FAC91ED5FE7B56ull;
// Objects (0.12.0, Spawn by Hash): the game's object create task and VI_CREATE_OBJECT_ASYNC (vicehook/docs/SPAWNING.md),
// as Kyuhl wrote it first for his Spooner (pull request #106).
constexpr uint64_t kObjectTask = 0x5A67CA801EB43EC7ull, kCreateObject = 0xB5D931480F975EE7ull;
constexpr int kMaxFrames = 300;
// 0.13.1: a create is waited for by time too, at least kMaxWaitS. 300 frames alone were 2 s at 144 FPS: a create the
// game was still busy with (streaming, or no room for one more ped with ~120 spawned) was given up on while it kept
// running, then asked for again (ViceHook's spawn*, then the caller's retry), and when room came back every one of
// them landed: animals and people nobody asked for (a report: three Florida Bobcats after Delete All).
constexpr double kMaxWaitS = 12.0;
constexpr double kLateWatchS = 600.0;  // a create given up on is watched this long for what it makes
constexpr int kGiveFrames = 90;  // an item give reports back within a few frames

uint64_t g_imgLo = 0, g_imgHi = 0;
int g_slot = -1;

bool readable(uint64_t p, size_t n) {
    if (p < 0x10000 || p + n < p) return false;
    MEMORY_BASIC_INFORMATION mi;
    for (uint64_t q = p & ~0xFFFull; q < p + n; q += 0x1000) {
        if (!VirtualQuery(reinterpret_cast<void*>(q), &mi, sizeof(mi)) || mi.State != MEM_COMMIT ||
            (mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) || !(mi.Protect & 0xEE))
            return false;
    }
    return true;
}
uint64_t rd64(uint64_t p) { return readable(p, 8) ? *reinterpret_cast<uint64_t*>(p) : 0; }
uint32_t rd32(uint64_t p) { return readable(p, 4) ? *reinterpret_cast<uint32_t*>(p) : 0; }

bool imageRange() {
    if (g_imgHi) return true;
    uint64_t base = reinterpret_cast<uint64_t>(getGameBase());
    if (!readable(base, 0x400)) return false;
    uint32_t pe = rd32(base + 0x3C);
    uint32_t size = rd32(base + pe + 0x18 + 0x38);  // OptionalHeader.SizeOfImage
    if (!size) return false;
    g_imgLo = base;
    g_imgHi = base + size;
    return true;
}
bool inImage(uint64_t p) { return p >= g_imgLo && p < g_imgHi; }

// The game's TLS block for this OS thread (fibers can move between OS threads at WAIT: call each time).
#ifdef _WIN32
uint64_t blockAt(int slot) { return rd64(__readgsqword(0x58) + uint64_t(slot) * 8); }
#else
uint64_t blockAt(int) { return 0; }  // simulator: no game TLS, so creation falls back to ViceHook's calls
#endif

// The script program the task builder would use, through slot `slot`; 0 if that slot isn't the game's.
uint64_t programVia(int slot) {
    uint64_t blk = blockAt(slot);
    uint64_t ctx = blk ? rd64(blk + 0x1478) : 0;
    uint64_t vt = ctx && readable(ctx, 8) ? rd64(ctx) : 0;
    uint64_t f4 = vt && inImage(vt) ? rd64(vt + 0x20) : 0;
    if (!f4 || !inImage(f4)) return 0;
    uint64_t prog = reinterpret_cast<uint64_t (*)(uint64_t)>(f4)(ctx);
    uint32_t count = prog ? rd32(prog + 0x144) : 0;
    return (count > 0 && count <= 64 && readable(rd64(prog + 0x148), 24)) ? prog : 0;
}

uint64_t currentProgram() {
    if (!imageRange()) return 0;
    if (g_slot >= 0) {
        if (uint64_t p = programVia(g_slot)) return p;
    }
    for (int k = 0; k < 128; ++k) {
        if (uint64_t p = programVia(k)) {
            if (k != g_slot) util::log("spawn: the game's TLS slot is %d (ViceHook assumes 16)", k);
            g_slot = k;
            return p;
        }
    }
    return 0;
}

uint32_t tokenScan(uint64_t prog, uint64_t typeHash);
// Kept per program and type, found or not (0.13.1): a type a program doesn't have was searched for again on every
// spawn, a page check per 4 KiB of ~6 MB of type records, slow under Wine.
uint32_t tokenFor(uint64_t prog, uint64_t typeHash) {
    struct K { uint64_t prog, hash; uint32_t tok; };
    static std::vector<K> known;
    for (const K& k : known)
        if (k.prog == prog && k.hash == typeHash) return k.tok;
    const uint32_t t = tokenScan(prog, typeHash);
    if (known.size() > 256) known.clear();
    known.push_back({prog, typeHash, t});
    return t;
}
uint32_t tokenScan(uint64_t prog, uint64_t typeHash) {
    static uint64_t cProg = 0, cHash = 0;
    static uint32_t cTok = 0;
    if (prog == cProg && typeHash == cHash) return cTok;
    uint64_t tab = rd64(prog + 0x148);
    uint32_t count = rd32(prog + 0x144);
    for (uint32_t i = 0; i < count && i < 64; ++i) {
        uint64_t e = tab + i * 24ull;
        if (!readable(e, 24)) break;
        uint64_t recs = rd64(rd64(e) + 0x30);
        uint32_t base = rd32(e + 0x10), end = rd32(e + 0x14);
        if (!recs || end <= base || end - base > 200000) continue;
        for (uint32_t first = base; first < end; first += 1024) {
            uint32_t n = std::min<uint32_t>(1024, end - first);
            uint64_t blk = recs + uint64_t(first - base) * 136;
            if (!readable(blk, size_t(n) * 136)) break;
            for (uint32_t t = 0; t < n; ++t)
                if (*reinterpret_cast<uint64_t*>(blk + uint64_t(t) * 136 + 0x10) == typeHash) {
                    cProg = prog, cHash = typeHash, cTok = first + t;
                    return cTok;
                }
        }
    }
    return 0;
}

// ---- a program lent for one create call (0.13.1) ---------------------------------------------------------------------
// The create natives take a task type token of the *calling* script program: the game asks the current script thread
// (TLS block + 0x1478) for its program (its vtable's fn[4]) and looks the token up there. ViceHook runs plugins in the
// script thread that calls PLAYER_PED_ID on most frames. In a report from chapter 3 that was the only thread calling it,
// and its program imports no module that has the vehicle, ped or item create types: every vehicle and model change
// failed ("this script program has no vehicle task type"), ViceHook's own spawnVehicle the same.
// So, when the program has no token for a type, a program it imports (or the shared runtime program, which nearly every
// program imports) that has one is lent for the call: the thread's field fn[4] answers from is set to it, fn[4] is asked
// again to make sure it now answers with the lender, the create native is called, and the field is set back at once.
// All of it on this thread, inside the script's own native call: nothing else runs that script meanwhile. The thread
// (who owns what's made) stays the same. settings.ini spawn_borrow=1 lends for every create (to try it on any save).
constexpr uint32_t kLibName = 0x08D17348u;  // the shared runtime program (ViceHook's flow.cpp)
constexpr uint64_t kLibBases[] = {0x550000000ull, 0x548000000ull};  // where it and the type module have been seen

bool looksLikeProgram(uint64_t p) {
    if (!readable(p, 0x150)) return false;
    const uint32_t n = rd32(p + 0x144);
    return n > 0 && n <= 512 && readable(rd64(p + 0x148), 24);
}
// A program that has a token for `hash`: one `prog` imports (and the ones those import), then the shared runtime.
uint64_t lenderFor(uint64_t prog, uint64_t hash) {
    struct K { uint64_t prog, hash, lender; };
    static std::vector<K> known;
    for (const K& k : known)
        if (k.prog == prog && k.hash == hash) return k.lender;
    uint64_t found = 0;
    std::vector<uint64_t> seen{prog}, queue{prog};
    for (size_t qi = 0; qi < queue.size() && qi < 64 && !found; ++qi) {
        const uint64_t at = queue[qi];
        const uint64_t tab = rd64(at + 0x148);
        const uint32_t n = std::min<uint32_t>(rd32(at + 0x144), 512);
        for (uint32_t i = 0; i < n && !found; ++i) {
            const uint64_t e = tab + i * 24ull;
            if (!readable(e, 24)) break;
            const uint64_t imp = rd64(e);
            if (!imp || std::find(seen.begin(), seen.end(), imp) != seen.end() || !looksLikeProgram(imp)) continue;
            seen.push_back(imp);
            if (tokenFor(imp, hash)) found = imp;
            else queue.push_back(imp);
        }
    }
    for (uint64_t b : kLibBases)
        if (!found && b != prog && looksLikeProgram(b) && tokenFor(b, hash)) found = b;
    if (known.size() > 64) known.clear();
    known.push_back({prog, hash, found});
    return found;
}
// Where fn[4] reads the program from, once found: a field of the script thread (`second` < 0) or, one level down, of
// the block a thread field points at (in game it isn't the thread itself: the program changes with the function the
// script is running, so it's the VM's current frame, thread +0x48, which holds {function, program}).
struct LendPath { int first = -1, second = -1; };
LendPath g_lendPath;
bool g_borrowAlways = false, g_borrowRead = false;
// The program lent while it lives; set back when it goes (one create call).
struct Lend {
    uint64_t at = 0, was = 0;
    bool begin(uint64_t lender, std::string* why) {
        const uint64_t ctx = blockAt(g_slot) ? rd64(blockAt(g_slot) + 0x1478) : 0;
        const uint64_t vt = ctx && readable(ctx, 8) ? rd64(ctx) : 0;
        const uint64_t f4 = vt && inImage(vt) ? rd64(vt + 0x20) : 0;
        if (!f4 || !inImage(f4)) { *why = "the script thread can't be read"; return false; }
        auto ask = [&] { return reinterpret_cast<uint64_t (*)(uint64_t)>(f4)(ctx); };
        const uint64_t own = ask();
        if (!own) { *why = "the script thread has no program now"; return false; }
        // Only a field holding the program now is tried, and set back unless the game then answers with the lender.
        auto tryAt = [&](uint64_t a) {
            if (!readable(a, 8) || rd64(a) != own) return false;
            *reinterpret_cast<uint64_t*>(a) = lender;
            if (ask() == lender) {
                at = a;
                was = own;
                return true;
            }
            *reinterpret_cast<uint64_t*>(a) = own;
            return false;
        };
        // The block a thread field points at, if it may hold the frame: readable, not the game image, not a program
        // (a program is shared by every script running it: never written), not the thread itself.
        auto block = [&](int off) -> uint64_t {
            const uint64_t p = rd64(ctx + uint64_t(off));
            if (!p || p == ctx || p == own || inImage(p) || !readable(p, 0x100) || looksLikeProgram(p)) return 0;
            return p;
        };
        auto via = [&](const LendPath& lp) {
            if (lp.first < 0) return false;
            if (lp.second < 0) return tryAt(ctx + uint64_t(lp.first));
            const uint64_t p = block(lp.first);
            return p && tryAt(p + uint64_t(lp.second));
        };
        if (via(g_lendPath)) return true;
        auto found = [&](int f, int s2) {
            if (g_lendPath.first != f || g_lendPath.second != s2) {
                if (s2 < 0) util::log("spawn: the script thread keeps its program at +0x%X", f);
                else util::log("spawn: the script thread's program is at [thread +0x%X] +0x%X", f, s2);
            }
            g_lendPath = {f, s2};
            return true;
        };
        // The frame first (thread +0x48, ViceHook's flow.cpp), then the other thread fields, then the thread itself.
        std::vector<int> firsts{0x48};
        for (int off = 8; off < 0x100; off += 8)
            if (off != 0x48) firsts.push_back(off);
        for (int f : firsts) {
            const uint64_t p = block(f);
            if (!p) continue;
            for (int s2 = 0; s2 < 0x100; s2 += 8)
                if (tryAt(p + uint64_t(s2))) return found(f, s2);
        }
        for (int off = 8; off < 0x400; off += 8)
            if (tryAt(ctx + uint64_t(off))) return found(off, -1);
        // Not found: what's needed to find it is logged once (the routine's first bytes and the thread's fields).
        static bool dumped = false;
        if (!dumped) {
            dumped = true;
            std::string code, fields;
            for (int i = 0; i < 48; ++i) code += util::fmt("%02X", readable(f4 + uint64_t(i), 1) ? *reinterpret_cast<const uint8_t*>(f4 + uint64_t(i)) : 0);
            for (int off = 0x08; off < 0xA0; off += 8) fields += util::fmt(" +%02X=%llX", off, (unsigned long long)rd64(ctx + uint64_t(off)));
            util::log("spawn: lending: fn[4] at game+0x%llX (%s), program %llX, thread%s", (unsigned long long)(f4 - g_imgLo), code.c_str(),
                      (unsigned long long)own, fields.c_str());
        }
        *why = "the script thread's program couldn't be lent";
        return false;
    }
    ~Lend() {
        if (at) *reinterpret_cast<uint64_t*>(at) = was;
    }
};
// The token for `hash`, and the program to lend for the call (0: the program's own).
bool tokenOrLender(uint64_t& prog, uint64_t hash, const char* what, uint32_t* token, uint64_t* lender, std::string* why) {
    if (!g_borrowRead) {
        g_borrowRead = true;
        util::Ini ini;
        ini.load(util::dataDir() + L"settings.ini");
        g_borrowAlways = ini.geti("spawn_borrow", 0) != 0;
        if (g_borrowAlways) util::log("spawn: spawn_borrow=1: every create lends another program (a test)");
    }
    *lender = 0;
    *token = g_borrowAlways ? 0 : tokenFor(prog, hash);
    // The program is the one of the function the script is running when it calls PLAYER_PED_ID: a few frames on, it
    // may be in another that has the type (nothing changed for anyone whose program has it).
    for (int f = 0; f < 5 && !*token && !g_borrowAlways; ++f) {
        WAIT(0);
        if (const uint64_t p = currentProgram()) {
            prog = p;
            *token = tokenFor(prog, hash);
        }
    }
    if (*token) return true;
    const uint64_t l = lenderFor(prog, hash);
    *token = l ? tokenFor(l, hash) : 0;
    static std::vector<std::pair<uint64_t, uint64_t>> said;
    if (std::find(said.begin(), said.end(), std::make_pair(prog, hash)) == said.end()) {
        said.emplace_back(prog, hash);
        util::log("spawn: this script program (%08X) has no %s task type%s; %s", rd32(prog + 0x10), what, g_borrowAlways ? " asked for (spawn_borrow)" : "",
                  *token ? util::fmt("program %08X lends its (token %u) for the create", rd32(l + 0x10), *token).c_str()
                         : "no program it imports has one either");
    }
    if (!*token) {
        *why = util::fmt("this script program has no %s task type, and none it imports has", what);
        return false;
    }
    *lender = l;
    return true;
}

bool g_timedOut = false;  // the last create was given up on while the game still had it

// Creates given up on (0.13.1): still pinned (releasing a running task corrupted the heap in ViceHook's tests), watched
// every frame (tickLate) and, once the game finishes one, what it made is deleted: Kerosene said it couldn't spawn it,
// and nothing else knows of it.
struct Late {
    uint64_t holder[4] = {};
    double since = 0;
    std::string what;
};
std::vector<Late> g_late;

// Where a strong handle's object is now (the GC moves objects): heap context [block + 0x1470],
// slots at +0x1610, stride at +0x161C, each slot `object | 1 << 56`.
uint64_t resolveStrong(uint32_t handle) {
    uint64_t blk = blockAt(g_slot);
    uint64_t heap = blk ? rd64(blk + 0x1470) : 0;
    if (!heap) return 0;
    uint64_t slots = rd64(heap + 0x1610);
    uint32_t stride = rd32(heap + 0x161C);
    if (!slots || !stride) return 0;
    return rd64(slots + uint64_t((handle >> 4) & 0xFFFFFF) * stride) & 0x00FFFFFFFFFFFFFFull;
}

bool finish(uint64_t task, Entity* out, const char* what, std::string* why) {
    *out = Entity{};
    if (!readable(task, 0x40)) { *why = "the create native returned no task"; return false; }
    uint64_t holder[4] = {};
    reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kPinRva)(holder, reinterpret_cast<void*>(task));
    uint32_t handle = uint32_t(holder[0]);
    if (!handle) { *why = "couldn't hold the task (pin gave no handle)"; return false; }
    const double deadline = util::now() + kMaxWaitS;
    for (int frame = 0; frame < kMaxFrames || util::now() < deadline; ++frame) {
        uint64_t at = resolveStrong(handle);
        if (at && readable(at, 0x40)) {
            const uint64_t* q = reinterpret_cast<const uint64_t*>(at);
            if (((q[2] >> 16) & 0xFF) == 5) {
                uint64_t err = q[4], a = q[5], b = q[6];
                reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kUnpinRva)(holder, nullptr);  // only once done
                if (err) { *why = "the game refused it"; return false; }
                out->a = a;
                out->b = b;
                if (!out->valid()) { *why = "the task finished with no entity"; return false; }
                return true;
            }
        }
        WAIT(0);
    }
    // A running task must not be released (that corrupted the heap in ViceHook's tests): leave it pinned, and watch it
    // so what it makes when it finishes is taken away again (tickLate).
    *why = util::fmt("the game hadn't made it after %.0f s", kMaxWaitS);
    g_timedOut = true;
    Late l;
    memcpy(l.holder, holder, sizeof(holder));
    l.since = util::now();
    l.what = what;
    g_late.push_back(l);
    util::log("spawn: %s still being made by the game after %.0f s: not asked for again, and what it makes is removed "
              "when it lands (%zu waiting)", what, kMaxWaitS, g_late.size());
    return false;
}

bool ready(std::string* why) {
    if (getGameVersion() != kBuild) { *why = "only build 1.0.2.1 is known"; return false; }
    if (!imageRange()) { *why = "game image not found"; return false; }
    return true;
}
}  // namespace

bool vehicle(uint64_t key, Vector3 pos, float heading, Vehicle* out, std::string* why) {
    std::string w;
    g_timedOut = false;
    if (!why) why = &w;
    if (!ready(why)) return false;
    uint64_t prog = currentProgram();
    if (!prog) { *why = "no script program found on any TLS slot"; return false; }
    uint32_t token = 0;
    uint64_t lender = 0;
    if (!tokenOrLender(prog, kVehicleTask, "vehicle", &token, &lender, why)) return false;
    // ViceHook's block (spawn.cpp): model +0x00, -1 at +0x1C, position +0x20, heading +0x30, flags 0x10100 +0x38,
    // -1.0f at +0x54, then the cancel token (0) and the type token.
    // (+0x08 is the game's per-model field: 0 works; a mod kit hash there never finishes, tested 2026-12-06. +0x1C
    // doesn't pick a version either: versions are presets, applied after creation, vehpresets.cpp.)
    uint64_t cells[14] = {key, 0, 0, 0xFFFFFFFF00000000ull};
    memcpy(&cells[4], &pos, 12);
    memcpy(&cells[6], &heading, 4);
    cells[7] = 0x10100;
    cells[10] = 0xBF80000000000000ull;
    cells[13] = token;
    uint64_t task = 0;
    {
        Lend lend;
        if (lender && !lend.begin(lender, why)) return false;
        nativeInit(kCreateVehicle);
        for (uint64_t c : cells) nativePush64(c);
        task = nativeCall()[0];
    }  // the program set back
    return finish(task, out, "vehicle", why);
}

bool ped(uint64_t key, Vector3 pos, float heading, Ped* out, std::string* why) {
    std::string w;
    g_timedOut = false;
    if (!why) why = &w;
    if (!ready(why)) return false;
    uint64_t prog = currentProgram();
    if (!prog) { *why = "no script program found on any TLS slot"; return false; }
    uint32_t token = 0;
    uint64_t lender = 0;
    if (!tokenOrLender(prog, kPedTask, "ped", &token, &lender, why)) return false;
    // The game's own calls: model, position, heading, true, false, true, (unread), per-call u64 (0 works),
    // -15793149, true, two cells {0, managed object} (0, 0 work), type token.
    uint64_t cells[14] = {key, 0, 0, 0, 1, 0, 1, 0, 0, static_cast<uint32_t>(-15793149), 1, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    memcpy(&cells[3], &heading, 4);
    uint64_t task = 0;
    {
        Lend lend;
        if (lender && !lend.begin(lender, why)) return false;
        nativeInit(kCreatePed);
        for (uint64_t c : cells) nativePush64(c);
        task = nativeCall()[0];
    }
    return finish(task, out, "ped", why);
}

// An object (a prop): ViceHook's call (spawn.cpp spawnObject), through the slot found here. The game's own calls: model,
// position, false, true, (unread), false, false, 0, the cancel token, the type token.
bool object(uint64_t key, Vector3 pos, Object* out, std::string* why, bool dynamic) {
    std::string w;
    g_timedOut = false;
    if (!why) why = &w;
    if (!ready(why)) return false;
    uint64_t prog = currentProgram();
    if (!prog) { *why = "no script program found on any TLS slot"; return false; }
    uint32_t token = 0;
    uint64_t lender = 0;
    if (!tokenOrLender(prog, kObjectTask, "object", &token, &lender, why)) return false;
    uint64_t cells[11] = {key, 0, 0, 0, 1, 0, 0, 0, 0, 0, token};
    memcpy(&cells[1], &pos, 16);
    // 0.14.1: cell 6 sits where GTA V's CREATE_OBJECT has "dynamic" (network, script host, dynamic). The game's own
    // calls pass false, and every prop made that way stayed static (no physics) in game whatever was done after:
    // Spooner's props hung in the air when let go (ViceHook.log: frozen 0, static 1 after waking them twice).
    cells[6] = dynamic ? 1 : 0;
    uint64_t task = 0;
    {
        Lend lend;
        if (lender && !lend.begin(lender, why)) return false;
        nativeInit(kCreateObject);
        for (uint64_t c : cells) nativePush64(c);
        task = nativeCall()[0];
    }
    return finish(task, out, "object", why);
}

// Give an inventory item (weapons are items for the story characters, whose inventory is persistent):
// VI_GIVE_ITEM_TO_PED_ASYNC (ped, 48-byte item block, cancel token, type token) -> task. The block is the one the
// scripts fill (ScriptHook VI's notes): +0x10 item hash, +0x18 count | -1 << 32, +0x24 reason "DEFAULT", +0x28 1.
bool giveItemRaw(const Ped& p, uint32_t item, uint64_t c3, uint64_t c4, uint64_t c5, std::string* why);
bool giveItem(const Ped& p, uint32_t item, int count, std::string* why) {
    return giveItemRaw(p, item, uint64_t(uint32_t(count)) | (0xFFFFFFFFull << 32), 0xE4DF46D5ull << 32, 1, why);
}
bool giveItemRaw(const Ped& p, uint32_t item, uint64_t c3, uint64_t c4, uint64_t c5, std::string* why) {
    const uint64_t none[2] = {0, 0};
    return giveItemRawTo(p, none, item, c3, c4, c5, why);
}
// The block's first 16 bytes (0.13.0): an inventory item's GUID, tried as where the item goes (a weapon part onto its
// gun, research/weapons/CATALOG.md); zeros for the character, as every give before.
bool giveItemRawTo(const Ped& p, const uint64_t parent[2], uint32_t item, uint64_t c3, uint64_t c4, uint64_t c5, std::string* why) {
    std::string w;
    if (!why) why = &w;
    if (!ready(why)) return false;
    uint64_t prog = currentProgram();
    if (!prog) { *why = "no script program found on any TLS slot"; return false; }
    uint32_t token = 0;
    uint64_t lender = 0;
    if (!tokenOrLender(prog, kVehicleTask, "item (its report)", &token, &lender, why)) return false;
    uint64_t b[6] = {parent[0], parent[1], item, c3, c4, c5};
    nativeInit(0xF6B90B9A3B4F8493ull);
    nativePush64(p.a);
    nativePush64(p.b);
    for (uint64_t c : b) nativePush64(c);
    nativePush64(0);
    nativePush64(token);
    uint64_t task = 0;
    {
        Lend lend;
        if (lender && !lend.begin(lender, why)) return false;
        task = nativeCall()[0];
    }
    if (!readable(task, 0x40)) { *why = "no task came back"; return false; }
    uint64_t holder[4] = {};
    reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kPinRva)(holder, reinterpret_cast<void*>(task));
    if (!uint32_t(holder[0])) return true;
    for (int frame = 0; frame < kGiveFrames; ++frame) {
        uint64_t at = resolveStrong(uint32_t(holder[0]));
        uint32_t st = at && readable(at, 0x40) ? uint32_t((reinterpret_cast<const uint64_t*>(at)[2] >> 16) & 0xFF) : 0;
        if (frame < 2) util::log("give item %08X: frame %d status %u", item, frame, st);
        if (st >= 5) {
            reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kUnpinRva)(holder, nullptr);
            if (st != 5) *why = util::fmt("status %u", st);
            return st == 5;
        }
        WAIT(0);
    }
    *why = "still running";
    return true;
}

// 0.13.0: a quantity of an item (cards, documents, consumables, tools, treasures, weapon parts). The block, as the
// game's request builder reads it (0x192DA80, read in game_scarlett_master.exe 1.0.2.1): +0x10 item, +0x14 a bundle id
// (0: none), +0x18 the quantity mode (0 the item's default quantity times +0x1C, 1 exactly +0x1C, 2 a fill, 3 and 4
// infinite ammo and clip: weapons), +0x1C the quantity, +0x24 the reason, +0x28 the landing (0 add, 1 swap, 2 store),
// +0x2C kept on the request. giveItem's "count | -1 << 32" is mode `count` with a quantity of -1: one-of-a-kind items
// (weapons, clothing) don't mind, but anything counted got -1 of itself, which adds nothing (status 5 all the same).
bool giveQuantity(const Ped& p, const uint64_t parent[2], uint32_t item, int quantity, uint64_t landing, std::string* why) {
    const uint64_t modeAndQuantity = 1ull | (uint64_t(uint32_t(std::max(1, quantity))) << 32);
    return giveItemRawTo(p, parent, item, modeAndQuantity, 0xE4DF46D5ull << 32, landing, why);
}

int slot() { return g_slot; }

bool lastTimedOut() { return g_timedOut; }
size_t pendingLate() { return g_late.size(); }

// Every frame, script thread (0.13.1): the creates given up on. One the game has finished is let go of, and what it
// made deleted; one still running after kLateWatchS stays pinned and is no longer watched.
void tickLate(double now) {
    if (g_late.empty() || !g_imgLo) return;
    for (size_t i = 0; i < g_late.size();) {
        Late& l = g_late[i];
        const uint64_t at = resolveStrong(uint32_t(l.holder[0]));
        bool drop = now - l.since > kLateWatchS;
        if (at && readable(at, 0x40)) {
            const uint64_t* q = reinterpret_cast<const uint64_t*>(at);
            if (((q[2] >> 16) & 0xFF) == 5) {
                const uint64_t err = q[4];
                Entity e;
                e.a = q[5];
                e.b = q[6];
                reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kUnpinRva)(l.holder, nullptr);
                const bool made = !err && e.valid() && game::exists(e);
                const bool gone = made && game::deleteEntity(e);
                util::log("spawn: the %s given up on %.0f s ago was made after all: %s", l.what.c_str(), now - l.since,
                          !made ? "nothing to remove" : gone ? "removed" : "couldn't be removed");
                drop = true;
            }
        }
        if (drop) g_late.erase(g_late.begin() + long(i));
        else ++i;
    }
}

// Diagnostics (0.13.1): whether the script Kerosene runs in can create vehicles, peds and objects now: by its own task
// types, by a program it imports (lent for the call), or not at all.
std::string status() {
    std::string why;
    if (!ready(&why)) return why;
    const uint64_t prog = currentProgram();
    if (!prog) return i18n::tr("ViceHook's own calls (no script program found)");
    std::string out;
    const std::pair<uint64_t, const char*> kinds[] = {{kVehicleTask, "vehicles"}, {kPedTask, "peds"}, {kObjectTask, "objects"}};
    for (const auto& k : kinds) {
        const char* how = tokenFor(prog, k.first) ? "yes" : lenderFor(prog, k.first) ? "lent" : "NO";
        out += util::fmt("%s%s %s", out.empty() ? "" : ", ", i18n::tr(k.second).c_str(), i18n::tr(how).c_str());
    }
    return out;
}

// ---- GD Garage: os numeros da oficina ---------------------------------------------------------------------------------
// As barras da oficina do jogo saem deste native: (veiculo, terra 0/1, comparacao 0/1, 0, cancelar, tipo da tarefa) -> tarefa com
// { nota, velocidade, manuseio, aceleracao, ?, resistencia }. Quem chama no jogo e o programa compartilhado (kLibName), com o tipo 30835
// da versao 1.0.2.1; por isso o programa emprestado aqui e sempre ele. Nao espera: statsPoll() e chamado uma vez por quadro.
constexpr uint64_t kStats = 0xD4FDD90280068F62ull; constexpr uint32_t kStatsToken = 30835;
struct StatsAsk { uint64_t holder[4] = {}; bool on = false; }; static StatsAsk g_ask[2];
// o programa compartilhado muda de endereco a cada vez que o jogo abre: e achado pelos programas que o atual importa
static uint64_t sharedProgram(uint64_t prog) {
    static uint64_t known = 0; if (known && looksLikeProgram(known) && rd32(known + 0x10) == kLibName) return known; known = 0; std::vector<uint64_t> q{prog};
    for (uint64_t b : kLibBases) q.push_back(b);
    for (size_t i = 0; i < q.size() && i < 256; ++i) {
        const uint64_t at = q[i]; if (!looksLikeProgram(at)) continue; if (rd32(at + 0x10) == kLibName) { known = at; util::log("barras: programa compartilhado em %llX (%zu vistos)", (unsigned long long)at, i + 1); return at; }
        const uint64_t tab = rd64(at + 0x148); const uint32_t n = std::min<uint32_t>(rd32(at + 0x144), 512); for (uint32_t k = 0; k < n; ++k) { const uint64_t imp = rd64(tab + k * 24ull); if (imp && std::find(q.begin(), q.end(), imp) == q.end()) q.push_back(imp); }
    }
    return 0;
}
bool statsAsk(const Vehicle& v, std::string* why) {
    if (g_ask[0].on || g_ask[1].on) { *why = "busy"; return false; } if (!ready(why)) return false; const uint64_t prog = currentProgram(); if (!prog) { *why = "no script program"; return false; }
    const uint64_t lib = sharedProgram(prog); if (!lib) { *why = util::fmt("the shared program wasn't found from %08X", rd32(prog + 0x10)); return false; }
    if (const uint32_t t = tokenFor(lib, kVehicleTask); t != 32118) { *why = util::fmt("the type table is another one (vehicles are %u, not 32118)", t); return false; }  // confere que a tabela de tipos e a que foi lida
    for (int dirt = 0; dirt < 2; ++dirt) {
        uint64_t cells[7] = {}, task = 0; memcpy(cells, &v, 16); cells[2] = uint64_t(dirt); cells[6] = kStatsToken;
        { Lend lend; if (prog != lib && !lend.begin(lib, why)) return false; nativeInit(kStats); for (uint64_t c : cells) nativePush64(c); task = nativeCall()[0]; }
        if (!readable(task, 0x40)) { *why = "no task came back"; return false; }
        StatsAsk& a = g_ask[dirt]; a = StatsAsk{}; reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kPinRva)(a.holder, reinterpret_cast<void*>(task)); if (!uint32_t(a.holder[0])) { *why = "couldn't hold the task"; return false; } a.on = true;
    }
    return true;
}
int statsPoll(float out[2][6]) {  // 1: pronto, 0: ainda nao, -1: o jogo recusou
    int left = 0; static float got[2][6]; static bool bad = false;
    for (int i = 0; i < 2; ++i) {
        StatsAsk& a = g_ask[i]; if (!a.on) continue; const uint64_t at = resolveStrong(uint32_t(a.holder[0])); if (!at || !readable(at, 0x40)) { ++left; continue; }
        const uint64_t* q = reinterpret_cast<const uint64_t*>(at); if (((q[2] >> 16) & 0xFF) != 5) { ++left; continue; }
        if (q[4] || !readable(q[5], 0x28)) bad = true; else memcpy(got[i], reinterpret_cast<const void*>(q[5] + 0x10), 24);  // q[5]: o objeto do script; os numeros vem depois do cabecalho dele
        reinterpret_cast<void (*)(void*, void*)>(g_imgLo + kUnpinRva)(a.holder, nullptr); a.on = false;  // so depois de pronta
    }
    if (left) return 0; const bool b = bad; bad = false; memcpy(out, got, sizeof got); return b ? -1 : 1;
}
// ---- GD Garage: a oficina do proprio jogo aceita o carro e mostra as pecas de todas as oficinas --------------------------
// Tudo aqui e so da versao 1.0.2.1, e so vale se os bytes forem os esperados. Fica ligado apenas enquanto o Tunar esta aberto.
// 1) O script das oficinas (kShopProg) tem uma funcao que diz se o carro pode entrar (codigo +0x61E0F). Depois das conferencias de sempre
//    (procurado, motorista, carro valido) ela passa a responder "sim": tipo do carro, reboque e rastreador deixam de recusar.
// 2) A tela da oficina pede ao jogo as pecas de cada encaixe junto com o numero daquela oficina. O gancho soma os numeros das outras.
//    So para quem tem a Ultimate Edition, pela resposta do proprio jogo: 0 (Donks: o script so mostra com esse desbloqueio), 40 (pinturas a mao,
//    quase certo que da edicao) e 41 (sem prova de que e comum). 38 e 42 (missao) ficam sempre fora.
constexpr uint32_t kShopProg = 0xE47A9882u; constexpr uint64_t kShopGate = 0x180 + 0x61ED5, kShopParts = 0x4A84430, kShopPath = 0x4A85570;
static const uint8_t kGateWas[] = {0x7A, 0x08, 0x38, 0xC1, 0x3D, 0xF1, 0x40, 0x0F, 0xD5, 0xC4}, kGateYes[] = {0x1A, 0x90, 0x8D, 0xE6};  // "empilha 1; volta com valor". 50 62 e a volta sem valor: derruba o jogo (27/12/2026)
static const uint8_t kPartsWas[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x3D, 0x48, 0x8D, 0x3D, 0x9A, 0x00, 0x05, 0x06};
static const uint8_t kPathWas[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x3E, 0x48, 0x8D, 0x3D, 0x5A, 0xEF, 0x04, 0x06};
struct NativeCtx { uint64_t* args; uint64_t* ret; int32_t count; };
using Handler = void (*)(NativeCtx*);
static Handler g_partsWas = nullptr, g_pathWas = nullptr; static int g_partsHook = 0, g_pathHook = 0; static volatile LONG g_menuSeen = 0, g_pathSeen = 0, g_shopAll = 0, g_uiProg = 0; static uint64_t g_gate = 0;
static void partsAll(NativeCtx* c) {  // (veiculo, encaixe, numeros da oficina, lista que volta). A lista do script: quantos em +8, passo em +0x10, dados em +0x28
    if (!g_shopAll || !c || c->count < 0 || !readable(c->args[3], 0x2C)) return g_partsWas(c);
    InterlockedIncrement(&g_menuSeen); if (g_menuSeen == 1) { const uint64_t p = currentProgram(); if (p) InterlockedExchange(&g_uiProg, LONG(rd32(p + 0x10))); } const uint64_t was = c->args[3]; const uint32_t n = *reinterpret_cast<uint32_t*>(was + 8), step = *reinterpret_cast<uint32_t*>(was + 0x10); if (!n || n > 16 || step != 4 || !readable(was + 0x28, n * 4ull)) return g_partsWas(c);
    static const int32_t kAll[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 0, 40, 41}; const int32_t* in = reinterpret_cast<const int32_t*>(was + 0x28); if (in[0] == 0 || in[0] >= 38) return g_partsWas(c);
    alignas(16) struct { uint64_t head; uint32_t n, a; uint32_t step, b; uint64_t gap[2]; int32_t v[40]; } all = {}; static_assert(offsetof(decltype(all), v) == 0x28, "a lista do script mudou"); memcpy(&all, reinterpret_cast<const void*>(was), 0x28); uint32_t k = 0;
    for (uint32_t i = 0; i < n; ++i) all.v[k++] = in[i]; for (int32_t t : kAll) if ((g_shopAll == 2 || (t != 0 && t < 38)) && std::find(all.v, all.v + k, t) == all.v + k) all.v[k++] = t;
    all.n = k; if (g_menuSeen == 1) util::log("oficina do jogo: numeros da oficina: %d de %u, somados: %u", in[0], n, k); c->args[3] = reinterpret_cast<uint64_t>(&all); g_partsWas(c); c->args[3] = was;
}
static void pathSeen(NativeCtx* c) { InterlockedIncrement(&g_pathSeen); g_pathWas(c); }  // so a oficina (ao receber um carro) pergunta por este caminho gravado
// 3) Pela oficina do menu tudo sai de graca e nada fica preso por progresso (corridas, missoes). O preco e as travas vem do banco de itens do jogo:
//    o gancho zera o dinheiro na resposta e responde "liberado". Vale so para o script da oficina e so enquanto o Tunar esta aberto: nada fica gravado como liberado.
//    O que e pago (Ultimate Edition, bonus de pre-venda) passa direto, com a resposta do jogo: kPaidLocks, as pecas marcadas U e tudo que o jogo diz ser oculto.
constexpr uint32_t kCash = 0x7C407083u; static const uint32_t kPaidLocks[] = {0xB8B5876Au, 0xD0107523u, 0x8AFA2756u, 0x688D55F4u, 0x35FBEA7Bu};  // Ultimate (2), o outro pacote (2) e o modo de jogo que o script pergunta junto
struct Hooked { uint32_t rva; uint8_t was[22]; void* to; void** old; int id; };
static Handler g_costWas = nullptr, g_cost2Was = nullptr, g_costsWas = nullptr, g_openWas = nullptr, g_stockWas = nullptr;
static SRWLOCK g_freeLock = SRWLOCK_INIT; static std::vector<uint32_t> g_locks, g_paidItems, g_denied, g_opened; static std::vector<std::pair<uint64_t, int32_t>> g_priceWas;
static volatile LONG g_free = 0, g_zeroed = 0, g_sharedPrice = -1;
static bool in(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }
static bool paidLock(uint32_t h) { return std::find(std::begin(kPaidLocks), std::end(kPaidLocks), h) != std::end(kPaidLocks); }
static bool fromShop() { const uint64_t p = currentProgram(); const uint32_t id = p ? rd32(p + 0x10) : 0; return id && (id == kShopProg || id == uint32_t(g_uiProg)); }
static bool askGame(uint32_t rva, uint32_t hash) { uint64_t a[2] = {hash, 0}, r[2] = {}; NativeCtx c{a, r, 2}; reinterpret_cast<Handler>(g_imgLo + rva)(&c); return (r[0] & 0xFF) != 0; }
static bool list(uint64_t p, uint32_t least, uint32_t* n, uint32_t* step) { if (!p || !readable(p, 0x28)) return false; *n = rd32(p + 8); *step = rd32(p + 0x10); return *n && *n <= 64 && *step >= least && *step <= 64 && readable(p + 0x28, uint64_t(*n) * *step); }
// um custo do banco: +0x10 lista de {moeda, quanto}, +0x18 lista de travas
static bool ownedLock(uint32_t h) { uint64_t a[2] = {h, 0}, r[2] = {}; NativeCtx c{a, r, 2}; g_openWas(&c); return (r[0] & 0xFF) != 0; }  // a resposta do jogo, sem o gancho
static void freeCost(uint32_t item, uint64_t cost) {
    uint32_t n = 0, step = 0; const uint64_t locks = rd64(cost + 0x18), money = rd64(cost + 0x10); bool closed = false; if (list(locks, 4, &n, &step)) for (uint32_t i = 0; i < n; ++i) { const uint32_t h = rd32(locks + 0x28 + uint64_t(i) * step); closed = closed || (paidLock(h) && !ownedLock(h)); }
    AcquireSRWLockExclusive(&g_freeLock);
    if (list(locks, 4, &n, &step)) { if (closed) { if (!in(g_paidItems, item)) g_paidItems.push_back(item); } else for (uint32_t i = 0; i < n; ++i) { const uint32_t h = rd32(locks + 0x28 + uint64_t(i) * step); if (h && !in(g_locks, h)) g_locks.push_back(h); } }
    if (list(money, 8, &n, &step)) for (uint32_t i = 0; i < n; ++i) { const uint64_t at = money + 0x28 + uint64_t(i) * step; int32_t v = 0; if (rd32(at) != kCash || !memRead(reinterpret_cast<void*>(at + 4), &v, 4) || v <= 0) continue; if (g_sharedPrice) g_priceWas.push_back({at + 4, v}); *reinterpret_cast<int32_t*>(at + 4) = 0; InterlockedIncrement(&g_zeroed); }
    ReleaseSRWLockExclusive(&g_freeLock);
}
static void costOne(NativeCtx* c, Handler was) {  // (item, qual, &custo, ...)
    was(c); if (!g_free || !c || c->count < 0 || !(c->ret[0] & 0xFF) || !fromShop()) return; const uint64_t out = c->args[2]; if (!readable(out, 32)) return;
    if (g_sharedPrice < 0 && rd64(out + 0x10)) {  // a lista e nova a cada pergunta, ou e a do proprio banco? Se for a do banco, os precos voltam em shopClose
        alignas(16) uint64_t tmp[4] = {}, r[2] = {}, a[8] = {}; memcpy(a, c->args, size_t(std::clamp(c->count, 3, 6)) * 8); a[2] = reinterpret_cast<uint64_t>(tmp); NativeCtx t{a, r, c->count}; was(&t); if (tmp[2]) { g_sharedPrice = tmp[2] == rd64(out + 0x10); util::log("oficina do jogo: lista de precos %s", g_sharedPrice ? "do banco (volta ao fechar)" : "nova a cada pergunta"); }
    }
    freeCost(uint32_t(c->args[0]), out);
}
static void costA(NativeCtx* c) { costOne(c, g_costWas); }
static void costB(NativeCtx* c) { costOne(c, g_cost2Was); }
static void costAll(NativeCtx* c) {  // (item, &lista de custos)
    g_costsWas(c); if (!g_free || !c || c->count < 0 || !(c->ret[0] & 0xFF) || !fromShop() || !readable(c->args[1], 8)) return;
    const uint64_t l = rd64(c->args[1]); uint32_t n = 0, step = 0; if (list(l, 32, &n, &step) && step == 32) for (uint32_t i = 0; i < n; ++i) freeCost(uint32_t(c->args[0]), l + 0x28 + uint64_t(i) * 32);
}
constexpr uint32_t kIsItem = 0x3E8E030, kIsVisible = 0x44CB930;
static void openIt(NativeCtx* c, Handler was) {  // (o que, ...)
    was(c); if (!g_free || !c || c->count < 0 || (c->ret[0] & 0xFF)) return; const uint32_t h = uint32_t(c->args[0]); if (!h || paidLock(h) || !fromShop()) return;
    AcquireSRWLockShared(&g_freeLock); const bool paid = in(g_paidItems, h), lock = in(g_locks, h); ReleaseSRWLockShared(&g_freeLock);
    const bool yes = !paid && (lock || (askGame(kIsItem, h) && askGame(kIsVisible, h))); if (yes) c->ret[0] = 1;
    AcquireSRWLockExclusive(&g_freeLock); auto& l = yes ? g_opened : g_denied; if (l.size() < 4096 && !in(l, h)) l.push_back(h); ReleaseSRWLockExclusive(&g_freeLock);
}
// A tela da oficina roda na biblioteca comum dos scripts (08D17348): por isso fromShop aceita as duas.
static void openAll(NativeCtx* c) { openIt(c, g_openWas); }    // UNLOCK_IS_UNLOCKED
static void stockAll(NativeCtx* c) { openIt(c, g_stockWas); }  // 0xF79734D90E203BC7, "tem para vender": se nao, a loja diz "Esgotado no momento" (Marshall, 27/12/2026)
// O preco zerado so muda a tela. Quem compra e o jogo por dentro: toda compra (peca avulsa ou em lote) confere o "liberado" em 2EC3CA0 e cobra em 2ED29C0,
// lendo o preco de novo do banco. Os dois ganchos ficam nesses dois pontos (visto em 27/12/2026: tela "GRATIS" e o dinheiro indo embora).
using Charge = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);  // (?, item, ?, &custo, quantos, &carteira, pedido, ?, ?)
using Allowed = uint64_t (*)(uint64_t, uint64_t, uint64_t);  // (trava ou item, &tipo, pedido)
static Charge g_chargeWas = nullptr; static Allowed g_allowedWas = nullptr; static Handler g_checkWas = nullptr; static volatile LONG g_gifts = 0, g_passed = 0, g_kept = 0, g_refused = 0;
static uint64_t chargeNone(uint64_t a, uint64_t item, uint64_t b, uint64_t cost, uint64_t n, uint64_t from, uint64_t ask, uint64_t c, uint64_t d) {
    if (!g_free || !readable(cost, 0x30)) return g_chargeWas(a, item, b, cost, n, from, ask, c, d); AcquireSRWLockShared(&g_freeLock); const bool paid = in(g_paidItems, uint32_t(item)); ReleaseSRWLockShared(&g_freeLock); if (paid) return g_chargeWas(a, item, b, cost, n, from, ask, c, d);
    alignas(16) uint8_t mine[0x30]; memcpy(mine, reinterpret_cast<const void*>(cost), sizeof mine); uint16_t coins; memcpy(&coins, mine + 0x18, 2); if (coins && InterlockedIncrement(&g_gifts) <= 12) util::log("oficina do jogo: item %08X sem cobrar", uint32_t(item));
    memset(mine + 0x18, 0, 2); return g_chargeWas(a, item, b, reinterpret_cast<uint64_t>(mine), n, from, ask, c, d);  // uma copia do preco com a lista de moedas vazia, como nos itens sem custo do proprio jogo. O banco nao muda
}
static uint64_t allowedToo(uint64_t what, uint64_t kind, uint64_t ask) {  // so o que a tela ja mostrou como liberado: o que e pago nunca entra em g_opened nem em g_locks
    const uint64_t r = g_allowedWas(what, kind, ask); const uint32_t h = uint32_t(what); if (!g_free || (r & 0xFF) || !h || paidLock(h)) return r;
    AcquireSRWLockShared(&g_freeLock); const bool yes = !in(g_paidItems, h) && (in(g_opened, h) || in(g_locks, h)); ReleaseSRWLockShared(&g_freeLock);
    if (yes) { InterlockedIncrement(&g_passed); return 1; } if (InterlockedIncrement(&g_kept) <= 12) util::log("oficina do jogo: a compra parou em %08X (tipo %d)", h, readable(kind, 1) ? int(*reinterpret_cast<const uint8_t*>(kind)) : -1); return r;
}
static void checkBuy(NativeCtx* c) {  // a conferencia do pedido devolve 0 (pode) ou o motivo. So para o registro: e o que a tela mostra como "Esgotado"
    g_checkWas(c); uint32_t n = 0, step = 0; if (!g_free || !c || c->count < 0 || !uint32_t(c->ret[0]) || !fromShop()) return; if (InterlockedIncrement(&g_refused) > 20) return;
    const uint64_t l = c->args[1], o = list(l, 8, &n, &step) && step == 8 ? rd64(l + 0x28) : 0, type = readable(o, 0x28) ? rd64(o) : 0; util::log("oficina do jogo: pedido recusado %08X (%u no pedido, tipo %llX, %08X %08X %08X %08X)", uint32_t(c->ret[0]), n, (unsigned long long)(readable(type, 0x18) ? rd64(type + 0x10) : 0), type ? rd32(o + 0x14) : 0, type ? rd32(o + 0x18) : 0, type ? rd32(o + 0x1C) : 0, type ? rd32(o + 0x24) : 0);
}
static Hooked g_freeHooks[] = {
    {0x3E8B970, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x34, 0x48, 0x8D, 0x3D, 0x5A, 0x8B, 0xC4, 0x06}, reinterpret_cast<void*>(&checkBuy), reinterpret_cast<void**>(&g_checkWas), 0},
    {0x2ED29C0, {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0xD8, 0x01, 0x00, 0x00, 0xC5, 0xF8, 0x29}, reinterpret_cast<void*>(&chargeNone), reinterpret_cast<void**>(&g_chargeWas), 0},
    {0x2EC3CA0, {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00, 0x4C, 0x8B, 0x35, 0xDD, 0xF2, 0xA5, 0x07, 0x89, 0xCF, 0x48}, reinterpret_cast<void*>(&allowedToo), reinterpret_cast<void**>(&g_allowedWas), 0},
    {0x3E8CFD0, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x45, 0x48, 0x8D, 0x3D, 0xFA, 0x74, 0xC4, 0x06}, reinterpret_cast<void*>(&costA), reinterpret_cast<void**>(&g_costWas), 0},
    {0x3E8DA70, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x38, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x4E, 0x48, 0x8D, 0x3D, 0x5A, 0x6A, 0xC4, 0x06}, reinterpret_cast<void*>(&costB), reinterpret_cast<void**>(&g_cost2Was), 0},
    {0x3E8CB50, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x39, 0x48, 0x8D, 0x3D, 0x7A, 0x79, 0xC4, 0x06}, reinterpret_cast<void*>(&costAll), reinterpret_cast<void**>(&g_costsWas), 0},
    {0x44CB810, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x34, 0x48, 0x8D, 0x3D, 0xBA, 0x8C, 0x60, 0x06}, reinterpret_cast<void*>(&stockAll), reinterpret_cast<void**>(&g_stockWas), 0},
    {0x44CB870, {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x34, 0x48, 0x8D, 0x3D, 0x5A, 0x8C, 0x60, 0x06}, reinterpret_cast<void*>(&openAll), reinterpret_cast<void**>(&g_openWas), 0}};
static bool shopFree(HMODULE mod, const std::vector<uint32_t>& paid) {
    static const uint8_t kHead[] = {0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x83, 0x79, 0x10, 0x00, 0x48, 0x89, 0xCE, 0x78, 0x34}; for (uint32_t r : {kIsItem, kIsVisible}) { uint8_t b[sizeof kHead] = {}; if (!memRead(reinterpret_cast<void*>(g_imgLo + r), b, sizeof b) || memcmp(b, kHead, sizeof b)) return false; }
    g_paidItems = paid; g_locks.clear(); g_denied.clear(); g_opened.clear(); g_priceWas.clear(); g_zeroed = 0; g_uiProg = 0; g_sharedPrice = -1; g_gifts = g_passed = g_kept = g_refused = 0; bool ok = true;
    for (auto& h : g_freeHooks) { if (!h.id) h.id = hookInstall(mod, reinterpret_cast<void*>(g_imgLo + h.rva), h.to, h.old, h.was, int(sizeof h.was)); ok = ok && h.id; } g_free = ok; return ok;
}
static void shopFreeEnd() {
    const bool was = g_free; g_free = 0; for (auto& h : g_freeHooks) { if (h.id) hookRemove(h.id); h.id = 0; } if (!was) return;
    if (g_sharedPrice == 1) for (auto it = g_priceWas.rbegin(); it != g_priceWas.rend(); ++it) { int32_t v = -1; if (memRead(reinterpret_cast<void*>(it->first), &v, 4) && v == 0) *reinterpret_cast<int32_t*>(it->first) = it->second; }
    auto few = [](const std::vector<uint32_t>& v) { std::string s; for (size_t i = 0; i < v.size() && i < 12; ++i) s += util::fmt(" %08X", v[i]); return s; }; util::log("oficina do jogo: precos zerados: %ld (programa %08X), liberados: %zu%s", long(g_zeroed), unsigned(g_uiProg), g_opened.size(), few(g_opened).c_str()); util::log("oficina do jogo: continuam presos: %zu%s; cobrancas tiradas: %ld, travas abertas na compra: %ld, paradas: %ld, recusas: %ld", g_denied.size(), few(g_denied).c_str(), long(g_gifts), long(g_passed), long(g_kept), long(g_refused)); g_priceWas.clear();
}
bool shopHook(HMODULE mod, bool ultimate, const std::vector<uint32_t>& paid, std::string* why) {
    if (!imageRange()) { *why = "game image not found"; return false; } g_menuSeen = g_pathSeen = 0;
    if (!g_partsHook) g_partsHook = hookInstall(mod, reinterpret_cast<void*>(g_imgLo + kShopParts), reinterpret_cast<void*>(&partsAll), reinterpret_cast<void**>(&g_partsWas), kPartsWas, int(sizeof kPartsWas));
    if (!g_pathHook) g_pathHook = hookInstall(mod, reinterpret_cast<void*>(g_imgLo + kShopPath), reinterpret_cast<void*>(&pathSeen), reinterpret_cast<void**>(&g_pathWas), kPathWas, int(sizeof kPathWas));
    if (!g_partsHook || !g_pathHook) { *why = util::fmt("the game's functions are not the known ones (%d, %d)", g_partsHook, g_pathHook); shopClose(); return false; } g_shopAll = ultimate ? 2 : 1; if (!shopFree(mod, paid)) { shopFreeEnd(); util::log("oficina do jogo: precos e travas ficam os do jogo (funcoes diferentes)"); } return true;
}
// o script da oficina so existe perto dela e muda de endereco. Procura um pedaco da memoria dos scripts por quadro. 1: trocado, 0: ainda nao, -1: outro codigo
int shopPatch(int most) {
    static uint64_t cur = 0, end = 0; uint8_t b[sizeof kGateWas] = {}; const uint64_t prog = currentProgram(); if (!prog) return 0; if (cur >= end) { cur = prog & ~0xFFFFFFFFull; end = cur + 0x100000000ull; }
    for (int looks = 0; looks < most && cur < end;) {
        MEMORY_BASIC_INFORMATION mi; if (!VirtualQuery(reinterpret_cast<void*>(cur), &mi, sizeof mi)) { cur = end; break; } const uint64_t hi = std::min(end, reinterpret_cast<uint64_t>(mi.BaseAddress) + mi.RegionSize); ++looks;
        if (mi.State != MEM_COMMIT || mi.Protect != PAGE_READWRITE) { cur = hi; continue; }
        for (cur = (cur + 0xFFF) & ~0xFFFull; cur < hi && looks < most; cur += 0x1000, ++looks) {
            uint32_t id = 0; if (!memRead(reinterpret_cast<void*>(cur + 0x10), &id, 4) || id != kShopProg || !looksLikeProgram(cur)) continue;
            if (!memRead(reinterpret_cast<void*>(cur + kShopGate), b, sizeof b)) continue; if (!memcmp(b, kGateYes, sizeof kGateYes)) { g_gate = cur + kShopGate; return 1; } if (memcmp(b, kGateWas, sizeof b)) { util::log("oficina do jogo: script em %llX com outro codigo", (unsigned long long)cur); return -1; }
            if (!memWrite(reinterpret_cast<void*>(cur + kShopGate), kGateYes, sizeof kGateYes)) return -1; g_gate = cur + kShopGate; util::log("oficina do jogo: script em %llX, aceita qualquer carro", (unsigned long long)cur); cur = end; return 1;
        }
    }
    return 0;
}
void shopClose() {  // tudo volta a ser como era. O script pode ja ter saido da memoria: so escreve se o nosso pedaco ainda estiver la
    g_shopAll = 0; shopFreeEnd(); uint32_t id = 0; uint8_t b[sizeof kGateWas] = {};
    if (g_gate && memRead(reinterpret_cast<void*>(g_gate - kShopGate + 0x10), &id, 4) && id == kShopProg && memRead(reinterpret_cast<void*>(g_gate), b, sizeof b) && !memcmp(b, kGateYes, sizeof kGateYes) && !memcmp(b + 4, kGateWas + 4, sizeof b - 4)) memWrite(reinterpret_cast<void*>(g_gate), kGateWas, sizeof kGateYes);
    g_gate = 0; if (g_partsHook) hookRemove(g_partsHook); if (g_pathHook) hookRemove(g_pathHook); g_partsHook = g_pathHook = 0;
}
bool shopCame() { return g_pathSeen || g_menuSeen; }
bool shopMenu() { return g_menuSeen > 0; }
}  // namespace vspawn
