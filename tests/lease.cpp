#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <intrin.h>
#include <cassert>
#include "../src/audio.hpp"
// Real gain/ownership code against a synthetic settings field. An empty database
// root simulates destruction of the original entity without invoking the title.
int main() {
    using namespace dm;
    Addr database = 0;
    base = Addr(&database) - 0x764e3a0;
    alignas(8) int fields[12]{};
    fields[11] = -321;
    Car c{};
    c.db = 0x90000;
    c.slot = c.settings = Addr(fields);
    c.profile = profiles;
    EngineLease lease;
    for (int i = 0; i < 50; i++) {
        assert(lease.apply(c, 200));
        assert(fields[11] == 281);
    }
    assert(lease.apply(c, 50) && fields[11] == -923);
    lease.release();
    assert(!lease.pending.empty());
    assert(lease.apply(c, 200) && fields[11] == 281);
    lease.release();
    assert(lease.apply(c, 100) && fields[11] == -321);
    assert(lease.apply(c, 400));
    fields[11] = -55;
    assert(!lease.apply(c, 300) && fields[11] == -55);
    lease.release();
    assert(lease.apply(c, 100) && fields[11] == -55);
}
