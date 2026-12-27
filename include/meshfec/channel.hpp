#pragma once
#include <random>
#include <stdexcept>

class LossChannel{
    public:
    LossChannel(double loss,unsigned seed):
    drop_(loss),rng_(seed) {}
    bool deliver()
    {
        return !drop_(rng_); 
    }

    private:
        std::bernoulli_distribution drop_;
        std::mt19937 rng_;
};

// Gilbert-Elliott kanali: iki durumlu (iyi/kotu) Markov zinciri. Kayiplar
// bagimsiz degil, "patlama" (burst) halinde gelir.
//   iyi -> kotu olasiligi p_gb, kotu -> iyi olasiligi p_bg.
//   Iyi durumda paket kaybi yok, kotu durumda her paket duser.
class BurstChannel {
public:
    BurstChannel(double p_gb, double p_bg, unsigned seed)
        : gecis_(0.0), p_gb_(p_gb), p_bg_(p_bg), rng_(seed) {
        if (p_gb < 0 || p_gb > 1 || p_bg <= 0 || p_bg > 1)
            throw std::invalid_argument("gecersiz gecis olasiligi");
    }

    // Ortalama kayip orani ve ortalama patlama uzunlugu (paket) ile kurar.
    static BurstChannel from_avg(double kayip, double patlama, unsigned seed) {
        if (kayip < 0 || kayip >= 1 || patlama < 1)
            throw std::invalid_argument("gecersiz kayip/patlama");
        double p_bg = 1.0 / patlama;
        return BurstChannel(p_bg * kayip / (1.0 - kayip), p_bg, seed);
    }

    bool deliver() {
        bool kayip = kotu_;
        if (kotu_) kotu_ = !(gecis_(rng_) < p_bg_);
        else kotu_ = gecis_(rng_) < p_gb_;
        return !kayip;
    }

private:
    std::uniform_real_distribution<double> gecis_;
    double p_gb_, p_bg_;
    bool kotu_ = false;
    std::mt19937 rng_;
};
