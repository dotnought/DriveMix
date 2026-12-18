#include "../src/mix.hpp"
#include <cassert>
int main() {
    using namespace dm;
    Mix m;
    assert(m.car == 100 && m.effective(42) == 100);
    m.engine = 200;
    m.overrides[42] = 0;
    assert(m.effective(42) == 0 && m.effective(43) == 200);
    m.overrides.erase(42);
    assert(m.effective(42) == 200);
    assert(adjusted(-321, 100) == -321 && adjusted(-321, 200) == 281);
    assert(adjusted(0, 400) == 1204 && adjusted(0, 50) == -602);
    assert(adjusted(0, 0) == -10000);
    for (auto s : {"nan", "-1", "4.01", "2x", ""})
        assert(parse(s, -1) == -1);
    assert(parse("4.00", -1) == 400 && parse("0.0", -1) == 0);
}
