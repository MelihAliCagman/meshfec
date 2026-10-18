#include "check.hpp"
#include "meshfec/gf256.hpp"

int main() {
    CHECK(gf_mul(3, 7) == 9);
    CHECK(gf_div(9, 7) == 3);
    CHECK(tablo.exp[7] == 0x80);
    CHECK(tablo.exp[8] == 0x1D);

    for (int a = 0; a < 256; a++)
        for (int b = 0; b < 256; b++)
            CHECK(gf_mul(a, b) == gf_mul_slow(a, b));

    bool goruldu[256] = {};
    for (int i = 0; i < 255; i++)
        goruldu[tablo.exp[i]] = true;

    int say = 0;
    for (int v = 1; v < 256; v++)
        if (goruldu[v])
            say++;
    CHECK(say == 255);

    CHECK_THROWS(gf_div(1, 0), std::invalid_argument);
    std::puts("test_gf256: tamam");
}
