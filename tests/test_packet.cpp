#include <cstring>

#include "check.hpp"
#include "meshfec/packet.hpp"

int main() {
    // CRC32 standart test vektoru.
    const char* s = "123456789";
    CHECK(crc32(reinterpret_cast<const uint8_t*>(s), std::strlen(s)) == 0xCBF43926u);
    CHECK(crc32(nullptr, 0) == 0u);

    Paket p;
    p.frame_id = 0x01020304;
    p.index = 5;
    p.k = 4;
    p.m = 3;
    p.payload = {10, 20, 30, 40, 50};

    // Gidis-donus.
    Bytes tel = paket_serialize(p);
    CHECK(tel.size() == PAKET_BASLIK + 5 + PAKET_CRC);
    CHECK(tel[0] == 1 && tel[3] == 4);  // big-endian
    auto geri = paket_parse(tel);
    CHECK(geri.has_value());
    CHECK(*geri == p);

    // Bos payload.
    Paket bos = p;
    bos.payload.clear();
    CHECK(*paket_parse(paket_serialize(bos)) == bos);

    // Tek bit bozulmasi: her bayt, her bit reddedilmeli.
    for (size_t i = 0; i < tel.size(); i++)
        for (int bit = 0; bit < 8; bit++) {
            Bytes bozuk = tel;
            bozuk[i] ^= static_cast<uint8_t>(1 << bit);
            CHECK(!paket_parse(bozuk).has_value());
        }

    // Kirpilmis ve uzatilmis paket.
    for (size_t n = 0; n < tel.size(); n++)
        CHECK(!paket_parse(Bytes(tel.begin(), tel.begin() + n)).has_value());
    Bytes uzun = tel;
    uzun.push_back(0);
    CHECK(!paket_parse(uzun).has_value());

    // Tutarsiz basliklar (CRC dogru olsa bile): index >= k+m, k == 0.
    Paket kotu = p;
    kotu.index = 7;
    CHECK(!paket_parse(paket_serialize(kotu)).has_value());
    kotu = p;
    kotu.k = 0;
    kotu.m = 0;
    kotu.index = 0;
    CHECK(!paket_parse(paket_serialize(kotu)).has_value());

    // Cok buyuk payload.
    Paket dev = p;
    dev.payload.assign(PAKET_MAX_PAYLOAD + 1, 0);
    CHECK_THROWS(paket_serialize(dev), std::invalid_argument);

    std::puts("test_packet: tamam");
}
