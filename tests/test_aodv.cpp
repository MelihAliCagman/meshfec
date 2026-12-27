#include <vector>

#include "check.hpp"
#include "meshfec/aodv.hpp"

struct Alinan {
    NodeId ben, kaynak;
    Bytes veri;
};

static void kaydet(AodvAg& yol, std::vector<Alinan>& kayit) {
    yol.set_teslim([&kayit](NodeId ben, NodeId kaynak, const Bytes& v) {
        kayit.push_back({ben, kaynak, v});
    });
}

int main() {
    // Cizgi 0-1-2-3-4: kesif, teslim, rota; ikinci paket yeni kesif gerektirmez.
    {
        SimNetwork ag = topoloji_cizgi(5, 0.0, 1, 1);
        AodvAg yol(ag);
        std::vector<Alinan> k;
        kaydet(yol, k);

        yol.gonder(0, 4, {1, 2, 3});
        yol.run(200);
        CHECK(k.size() == 1);
        CHECK(k[0].ben == 4 && k[0].kaynak == 0 && (k[0].veri == Bytes{1, 2, 3}));
        CHECK(yol.rota(0, 4) && yol.rota(0, 4)->atlama == 4 && yol.rota(0, 4)->sonraki == 1);

        uint64_t rreq = yol.istatistik().rreq;
        yol.gonder(0, 4, {9});
        yol.run(200);
        CHECK(k.size() == 2);
        CHECK(yol.istatistik().rreq == rreq);  // rota hazirdi

        // Ters yon: RREQ ters rotalari zaten kurdu.
        yol.gonder(4, 0, {5});
        yol.run(200);
        CHECK(k.size() == 3 && k[2].ben == 0 && k[2].kaynak == 4);
        CHECK(yol.istatistik().rreq == rreq);
        CHECK(yol.rota(4, 0)->atlama == 4);
    }

    // Izgara 4x4: kosegen en kisa yol (6 sicrama), her duğum RREQ'yu en fazla bir kez yayar.
    {
        SimNetwork ag = topoloji_izgara(4, 4, 0.0, 1, 1);
        AodvAg yol(ag);
        std::vector<Alinan> k;
        kaydet(yol, k);
        yol.gonder(0, 15, {1});
        yol.run(200);
        CHECK(k.size() == 1);
        CHECK(yol.rota(0, 15)->atlama == 6);
        CHECK(yol.istatistik().rreq <= 16);
        CHECK(yol.istatistik().rrep == 6);
    }

    // Ulasilamayan hedef: yeniden dener, vazgecer, veri dusen sayilir, sonsuz dongu yok.
    {
        SimNetwork ag(4);
        ag.connect(0, 1, 0.0, 1, 1);
        ag.connect(1, 2, 0.0, 1, 1);  // duğum 3 izole
        AodvAg yol(ag);
        std::vector<Alinan> k;
        kaydet(yol, k);
        yol.gonder(0, 3, {1});
        yol.gonder(0, 3, {2});
        yol.run(500);
        CHECK(k.empty());
        CHECK(yol.istatistik().veri_dusen == 2);
        CHECK(ag.now() < 200);
        CHECK(yol.rota(0, 3) == nullptr);
    }

    // Baglanti kopmasi: halka 0..5, 0->3. Yol kopar, RERR rotayi siler, yeni kesif ters yonden.
    {
        SimNetwork ag(6);
        for (NodeId i = 0; i < 6; i++) ag.connect(i, (i + 1) % 6, 0.0, 1, 1);
        AodvAg yol(ag);
        std::vector<Alinan> k;
        kaydet(yol, k);

        yol.gonder(0, 3, {1});
        yol.run(200);
        CHECK(k.size() == 1);
        NodeId s = yol.rota(0, 3)->sonraki;
        NodeId ikinci = yol.rota(s, 3)->sonraki;
        ag.disconnect(ikinci, 3);

        yol.gonder(0, 3, {2});  // yolda kopuk baglantiya carpar
        yol.run(200);
        CHECK(k.size() == 1);
        CHECK(yol.istatistik().veri_dusen == 1);
        CHECK(yol.istatistik().rerr >= 1);
        CHECK(yol.rota(0, 3) == nullptr);  // RERR kaynağa ulasti

        yol.gonder(0, 3, {3});  // yeni kesif, diger yon
        yol.run(200);
        CHECK(k.size() == 2 && (k[1].veri == Bytes{3}));
        CHECK(yol.rota(0, 3)->atlama == 3);
        CHECK(yol.rota(0, 3)->sonraki != s);
    }

    // Ilk sicrama kopuksa kaynak paketi tamponlayip yeniden kesfeder (veri kaybolmaz).
    {
        SimNetwork ag(6);
        for (NodeId i = 0; i < 6; i++) ag.connect(i, (i + 1) % 6, 0.0, 1, 1);
        AodvAg yol(ag);
        std::vector<Alinan> k;
        kaydet(yol, k);
        yol.gonder(0, 3, {1});
        yol.run(200);
        NodeId s = yol.rota(0, 3)->sonraki;
        ag.disconnect(0, s);
        yol.gonder(0, 3, {2});
        yol.run(300);
        CHECK(k.size() == 2 && (k[1].veri == Bytes{2}));
        CHECK(yol.istatistik().veri_dusen == 0);
    }

    // Kendine gonderim ve bozuk/bilinmeyen mesajlar cokmeye yol acmaz.
    {
        SimNetwork ag = topoloji_cizgi(3, 0.0, 1, 1);
        AodvAg yol(ag);
        std::vector<Alinan> k;
        kaydet(yol, k);
        yol.gonder(1, 1, {7});
        CHECK(k.size() == 1 && k[0].ben == 1 && k[0].kaynak == 1);

        ag.send(0, 1, {});
        ag.send(0, 1, {99, 1, 2});
        ag.send(0, 1, {1, 0, 0});        // kesik RREQ
        ag.send(0, 1, {3, 5, 0, 1});     // RERR: 5 kayit diyor, veri yok
        ag.send(0, 1, {4, 1});           // kesik VERI
        yol.run(20);
        CHECK(k.size() == 1);
    }

    // Kayipli ag: kesif yeniden denemeleriyle sonuc veriyor, run sonlaniyor.
    {
        SimNetwork ag = topoloji_izgara(3, 3, 0.05, 1, 3);
        AodvAg yol(ag);
        std::vector<Alinan> k;
        kaydet(yol, k);
        for (int i = 0; i < 20; i++) {
            yol.gonder(0, 8, {static_cast<uint8_t>(i)});
            yol.run(200);
        }
        CHECK(k.size() > 0);
        CHECK(yol.istatistik().veri_teslim == k.size());
    }

    std::puts("test_aodv: tamam");
}
