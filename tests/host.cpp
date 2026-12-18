// Exercise a real DLL through the SDK with no game or audio memory available.
#include <windows.h>
#include <cassert>
#include <cstring>
#include "vise.h"
static vise_tick_fn tick;
static vise_hud_fn hud;
int main(int argc, char **argv) {
    assert(argc == 2);
    auto dll = LoadLibraryA(argv[1]);
    assert(dll);
    auto init = (vise_plugin_entry_fn)GetProcAddress(dll, "vise_plugin_init");
    auto stop = (vise_plugin_shutdown_fn)GetProcAddress(dll, "vise_plugin_shutdown");
    assert(init && stop);
    vise_host_api_v1 api{};
    api.size = sizeof api;
    api.abi_major = 1;
    api.abi_minor = 8;
    api.query_capability = [](void *, vise_str_view_t, int32_t *out) {
        *out = 1;
        return VISE_OK;
    };
    api.register_tick = [](void *, vise_tick_fn f, void *, vise_handle_t *h) {
        tick = f;
        h->id = 1;
        return VISE_OK;
    };
    api.register_hud = [](void *, vise_hud_fn f, void *, vise_handle_t *h) {
        hud = f;
        h->id = 2;
        return VISE_OK;
    };
    api.unregister_tick = [](void *, vise_handle_t) {
        tick = nullptr;
        return VISE_OK;
    };
    api.unregister_hud = [](void *, vise_handle_t) {
        hud = nullptr;
        return VISE_OK;
    };
    vise_plugin_info_v1 info{sizeof info};
    assert(init(&api, &info) == VISE_OK);
    assert(info.name.len == 8 && !memcmp(info.name.data, "DriveMix", 8));
    assert(tick && hud);
    tick(nullptr, 0.016);
    hud(nullptr, nullptr);
    stop(&api);
    assert(!tick && !hud);
    FreeLibrary(dll);
}
