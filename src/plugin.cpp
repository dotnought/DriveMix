#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <intrin.h>
#include <mutex>
#include <string>
#include "audio.hpp"

namespace dm {
vise::Host host{nullptr};
vise_handle_t tickId{}, hudId{};
wchar_t ini[32768];
int toggle = VK_F4;
bool ready = false, open = false, saved = true;
unsigned row = 0;
struct Snapshot {
    bool visible, custom;
    char model[60], profile[100], status[100];
    int values[3];
    unsigned selected, rows;
};
Snapshot screen{};
std::mutex guard;
void load() {
    wchar_t value[32]{};
    GetPrivateProfileStringW(L"Menu", L"Toggle", L"F4", value, 32, ini);
    bool function = towupper(*value) == L'F';
    wchar_t *end = nullptr;
    auto n = wcstol(value + function, &end, function ? 10 : 0);
    if (!*end && n > 0 && n <= (function ? 24 : 254))
        toggle = function ? VK_F1 + n - 1 : int(n);
    auto gain = [](const wchar_t *section, const wchar_t *key, int fallback) {
        wchar_t val[40]{};
        char narrow[40]{};
        auto count = GetPrivateProfileStringW(section, key, L"", val, 40, ini);
        if (count >= 39)
            return fallback;
        for (unsigned i = 0; i < count; i++) {
            if (val[i] > 127)
                return fallback;
            narrow[i] = char(val[i]);
        }
        return parse(narrow, fallback);
    };
    mix.car = gain(L"Global", L"Car", 100);
    mix.engine = gain(L"Global", L"EngineExhaust", 100);
    for (auto &p : profiles) {
        wchar_t key[16];
        swprintf(key, 16, L"%08X", p.hash);
        int g = gain(L"EngineProfiles", key, -1);
        if (g >= 0)
            mix.overrides[p.hash] = g;
    }
}
void persist(uint32_t hash, int value, bool reset) {
    wchar_t key[32], val[32];
    swprintf(key, 32, L"%08X", hash);
    swprintf(val, 32, L"%d.%02d", value / 100, value % 100);
    saved = WritePrivateProfileStringW(row == 2 ? L"EngineProfiles" : L"Global",
                                       row == 2 ? key
                                       : row    ? L"EngineExhaust"
                                                : L"Car",
                                       reset && row == 2 ? nullptr : val, ini) != 0;
}
vise::NativeHandle vehicle(uint32_t &model) {
    if (!host.has_natives())
        return {};
    vise::NativeCall ped{}, car{}, name{};
    if (host.invoke_native(0x6471F11FF69D8A77ULL, ped) != VISE_OK || !ped.return_handle().valid())
        return {};
    car.push_handle(ped.return_handle());
    car.push_bool(false);
    if (host.invoke_native(0xE5D157829F6B52FEULL, car) != VISE_OK || !car.return_handle().valid())
        return {};
    name.push_handle(car.return_handle());
    if (host.invoke_native(0x6DEF2C9A2589560CULL, name) != VISE_OK || !name.return_u64())
        return {};
    model = uint32_t(name.return_u64());
    return car.return_handle();
}
bool key(int vk, bool repeat = false) {
    static ULONGLONG next[256]{};
    if (!next[vk] && !(GetAsyncKeyState(vk) & 0x8000))
        return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    if (pid != GetCurrentProcessId() || !(GetAsyncKeyState(vk) & 0x8000)) {
        next[vk] = 0;
        return false;
    }
    auto now = GetTickCount64();
    if (next[vk] && (!repeat || now < next[vk]))
        return false;
    next[vk] = now + (next[vk] ? 80 : 340);
    return true;
}
void tickImpl() {
    static ULONGLONG due = 0, inputDue = 0;
    auto now = GetTickCount64();
    if (now < inputDue)
        return;
    inputDue = now + 12;
    bool toggled = key(toggle);
    if (toggled || (open && key(VK_ESCAPE))) {
        open = !open;
        row = 0;
        due = 0;
        if (!open) {
            std::lock_guard lock(guard);
            screen.visible = false;
        }
    }
    if (!ready || fault) {
        if (open) {
            std::lock_guard lock(guard);
            screen = {};
            screen.visible = true;
            strcpy(screen.status,
                   fault ? "Audio access stopped after a fault" : "Unsupported game or lock signature");
        }
        return;
    }
    if (!open && mix.car == 100 && mix.engine == 100 && mix.overrides.empty() && !master.held &&
        !sound.car.profile && sound.pending.empty())
        return;
    bool up = open && key(VK_UP, true), down = open && key(VK_DOWN, true);
    int step = open ? int(key(VK_RIGHT, true)) - int(key(VK_LEFT, true)) : 0;
    bool reset = open && key('R');
    if (now < due && !up && !down && !step && !reset)
        return;
    due = now + 150;
    uint32_t model = 0;
    auto h = vehicle(model);
    Car car{};
    bool ok = guarded(h, car);
    if (!open || fault)
        return;
    Snapshot s{};
    s.visible = true;
    if (model)
        sprintf(s.model, "Vehicle   #%08X", model);
    else
        strcpy(s.model, "No current vehicle");
    uint32_t hash = car.profile ? car.profile->hash : 0;
    if (hash)
        sprintf(s.profile, "Engine   %s   /   %08X", car.profile->label, hash);
    else
        strcpy(s.profile, car.entity ? "Engine profile unavailable" : "Enter a supported car");
    s.rows = hash ? 3 : car.entity ? 1 : 0;
    if (row >= s.rows)
        row = 0;
    if (s.rows) {
        row = (row + s.rows + unsigned(down) - unsigned(up)) % s.rows;
        if (step || reset) {
            int value = row == 0 ? mix.car : row == 1 ? mix.engine : mix.effective(hash);
            value = reset ? 100 : std::clamp(value + 5 * step, 0, 400);
            if (row == 0)
                mix.car = value;
            else if (row == 1)
                mix.engine = value;
            else if (reset)
                mix.overrides.erase(hash);
            else
                mix.overrides[hash] = value;
            persist(hash, value, reset);
            Car fresh{};
            ok = guarded(h, fresh);
        }
    }
    s.selected = row;
    s.custom = mix.overrides.contains(hash);
    s.values[0] = mix.car;
    s.values[1] = mix.engine;
    s.values[2] = mix.effective(hash);
    strcpy(s.status, !saved     ? "Could not save DriveMix.ini"
                     : !ok      ? "Audio busy or field unavailable"
                     : s.custom ? "Profile override active"
                     : hash     ? "Profile follows global engine gain"
                                : "");
    std::lock_guard lock(guard);
    screen = s;
}
void VISE_CALL tick(void *, double) {
    try {
        tickImpl();
    } catch (...) {
        fault = true;
    }
}
void VISE_CALL hud(void *, const vise_draw_api_v1 *d) {
    Snapshot s;
    {
        std::lock_guard lock(guard);
        s = screen;
    }
    if (!s.visible || !d || !d->draw_text || !d->draw_rect)
        return;
    float x = std::max(8.f, (d->viewport_width - 402) * .5f), y = std::max(8.f, d->viewport_height * .16f);
    auto box = [&](float a, float b, float w, float h, float r, float g, float blue, float alpha,
                   float radius) { d->draw_rect(d->ctx, x + a, y + b, w, h, r, g, blue, alpha, radius); };
    auto label = [&](float a, float b, const char *text, float scale, bool accent = false) {
        d->draw_text(d->ctx, x + a, y + b, vise::view(text), scale, accent ? .31f : .88f,
                     accent ? .94f : .90f, accent ? .8f : .95f, 1, VISE_TEXT_ALIGN_LEFT);
    };
    float tail = 94 + 50.f * s.rows;
    box(0, 0, 402, tail + 67, .045f, .06f, .095f, .96f, 12);
    label(20, 13, "DRIVE", 1.14f);
    label(85, 13, "MIX", 1.14f, true);
    label(20, 43, s.model, .88f);
    label(20, 64, s.profile, .84f, true);
    const char *titles[] = {"Car master   /   global", "Engine + exhaust   /   global",
                            s.custom ? "This profile   /   override" : "This profile   /   inherited"};
    for (unsigned i = 0; i < s.rows; i++) {
        float top = 92 + i * 50.f;
        bool active = i == s.selected;
        if (active)
            box(10, top - 3, 382, 46, .10f, .22f, .25f, .9f, 7);
        char val[16];
        sprintf(val, "%.2fx", s.values[i] / 100.);
        label(20, top, titles[i], .88f, active);
        label(327, top, val, .9f, active);
        box(20, top + 28, 362, 5, .2f, .25f, .32f, 1, 2);
        if (s.values[i])
            box(20, top + 28, 362 * s.values[i] / 400.f, 5, .2f, .87f, .7f, 1, 2);
        box(109, top + 25, 2, 11, .91f, .95f, 1, 1, 1);
    }
    label(20, tail + 3, s.status, .83f, true);
    label(20, tail + 31, "Up/Down  Select    Left/Right  Adjust    R  Reset    Esc  Close", .71f);
}
} // namespace dm
extern "C" IMAGE_DOS_HEADER __ImageBase;
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *api, vise_plugin_info_v1 *info) {
    using namespace dm;
    try {
        host = vise::Host(api);
        if (host.check() != VISE_OK)
            return VISE_ERR_ABI_MISMATCH;
        if (vise::fill_info(info, "DriveMix", "0.1.0", "dotnought") != VISE_OK)
            return VISE_ERR_INVALID_ARG;
        if (!host.has_overlay_draw())
            return VISE_ERR_UNAVAILABLE;
        DWORD len = GetModuleFileNameW((HMODULE)&__ImageBase, ini, 32768);
        if (!len || len > 32740 || !wcsrchr(ini, L'\\'))
            return VISE_ERR_INTERNAL;
        *wcsrchr(ini, L'\\') = 0;
        auto folder = wcsrchr(ini, L'\\');
        if (folder && !_wcsicmp(folder + 1, L".vise-hot"))
            *folder = 0;
        wcscat(ini, L"\\");
        wcscpy(wcsrchr(ini, L'\\') + 1, L"DriveMix.ini");
        load();
        vise_target_image_info_v1 img{sizeof img};
        ready = host.target_image(&img) == VISE_OK && validate(img);
        auto result = host.register_hud(hud, nullptr, &hudId);
        if (result != VISE_OK)
            return result;
        result = host.register_tick(tick, nullptr, &tickId);
        if (result != VISE_OK)
            host.unregister_hud(hudId);
        return result;
    } catch (...) {
        return VISE_ERR_INTERNAL;
    }
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *) {
    using namespace dm;
    host.unregister_tick(tickId);
    host.unregister_hud(hudId);
    if (ready && !fault && (master.held || sound.car.profile)) {
        Car empty{};
        guarded({}, empty);
    }
    ready = false;
}
