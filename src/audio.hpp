#pragma once
#include "mix.hpp"
#include <windows.h>
#include <bcrypt.h>
#include "vise.hpp"

namespace dm {
using Addr = uintptr_t;
struct Profile {
    uint32_t hash;
    const char *label;
};
constexpr Profile profiles[] = {
#include "profiles.inc"
};
struct Car {
    Addr vehicle = 0, entity = 0, slot = 0, settings = 0, db = 0;
    uint32_t id = 0;
    const Profile *profile = nullptr;
};
inline Addr base;
inline Mix mix;
inline bool fault;
inline bool memory(Addr a, size_t bytes, DWORD access) {
    MEMORY_BASIC_INFORMATION m{};
    return a > 65535 && VirtualQuery((void *)a, &m, sizeof m) && m.State == MEM_COMMIT &&
           !(m.Protect & PAGE_GUARD) && (m.Protect & access) && bytes <= m.RegionSize &&
           a - Addr(m.BaseAddress) <= m.RegionSize - bytes;
}
template <class T> T read(Addr a) {
    if (a < 65536)
        return T{};
    return *reinterpret_cast<volatile T *>(a);
}
// A patched 0x4b40 is accepted only if its exact destination is an identified
// LMB critical_lock_hook. These fingerprints cover the x64 0.6.3 builds.
inline bool lockEntry() {
    const BYTE stock[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
                          0x48, 0x83, 0xec, 0x28, 0x8b, 0x69, 0x1c, 0x48};
    auto p = (const BYTE *)(base + 0x4b40);
    if (!memcmp(p, stock, 16))
        return true;
    if (p[0] != 0xe9 || memcmp(p + 12, stock + 12, 4))
        return false;
    for (int i = 5; i < 12; i++)
        if (p[i] != 0xcc)
            return false;
    int32_t delta;
    memcpy(&delta, p + 1, 4);
    Addr target = Addr(p) + 5 + delta;
    if (!memory(target, 14, PAGE_EXECUTE_READ))
        return false;
    if (!memcmp((void *)target, "\xff\x25\0\0\0\0", 6)) {
        if (target % 16)
            return false;
        memcpy(&target, (void *)(target + 6), 8);
    }
    struct Build {
        Addr offset;
        const char *digest;
    };
    constexpr Build builds[] = {
        {0xdae50, "f25a4dc11e5c9190fdf378ae1f963356993c9ed07e1edb9559110ca904fffa5f"},
        {0xd8c70, "715bc2b599005c6a3531227fdee74c5037f26d26ea8b05193e5a5f1935377a59"},
        {0xd8e60, "d071884647baa3de9f937b9f576af17072a440abda3635a99dcf91d7ab0aeea3"},
        {0xd8e60, "985505ad0b71f840d88eb804c68fbe1a2930006c4801fd9ee4f67c6ff6516fe1"},
        {0xd9b50, "5fb4a1d9f28c60f371872ae89464e4f027a58abbfd91e2111cafacf2ab06ea81"}};
    auto exe = GetModuleHandleW(nullptr);
    MEMORY_BASIC_INFORMATION m{};
    if (!memory(target, 624, PAGE_EXECUTE_READ) || !VirtualQuery((void *)target, &m, sizeof m) ||
        m.AllocationBase != exe || m.Type != MEM_IMAGE)
        return false;
    BYTE hash[32];
    char hex[65];
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)target, 624, hash, 32))
        return false;
    for (int i = 0; i < 32; i++)
        sprintf(hex + 2 * i, "%02x", hash[i]);
    for (auto b : builds)
        if (target == Addr(exe) + b.offset && !strcmp(hex, b.digest))
            return true;
    return false;
}
inline bool validate(const vise_target_image_info_v1 &img) {
    if (img.build.len != 7 || !img.build.data || memcmp(img.build.data, "1.0.2.1", 7) ||
        img.image_size != 184995840 || img.coff_timestamp != 0x6af783d4 || !img.base_address)
        return false;
    base = img.base_address;
    __try {
        for (auto r : {0x4b40, 0x4d9dab0, 0xc51680, 0x4dd3120, 0x4dd9c70, 0x4dd9c90, 0x5171e80, 0x506cac0}) {
            if (!memory(base + r, 16, PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE) ||
                read<BYTE>(base + r) == 0xcc || !read<uint32_t>(base + r))
                return false;
        }
        const BYTE leave[] = {0x48, 0x8b, 0x01, 0xff, 0x49, 0x10, 0x75, 0x2a,
                              0x49, 0xb8, 0,    0,    0,    0,    0xff, 0xff};
        return !memcmp((void *)(base + 0x4d9dab0), leave, 16) && lockEntry();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
inline Addr entity(uint32_t id) {
    Addr e = ((Addr (*)(uint32_t))(base + 0x4dd3120))(id);
    return e > 65535 && read<Addr>(e) == base + 0x6628eb0 && read<int>(e + 0x33c) == 3 ? e : 0;
}
inline bool engine(Car &c) {
    using Get = Addr (*)(Addr, uint32_t);
    auto slot = ((Get)(base + 0x4dd9c90))(c.entity + 0x1b0, 0x1324c9da);
    auto part = ((Get)(base + 0x4dd9c70))(c.entity + 0x1b0, 0x1324c9da);
    c.slot = read<Addr>(slot + 16);
    c.settings = read<Addr>(read<Addr>(part + 0x48) + 16);
    c.db = read<Addr>(base + 0x764e3a0);
    return c.slot > 65535 && c.db > 65535 && c.settings > 65535 && !(c.settings % 4) &&
           memory(c.settings + 44, 4, PAGE_READWRITE);
}
inline Addr object(Addr db, uint32_t hash) {
    Addr ref[2]{};
    using Find = unsigned char (*)(Addr, uint32_t, Addr *);
    return ((Find)(base + 0x5171e80))(db, hash, ref) ? ref[0] : 0;
}
// Only enumerate known IDs when the active sound changes. Never scan process memory.
inline const Profile *resolve(const Car &c) {
    static Addr lastDb, lastSlot, lastEntity;
    static unsigned misses;
    static const Profile *cached;
    if (lastDb == c.db && lastSlot == c.slot && lastEntity == c.entity) {
        if (cached && object(c.db, cached->hash) == c.slot)
            return cached;
        if (!cached && misses >= 3)
            return nullptr;
    } else
        misses = 0;
    lastEntity = c.entity;
    lastDb = c.db;
    lastSlot = c.slot;
    cached = nullptr;
    for (auto &p : profiles)
        if (object(c.db, p.hash) == c.slot) {
            cached = &p;
            break;
        }
    if (!cached)
        ++misses;
    return cached;
}
struct EngineLease {
    // Keep a recovery record if the previous vehicle despawns before release.
    // A later matching live object can restore without treating our write as vanilla.
    struct Recovery {
        Addr db, slot, settings;
        int original, written;
    };
    std::map<uint32_t, Recovery> pending;
    Car car{};
    int original = 0, written = 0;
    void release() {
        auto old = car;
        car = {};
        if (!old.profile)
            return;
        auto hash = old.profile->hash;
        pending[hash] = {old.db, old.slot, old.settings, original, written};
        if (read<Addr>(base + 0x764e3a0) != old.db || object(old.db, old.profile->hash) != old.slot)
            return;
        // Slot object identity and live settings must agree before restoring.
        if (old.settings != old.slot) {
            Car check{};
            check.entity = entity(old.id);
            if (check.entity != old.entity || !engine(check) || check.settings != old.settings ||
                check.slot != old.slot)
                return;
        }
        if (memory(old.settings + 44, 4, PAGE_READWRITE)) {
            InterlockedCompareExchange((LONG *)(old.settings + 44), original, written);
            pending.erase(hash);
        }
    }
    bool apply(const Car &c, int gain) {
        if (car.profile && (c.settings != car.settings || c.slot != car.slot || c.profile != car.profile ||
                            c.db != car.db || gain == 100))
            release();
        if (c.profile && !car.profile) {
            auto it = pending.find(c.profile->hash);
            if (it != pending.end()) {
                auto r = it->second;
                if (r.db == c.db && r.slot == c.slot && r.settings == c.settings) {
                    InterlockedCompareExchange((LONG *)(c.settings + 44), r.original, r.written);
                }
                pending.erase(it);
            }
        }
        if (!c.profile || gain == 100)
            return true;
        auto ptr = (LONG *)(c.settings + 44);
        int value = read<int>(Addr(ptr));
        if (value < -30000 || value > 10000)
            return false;
        if (car.profile && value != written && value != original)
            return false;
        if (!car.profile)
            original = value;
        int next = adjusted(original, gain);
        if (next != value && InterlockedCompareExchange(ptr, next, value) != value)
            return false;
        car = c;
        written = next;
        return true;
    }
};
struct CarLease {
    Addr held = 0;
    uint32_t id = 0;
    float original = 0, written = 0;
    void release() {
        auto e = held;
        held = 0;
        if (!e || entity(id) != e || !memory(e + 0x308, 9, PAGE_READWRITE))
            return;
        auto flags = (char *)(e + 0x310);
        if (!(*flags & 1)) {
            InterlockedCompareExchange((LONG *)(e + 0x308), std::bit_cast<LONG>(original),
                                       std::bit_cast<LONG>(written));
            _InterlockedOr8(flags, 1);
        }
    }
    bool apply(const Car &c, int gain) {
        if (held && (held != c.entity || id != c.id || gain == 100))
            release();
        if (!c.entity || gain == 100)
            return true;
        auto e = c.entity;
        if (!memory(e + 0x308, 9, PAGE_READWRITE))
            return false;
        float target = ((float (*)(Addr))(base + 0x506cac0))(e);
        auto flags = (char *)(e + 0x310);
        auto offset = (volatile float *)(e + 0x308);
        if (!std::isfinite(target) || fabs(target) > 200 || !std::isfinite(*offset))
            return false;
        if (!held) {
            if (!(*flags & 1))
                return false;
            original = *offset;
            held = e;
            id = c.id;
            _InterlockedAnd8(flags, ~1);
        } else if ((*flags & 1) || *offset != written) {
            release();
            return false;
        }
        written = target + db(gain);
        if (*offset != written)
            *offset = written;
        return true;
    }
};
inline CarLease master;
inline EngineLease sound;
inline bool update(vise::NativeHandle handle, Car &c) {
    if (handle.valid()) {
        c.vehicle = ((Addr (*)(vise::NativeHandle *))(base + 0xc51680))(&handle);
        if (c.vehicle > 65535) {
            c.id = read<uint32_t>(c.vehicle + 0x9c);
            c.entity = entity(c.id);
            if (c.entity && engine(c))
                c.profile = resolve(c);
        }
    }
    bool ok = master.apply(c, mix.car);
    return sound.apply(c, c.profile ? mix.effective(c.profile->hash) : 100) && ok;
}
inline bool guarded(vise::NativeHandle handle, Car &c) {
    using Lock = void (*)(Addr);
    __try {
        ((Lock)(base + 0x4b40))(base + 0xaad44e0);
        __try {
            return update(handle, c);
        } __finally {
            ((Lock)(base + 0x4d9dab0))(base + 0xaad44e0);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        fault = true;
        return false;
    }
}
} // namespace dm
