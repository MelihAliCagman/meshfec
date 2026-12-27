#pragma once
// AODV (Ad hoc On-demand Distance Vector) yonlendirme, SimNetwork uzerinde.
// RFC 3561'in sade hali:
//   RREQ  hedef icin rota ara (broadcast, her duğum bir kez yayar)
//   RREP  rota bulundu (ters rota uzerinden unicast)
//   RERR  rota koptu (komsulara bildir, rotayi kullananlar gecersiz kilar)
//   VERI  yonlendirilen kullanici verisi
//
// Sade tutulanlar: rota omru (zaman asimi) yok, "precursor" listesi yok (RERR komsulara
// yayinlanir), hello mesaji yok. Baglanti kopmasi, veri iletirken SimNetwork::linked()
// ile fark edilir (link-layer geri bildirimi gibi). Kanalin sessizce dusurdugu paketler
// fark edilmez, rota kesfi ise zaman asimi + yeniden deneme ile korunur.
//
// Kullanim:
//   AodvAg yol(ag);                     // ag, yol'dan uzun yasamali olmali
//   yol.set_teslim([](NodeId ben, NodeId kaynak, const Bytes& v) { ... });
//   yol.gonder(0, 4, {1, 2, 3});
//   yol.run(200);

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "sim_network.hpp"

struct AodvRota {
    NodeId sonraki = 0;   // bir sonraki sicrama
    uint8_t atlama = 0;   // hedefe sicrama sayisi
    uint32_t seq = 0;     // hedefin bilinen sira numarasi
    bool gecerli = false;
};

struct AodvIstatistik {
    uint64_t rreq = 0;         // yayinlanan RREQ (baslatan + tekrar yayan)
    uint64_t rrep = 0;         // gonderilen RREP (her sicrama)
    uint64_t rerr = 0;         // yayinlanan RERR
    uint64_t veri_teslim = 0;  // hedefe ulasan
    uint64_t veri_dusen = 0;   // rota bulunamadi ya da yolda koptu
};

class AodvAg {
public:
    using TeslimHandler = std::function<void(NodeId ben, NodeId kaynak, const Bytes&)>;

    explicit AodvAg(SimNetwork& ag) : ag_(ag), dugumler_(ag.size()) {
        for (NodeId d = 0; d < ag.size(); d++)
            ag_.set_handler(d, [this](NodeId ben, NodeId kimden, const Bytes& b) {
                al(ben, kimden, b);
            });
    }
    AodvAg(const AodvAg&) = delete;
    AodvAg& operator=(const AodvAg&) = delete;

    void set_teslim(TeslimHandler h) { teslim_ = std::move(h); }
    const AodvIstatistik& istatistik() const { return ist_; }

    // ben'in hedef icin gecerli rotasi, yoksa nullptr.
    const AodvRota* rota(NodeId ben, NodeId hedef) const {
        auto it = dugumler_.at(ben).rotalar.find(hedef);
        return it != dugumler_[ben].rotalar.end() && it->second.gecerli ? &it->second : nullptr;
    }

    // kaynak duğumden hedefe veri yollar. Rota yoksa once kesfeder.
    void gonder(NodeId kaynak, NodeId hedef, Bytes veri) {
        if (kaynak == hedef) {
            teslim_et(hedef, kaynak, veri);
            return;
        }
        kaynaktan_gonder(kaynak, hedef, std::move(veri));
    }

    // Ag ve AODV zamanlayicilarini ilerletir; is bitince (ya da max_tick'te) durur.
    void run(uint64_t max_tick) {
        for (uint64_t i = 0; i < max_tick; i++) {
            ag_.step();
            zamanlayici();
            if (ag_.bos() && !kesif_var()) break;
        }
    }

private:
    enum Tip : uint8_t { RREQ = 1, RREP = 2, RERR = 3, VERI = 4 };
    static constexpr int MAX_DENEME = 3;
    static constexpr uint8_t VERI_TTL = 32;

    struct Kesif {
        uint64_t son = 0;  // bu tick'e kadar RREP gelmezse yeniden dene
        int deneme = 0;
        std::deque<Bytes> bekleyen;
    };
    struct Dugum {
        uint32_t seq = 0;
        uint32_t rreq_id = 0;
        std::map<NodeId, AodvRota> rotalar;
        std::set<std::pair<NodeId, uint32_t>> gorulen;  // (kaynak, rreq_id)
        std::map<NodeId, Kesif> kesifler;
    };
    using SeqListe = std::vector<std::pair<NodeId, uint32_t>>;

    // ---- tel formati (big-endian) ----
    struct Yazici {
        Bytes b;
        Yazici& u8(uint8_t v) { b.push_back(v); return *this; }
        Yazici& u16(uint16_t v) { return u8(v >> 8).u8(v); }
        Yazici& u32(uint32_t v) { return u16(v >> 16).u16(v); }
    };
    struct Okuyucu {
        const Bytes& b;
        size_t i = 0;
        bool hata = false;
        uint8_t u8() {
            if (i >= b.size()) { hata = true; return 0; }
            return b[i++];
        }
        uint16_t u16() { uint16_t h = u8(); return (h << 8) | u8(); }
        uint32_t u32() { uint32_t h = u16(); return (h << 16) | u16(); }
        Bytes kalan() {
            Bytes r(b.begin() + std::min(i, b.size()), b.end());
            i = b.size();
            return r;
        }
    };

    uint64_t bekleme() const { return 2 * ag_.size() + 2; }

    const AodvRota* gecerli_rota(NodeId ben, NodeId hedef) const { return rota(ben, hedef); }

    // Rota yeni ya da daha iyiyse gunceller.
    bool rota_guncelle(NodeId ben, NodeId hedef, NodeId sonraki, uint8_t atlama, uint32_t seq) {
        auto& r = dugumler_[ben].rotalar[hedef];
        if (!r.gecerli || seq > r.seq || (seq == r.seq && atlama < r.atlama)) {
            r = {sonraki, atlama, seq, true};
            return true;
        }
        return false;
    }

    void teslim_et(NodeId ben, NodeId kaynak, const Bytes& v) {
        ist_.veri_teslim++;
        if (teslim_) teslim_(ben, kaynak, v);
    }

    // ---- gonderim ----
    void rreq_yayinla(NodeId ben, NodeId kaynak, uint32_t id, uint32_t kaynak_seq, NodeId hedef,
                      uint32_t hedef_seq, uint8_t atlama) {
        ist_.rreq++;
        ag_.broadcast(ben, Yazici().u8(RREQ).u32(id).u16(kaynak).u32(kaynak_seq).u16(hedef)
                               .u32(hedef_seq).u8(atlama).b);
    }

    void rrep_gonder(NodeId ben, NodeId sonraki, NodeId kaynak, NodeId hedef, uint32_t hedef_seq,
                     uint8_t atlama) {
        ist_.rrep++;
        ag_.send(ben, sonraki, Yazici().u8(RREP).u16(kaynak).u16(hedef).u32(hedef_seq).u8(atlama).b);
    }

    void rerr_yayinla(NodeId ben, const SeqListe& liste) {
        if (liste.empty()) return;
        ist_.rerr++;
        Yazici y;
        y.u8(RERR).u8(static_cast<uint8_t>(liste.size()));
        for (auto& [d, s] : liste) y.u16(d).u32(s);
        ag_.broadcast(ben, y.b);
    }

    void kesif_baslat(NodeId ben, NodeId hedef) {
        Dugum& d = dugumler_[ben];
        Kesif& k = d.kesifler[hedef];
        k.deneme++;
        k.son = ag_.now() + bekleme();
        d.seq++;
        d.rreq_id++;
        d.gorulen.insert({ben, d.rreq_id});
        auto it = d.rotalar.find(hedef);
        uint32_t hedef_seq = it != d.rotalar.end() ? it->second.seq : 0;
        rreq_yayinla(ben, ben, d.rreq_id, d.seq, hedef, hedef_seq, 0);
    }

    void kaynaktan_gonder(NodeId ben, NodeId hedef, Bytes veri) {
        if (gecerli_rota(ben, hedef)) {
            veri_yolla(ben, ben, hedef, std::move(veri), VERI_TTL);
            return;
        }
        bool yeni = !dugumler_[ben].kesifler.count(hedef);
        dugumler_[ben].kesifler[hedef].bekleyen.push_back(std::move(veri));
        if (yeni) kesif_baslat(ben, hedef);
    }

    // ben'den hedefe bir sonraki sicramaya yollar; yol yoksa/koptuysa isler.
    void veri_yolla(NodeId ben, NodeId kaynak, NodeId hedef, Bytes veri, uint8_t ttl) {
        const AodvRota* r = gecerli_rota(ben, hedef);
        if (r && !ag_.linked(ben, r->sonraki)) {
            baglanti_koptu(ben, r->sonraki);
            r = nullptr;
        }
        if (!r) {
            if (ben == kaynak) {
                kaynaktan_gonder(ben, hedef, std::move(veri));  // rota gecersiz: tamponla, kesfet
            } else {
                ist_.veri_dusen++;
                auto it = dugumler_[ben].rotalar.find(hedef);
                rerr_yayinla(ben, {{hedef, it != dugumler_[ben].rotalar.end() ? it->second.seq : 0}});
            }
            return;
        }
        Yazici y;
        y.u8(VERI).u8(ttl).u16(kaynak).u16(hedef);
        y.b.insert(y.b.end(), veri.begin(), veri.end());
        ag_.send(ben, r->sonraki, std::move(y.b));
    }

    // 'sonraki' uzerinden giden tum rotalari gecersiz kilar ve RERR yayinlar.
    void baglanti_koptu(NodeId ben, NodeId sonraki) {
        SeqListe liste;
        for (auto& [hedef, r] : dugumler_[ben].rotalar)
            if (r.gecerli && r.sonraki == sonraki) {
                r.gecerli = false;
                r.seq++;
                liste.push_back({hedef, r.seq});
            }
        rerr_yayinla(ben, liste);
    }

    // ---- alim ----
    void al(NodeId ben, NodeId kimden, const Bytes& b) {
        Okuyucu o{b};
        switch (o.u8()) {
            case RREQ: {
                uint32_t id = o.u32();
                NodeId kaynak = o.u16();
                uint32_t kaynak_seq = o.u32();
                NodeId hedef = o.u16();
                uint32_t hedef_seq = o.u32();
                uint8_t atlama = o.u8();
                if (!o.hata) rreq_al(ben, kimden, id, kaynak, kaynak_seq, hedef, hedef_seq, atlama);
                break;
            }
            case RREP: {
                NodeId kaynak = o.u16();
                NodeId hedef = o.u16();
                uint32_t seq = o.u32();
                uint8_t atlama = o.u8();
                if (!o.hata) rrep_al(ben, kimden, kaynak, hedef, seq, atlama);
                break;
            }
            case RERR: {
                uint8_t n = o.u8();
                SeqListe liste;
                for (int i = 0; i < n; i++) {
                    NodeId d = o.u16();
                    uint32_t s = o.u32();
                    liste.push_back({d, s});
                }
                if (!o.hata) rerr_al(ben, kimden, liste);
                break;
            }
            case VERI: {
                uint8_t ttl = o.u8();
                NodeId kaynak = o.u16();
                NodeId hedef = o.u16();
                if (o.hata) break;
                Bytes veri = o.kalan();
                if (hedef == ben) teslim_et(ben, kaynak, veri);
                else if (ttl > 0) veri_yolla(ben, kaynak, hedef, std::move(veri), ttl - 1);
                else ist_.veri_dusen++;
                break;
            }
            default: break;  // bilinmeyen tip: yok say
        }
    }

    void rreq_al(NodeId ben, NodeId kimden, uint32_t id, NodeId kaynak, uint32_t kaynak_seq,
                 NodeId hedef, uint32_t hedef_seq, uint8_t atlama) {
        Dugum& d = dugumler_[ben];
        atlama++;
        rota_guncelle(ben, kaynak, kimden, atlama, kaynak_seq);  // ters rota
        if (!d.gorulen.insert({kaynak, id}).second) return;      // ayni RREQ'yu bir kez isle

        if (ben == hedef) {
            d.seq = std::max(d.seq, hedef_seq);
            rrep_gonder(ben, kimden, kaynak, ben, d.seq, 0);
        } else if (const AodvRota* r = gecerli_rota(ben, hedef); r && r->seq >= hedef_seq) {
            rrep_gonder(ben, kimden, kaynak, hedef, r->seq, r->atlama);  // ara duğum cevabi
        } else {
            rreq_yayinla(ben, kaynak, id, kaynak_seq, hedef, hedef_seq, atlama);
        }
    }

    void rrep_al(NodeId ben, NodeId kimden, NodeId kaynak, NodeId hedef, uint32_t seq,
                 uint8_t atlama) {
        atlama++;
        rota_guncelle(ben, hedef, kimden, atlama, seq);
        if (ben == kaynak) return;  // tamponu zamanlayici bosaltir
        if (const AodvRota* ters = gecerli_rota(ben, kaynak)) {
            if (ag_.linked(ben, ters->sonraki))
                rrep_gonder(ben, ters->sonraki, kaynak, hedef, seq, atlama);
        }
    }

    void rerr_al(NodeId ben, NodeId kimden, const SeqListe& liste) {
        SeqListe yay;
        for (auto& [hedef, seq] : liste) {
            auto it = dugumler_[ben].rotalar.find(hedef);
            if (it == dugumler_[ben].rotalar.end()) continue;
            AodvRota& r = it->second;
            if (r.gecerli && r.sonraki == kimden) {
                r.gecerli = false;
                r.seq = std::max(r.seq, seq);
                yay.push_back({hedef, r.seq});
            }
        }
        rerr_yayinla(ben, yay);
    }

    // ---- zamanlayici: rota bulununca tamponu bosalt, sure dolunca yeniden dene / vazgec ----
    bool kesif_var() const {
        for (const Dugum& d : dugumler_)
            if (!d.kesifler.empty()) return true;
        return false;
    }

    void zamanlayici() {
        for (NodeId ben = 0; ben < dugumler_.size(); ben++) {
            std::vector<NodeId> hedefler;
            for (auto& [hedef, k] : dugumler_[ben].kesifler) hedefler.push_back(hedef);
            for (NodeId hedef : hedefler) {
                Kesif& k = dugumler_[ben].kesifler[hedef];
                if (gecerli_rota(ben, hedef)) {
                    std::deque<Bytes> paketler = std::move(k.bekleyen);
                    dugumler_[ben].kesifler.erase(hedef);
                    for (Bytes& p : paketler) veri_yolla(ben, ben, hedef, std::move(p), VERI_TTL);
                } else if (ag_.now() >= k.son) {
                    if (k.deneme >= MAX_DENEME) {
                        ist_.veri_dusen += k.bekleyen.size();
                        dugumler_[ben].kesifler.erase(hedef);
                    } else {
                        kesif_baslat(ben, hedef);
                    }
                }
            }
        }
    }

    SimNetwork& ag_;
    std::vector<Dugum> dugumler_;
    TeslimHandler teslim_;
    AodvIstatistik ist_;
};
