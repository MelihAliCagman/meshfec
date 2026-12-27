#include <vector>

#include "check.hpp"
#include "meshfec/sim_network.hpp"

int main() {
    // Temel gonderim: 1 tick gecikme, dogru gonderen.
    {
        SimNetwork ag(2);
        ag.connect(0, 1, 0.0, 1, 1);
        NodeId kimden = 99;
        Bytes alinan;
        uint64_t zaman = 0;
        ag.set_handler(1, [&](NodeId ben, NodeId k, const Bytes& b) {
            CHECK(ben == 1);
            kimden = k;
            alinan = b;
            zaman = ag.now();
        });
        ag.send(0, 1, {1, 2, 3});
        CHECK(alinan.empty());  // step'ten once teslim yok
        ag.run(10);
        CHECK(kimden == 0);
        CHECK((alinan == Bytes{1, 2, 3}));
        CHECK(zaman == 1);
    }

    // Cok sicrama: cizgi 0-1-2-3, her duğum mesaji ileri atar -> 3 tick.
    {
        SimNetwork ag = topoloji_cizgi(4, 0.0, 1, 1);
        uint64_t varis = 0;
        for (NodeId d = 1; d < 3; d++)
            ag.set_handler(d, [&ag](NodeId ben, NodeId, const Bytes& b) { ag.send(ben, ben + 1, b); });
        ag.set_handler(3, [&](NodeId, NodeId, const Bytes&) { varis = ag.now(); });
        ag.send(0, 1, {7});
        ag.run(100);
        CHECK(varis == 3);
        CHECK(ag.istatistik().teslim == 3);
    }

    // Komsu olmayana gonderim hata verir; tekrar baglanti ve gecersiz duğum de.
    {
        SimNetwork ag = topoloji_cizgi(3, 0.0, 1, 1);
        CHECK_THROWS(ag.send(0, 2, {1}), std::invalid_argument);
        CHECK_THROWS(ag.connect(0, 1, 0.0, 1, 1), std::invalid_argument);
        CHECK_THROWS(ag.connect(0, 0, 0.0, 1, 1), std::invalid_argument);
        CHECK_THROWS(ag.connect(0, 9, 0.0, 1, 1), std::invalid_argument);
    }

    // Izgara komsuluklari: 3x3'te kose 2, kenar 3, orta 4.
    {
        SimNetwork ag = topoloji_izgara(3, 3, 0.0, 1, 1);
        CHECK(ag.size() == 9);
        CHECK(ag.neighbors(0).size() == 2);
        CHECK(ag.neighbors(1).size() == 3);
        CHECK(ag.neighbors(4).size() == 4);
        CHECK(ag.linked(4, 5) && ag.linked(5, 4));
        CHECK(!ag.linked(0, 4));
    }

    // Broadcast sadece komsulara gider.
    {
        SimNetwork ag = topoloji_izgara(3, 3, 0.0, 1, 1);
        std::vector<int> alan(9, 0);
        for (NodeId d = 0; d < 9; d++)
            ag.set_handler(d, [&](NodeId ben, NodeId, const Bytes&) { alan[ben]++; });
        ag.broadcast(4, {1});
        ag.run(10);
        for (NodeId d : {1, 3, 5, 7}) CHECK(alan[d] == 1);
        for (NodeId d : {0, 2, 4, 6, 8}) CHECK(alan[d] == 0);
    }

    // Kayip orani istatistikte tutmali; gonderilen = dusen + teslim.
    {
        SimNetwork ag(2);
        ag.connect(0, 1, 0.2, 5, 42);
        ag.set_handler(1, [](NodeId, NodeId, const Bytes&) {});
        for (int i = 0; i < 20000; i++) ag.send(0, 1, {1});
        ag.run(10);
        const AgIstatistik& s = ag.istatistik();
        CHECK(s.gonderilen == 20000);
        CHECK(s.dusen + s.teslim == s.gonderilen);
        double oran = double(s.dusen) / s.gonderilen;
        CHECK(oran > 0.17 && oran < 0.23);
    }

    // Ayni seed ayni sonuc, her yon bagimsiz kanal.
    {
        auto olc = [](unsigned seed) {
            SimNetwork ag(2);
            ag.connect(0, 1, 0.3, 4, seed);
            for (int i = 0; i < 2000; i++) {
                ag.send(0, 1, {1});
                ag.send(1, 0, {1});
            }
            return ag.istatistik().dusen;
        };
        CHECK(olc(5) == olc(5));
        CHECK(olc(5) != olc(6));
    }

    std::puts("test_sim_network: tamam");
}
