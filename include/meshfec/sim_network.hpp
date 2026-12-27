#pragma once
// Simule mesh ag (tek surecte). Duğumler, komsuluk grafigi ve her baglantida
// kayipli kanal (BurstChannel). Zaman "tick" ile ilerler: bir baglantidan gecis
// 1 tick surer. Ayni seed ile sonuclar tekrarlanabilir.
//
// Kullanim:
//   SimNetwork ag(4);
//   ag.connect(0, 1, 0.1, 5, seed);       // cift yonlu, her yon ayri kanal
//   ag.set_handler(1, [&](NodeId ben, NodeId kimden, const Bytes& b) { ... });
//   ag.send(0, 1, {1, 2, 3});
//   ag.run(100);

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>

#include "channel.hpp"

using Bytes = std::vector<uint8_t>;
using NodeId = uint16_t;

struct AgIstatistik {
    uint64_t gonderilen = 0;  // kanala verilen paket (broadcast komsu basina sayilir)
    uint64_t dusen = 0;       // kanalin dusurdugu
    uint64_t teslim = 0;      // alici handler'ina ulasan
};

class SimNetwork {
public:
    using Handler = std::function<void(NodeId ben, NodeId kimden, const Bytes&)>;

    explicit SimNetwork(size_t n) : komsu_(n), handler_(n) {}

    size_t size() const { return komsu_.size(); }
    uint64_t now() const { return now_; }
    const AgIstatistik& istatistik() const { return ist_; }
    const std::vector<NodeId>& neighbors(NodeId d) const { return komsu_.at(d); }
    bool linked(NodeId a, NodeId b) const { return kanallar_.count({a, b}) > 0; }

    // Iki duğum arasina cift yonlu baglanti. Her yonun kanali ayri seed alir.
    void connect(NodeId a, NodeId b, double kayip, double patlama, unsigned seed) {
        if (a == b || a >= size() || b >= size()) throw std::invalid_argument("gecersiz duğum");
        if (linked(a, b)) throw std::invalid_argument("baglanti zaten var");
        kanallar_.emplace(std::make_pair(a, b),
                          BurstChannel::from_avg(kayip, patlama, seed + a * 65537u + b));
        kanallar_.emplace(std::make_pair(b, a),
                          BurstChannel::from_avg(kayip, patlama, seed + b * 65537u + a));
        komsu_[a].push_back(b);
        komsu_[b].push_back(a);
    }

    // Baglantiyi (iki yon) kopar. Yoldaki mesajlar yine de teslim edilir.
    void disconnect(NodeId a, NodeId b) {
        if (!linked(a, b)) throw std::invalid_argument("baglanti yok");
        kanallar_.erase({a, b});
        kanallar_.erase({b, a});
        auto sil = [](std::vector<NodeId>& v, NodeId x) { v.erase(std::find(v.begin(), v.end(), x)); };
        sil(komsu_[a], b);
        sil(komsu_[b], a);
    }

    // Teslim bekleyen mesaj yoksa true.
    bool bos() const { return kuyruk_.empty(); }

    void set_handler(NodeId d, Handler h) { handler_.at(d) = std::move(h); }

    // Dogrudan komsuya gonderim. Komsu degilse invalid_argument.
    void send(NodeId from, NodeId to, Bytes b) {
        auto it = kanallar_.find({from, to});
        if (it == kanallar_.end()) throw std::invalid_argument("duğumler komsu degil");
        ist_.gonderilen++;
        if (!it->second.deliver()) {
            ist_.dusen++;
            return;
        }
        kuyruk_[now_ + 1].push_back({from, to, std::move(b)});
    }

    // Tum komsulara gonderim; her komsu icin kanal ayri karar verir.
    void broadcast(NodeId from, const Bytes& b) {
        for (NodeId n : komsu_.at(from)) send(from, n, b);
    }

    // Zamani 1 tick ilerletir ve o tick'e dusen mesajlari teslim eder.
    // Bekleyen mesaj kaldiysa true.
    bool step() {
        now_++;
        auto it = kuyruk_.find(now_);
        if (it != kuyruk_.end()) {
            std::vector<Mesaj> bu = std::move(it->second);
            kuyruk_.erase(it);
            for (Mesaj& m : bu) {
                ist_.teslim++;
                if (handler_[m.to]) handler_[m.to](m.to, m.from, m.veri);
            }
        }
        return !kuyruk_.empty();
    }

    // Kuyruk bosalana ya da en fazla max_tick ilerleyene kadar calisir.
    void run(uint64_t max_tick) {
        for (uint64_t i = 0; i < max_tick; i++)
            if (!step()) break;
    }

private:
    struct Mesaj {
        NodeId from, to;
        Bytes veri;
    };

    std::vector<std::vector<NodeId>> komsu_;
    std::vector<Handler> handler_;
    std::map<std::pair<NodeId, NodeId>, BurstChannel> kanallar_;
    std::map<uint64_t, std::vector<Mesaj>> kuyruk_;
    uint64_t now_ = 0;
    AgIstatistik ist_;
};

// Hazir topolojiler: tum baglantilar ayni kayip/patlama ile.
inline SimNetwork topoloji_cizgi(size_t n, double kayip, double patlama, unsigned seed) {
    SimNetwork ag(n);
    for (size_t i = 0; i + 1 < n; i++) ag.connect(i, i + 1, kayip, patlama, seed);
    return ag;
}

inline SimNetwork topoloji_izgara(size_t en, size_t boy, double kayip, double patlama,
                                  unsigned seed) {
    SimNetwork ag(en * boy);
    for (size_t y = 0; y < boy; y++)
        for (size_t x = 0; x < en; x++) {
            NodeId d = y * en + x;
            if (x + 1 < en) ag.connect(d, d + 1, kayip, patlama, seed);
            if (y + 1 < boy) ag.connect(d, d + en, kayip, patlama, seed);
        }
    return ag;
}
