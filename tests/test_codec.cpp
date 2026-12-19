#include <algorithm>
#include <random>

#include "check.hpp"
#include "meshfec/frame_codec.hpp"

int main() {
    std::mt19937 rng(7);
    auto rastgele = [&](size_t n) {
        Bytes b(n);
        for (auto& x : b) x = static_cast<uint8_t>(rng());
        return b;
    };

    // Kayipsiz gidis-donus, tel formatindan gecerek.
    {
        Bytes kare = rastgele(5000);
        auto paketler = frame_encode(1, kare, 1000, 2);
        CHECK(paketler.size() == 6 + 2);  // (4+5000)/1000 -> 6 veri
        FrameAssembler a;
        std::optional<Bytes> sonuc;
        for (const Paket& p : paketler) {
            auto parse = paket_parse(paket_serialize(p));
            CHECK(parse.has_value());
            auto r = a.ekle(*parse);
            if (r) sonuc = r;
        }
        CHECK(sonuc.has_value());
        CHECK(*sonuc == kare);
        CHECK(a.bekleyen() == 0);
    }

    // Her m kayip kombinasyonu ve karisik sira: k=5, m=3.
    {
        Bytes kare = rastgele(4 * 100 - 4);  // tam 4 parca... 400 bayt -> k=4
        kare = rastgele(450);                // k=5 (454/100)
        auto paketler = frame_encode(2, kare, 100, 3);
        CHECK(paketler.size() == 8);
        for (unsigned maske = 0; maske < 256; maske++) {
            if (__builtin_popcount(maske) > 3) continue;
            std::vector<Paket> gelen;
            for (size_t i = 0; i < 8; i++)
                if (!((maske >> i) & 1)) gelen.push_back(paketler[i]);
            std::shuffle(gelen.begin(), gelen.end(), rng);
            FrameAssembler a;
            std::optional<Bytes> sonuc;
            int teslim = 0;
            for (const Paket& p : gelen)
                if (auto r = a.ekle(p)) { sonuc = r; teslim++; }
            CHECK(teslim == 1);
            CHECK(*sonuc == kare);
        }
    }

    // m'den fazla kayip: kare teslim edilmez.
    {
        Bytes kare = rastgele(450);
        auto paketler = frame_encode(3, kare, 100, 3);
        FrameAssembler a;
        for (size_t i = 4; i < 8; i++) CHECK(!a.ekle(paketler[i]).has_value());  // 4 paket < k=5
        CHECK(a.bekleyen() == 1);
    }

    // Bos kare, ve payload'a tam oturan kare.
    {
        for (size_t n : {size_t(0), size_t(96), size_t(97), size_t(1)}) {
            Bytes kare = rastgele(n);
            FrameAssembler a;
            std::optional<Bytes> sonuc;
            for (const Paket& p : frame_encode(4, kare, 100, 1))
                if (auto r = a.ekle(p)) sonuc = r;
            CHECK(sonuc.has_value() && *sonuc == kare);
        }
    }

    // Kopya paket ve teslimden sonra gelen gec paketler yok sayilir.
    {
        Bytes kare = rastgele(250);
        auto paketler = frame_encode(5, kare, 100, 2);  // k=3, m=2
        FrameAssembler a;
        CHECK(!a.ekle(paketler[0]).has_value());
        CHECK(!a.ekle(paketler[0]).has_value());  // kopya sayilmaz
        CHECK(!a.ekle(paketler[1]).has_value());
        auto r = a.ekle(paketler[4]);
        CHECK(r.has_value() && *r == kare);
        CHECK(!a.ekle(paketler[2]).has_value());  // gec paket: tekrar teslim yok
        CHECK(!a.ekle(paketler[3]).has_value());
        CHECK(a.bekleyen() == 0);
    }

    // Birden cok kare ic ice.
    {
        Bytes k1 = rastgele(300), k2 = rastgele(700);
        auto p1 = frame_encode(10, k1, 100, 2);
        auto p2 = frame_encode(11, k2, 100, 2);
        std::vector<Paket> hepsi;
        hepsi.insert(hepsi.end(), p1.begin(), p1.end());
        hepsi.insert(hepsi.end(), p2.begin(), p2.end());
        std::shuffle(hepsi.begin(), hepsi.end(), rng);
        FrameAssembler a;
        std::map<uint32_t, Bytes> sonuclar;
        for (const Paket& p : hepsi)
            if (auto r = a.ekle(p)) sonuclar[p.frame_id] = *r;
        CHECK(sonuclar.size() == 2);
        CHECK(sonuclar[10] == k1);
        CHECK(sonuclar[11] == k2);
    }

    // Tutarsiz paket (farkli k) yok sayilir; bellek siniri en eski kareyi atar.
    {
        auto paketler = frame_encode(20, rastgele(250), 100, 2);
        FrameAssembler a(2);
        CHECK(!a.ekle(paketler[0]).has_value());
        Paket kotu = paketler[1];
        kotu.k = 9;
        CHECK(!a.ekle(kotu).has_value());

        for (uint32_t id = 21; id <= 23; id++)
            a.ekle(frame_encode(id, rastgele(250), 100, 2)[0]);
        CHECK(a.bekleyen() == 2);
    }

    // Hatali parametreler.
    CHECK_THROWS(frame_encode(0, {1, 2, 3}, 0, 1), std::invalid_argument);
    CHECK_THROWS(frame_encode(0, Bytes(300, 1), 1, 1), std::invalid_argument);  // k+m > 256

    std::puts("test_codec: tamam");
}
