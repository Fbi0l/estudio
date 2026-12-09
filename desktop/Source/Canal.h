// Stumix Desktop: canal da faixa (gate, EQ, compressor) e medidor de loudness (BS.1770).
// Copyright (C) 2026 Fbiol. Licença GPLv3 (ver LICENSE na raiz do repositório).
//
// As MESMAS contas do index.html (classes Biquad, Canal e KMedidor). Mudou lá, muda aqui:
// assim a faixa soa igual no navegador, no celular e no PC. Sem JUCE aqui dentro (só C++ puro),
// para dar para conferir com o JavaScript amostra por amostra.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace stumix
{
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z[2][2] {};
    void reset() { z[0][0] = z[0][1] = z[1][0] = z[1][1] = 0; }

    // fórmulas do RBJ, iguais às do BiquadFilterNode (shelf com S = 1)
    // tipo: 'h' passa-altas, 'p' pico, 'l' shelf de graves, 's' shelf de agudos
    Biquad& set (char tipo, double f, double sr, double g, double q)
    {
        f = std::min (std::max (f, 10.0), sr * 0.45);
        const double pi = 3.14159265358979323846;
        const double w = 2 * pi * f / sr, cs = std::cos (w), sn = std::sin (w), A = std::pow (10.0, g / 40.0);
        double B0, B1, B2, A0, A1, A2;
        if (tipo == 'h')      { const double al = sn / (2 * q); B0 = (1 + cs) / 2; B1 = -(1 + cs); B2 = (1 + cs) / 2; A0 = 1 + al; A1 = -2 * cs; A2 = 1 - al; }
        else if (tipo == 'p') { const double al = sn / (2 * q); B0 = 1 + al * A; B1 = -2 * cs; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cs; A2 = 1 - al / A; }
        else
        {
            const double al = sn / 2 * std::sqrt (2.0), s = 2 * std::sqrt (A) * al;
            if (tipo == 'l') { B0 = A * ((A + 1) - (A - 1) * cs + s); B1 = 2 * A * ((A - 1) - (A + 1) * cs); B2 = A * ((A + 1) - (A - 1) * cs - s); A0 = (A + 1) + (A - 1) * cs + s; A1 = -2 * ((A - 1) + (A + 1) * cs); A2 = (A + 1) + (A - 1) * cs - s; }
            else             { B0 = A * ((A + 1) + (A - 1) * cs + s); B1 = -2 * A * ((A - 1) + (A + 1) * cs); B2 = A * ((A + 1) + (A - 1) * cs - s); A0 = (A + 1) - (A - 1) * cs + s; A1 = 2 * ((A - 1) - (A + 1) * cs); A2 = (A + 1) - (A - 1) * cs - s; }
        }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
        return *this;
    }
    double run (int c, double x)
    {
        auto& s = z[c];
        const double y = b0 * x + s[0];
        s[0] = b1 * x - a1 * y + s[1];
        s[1] = b2 * x - a2 * y;
        return y;
    }
};

struct ParamCanal
{
    bool ligado = false;
    bool gateOn = false;  double gateThr = -50, gateRed = -30;
    double hpf = 0, low = 0, mid = 0, pres = 0, high = 0;
    bool compOn = false;  double thr = -20, ratio = 3, atk = 6, rel = 180, mk = 0, mix = 100, sc = 0;
};

class Canal
{
public:
    void preparar (double taxa) { sr = taxa > 0 ? taxa : 48000.0; config (p); reset(); }
    void reset() { env = 0; gg = 1; hold = 0; cg = 0; grMin = 0; for (auto& b : eq) b.reset(); scf.reset(); }
    const ParamCanal& param() const { return p; }
    bool ativo() const { return p.ligado; }
    double grMin = 0;   // maior redução do compressor (dB, negativo) desde o último reset

    void config (const ParamCanal& n)
    {
        p = n;
        auto k = [this] (double t) { return std::exp (-1.0 / (std::max (t, 0.0001) * sr)); };
        eq[0].set ('h', p.hpf > 0 ? p.hpf : 20, sr, 0, 0.7071);
        eq[1].set ('l', 120, sr, p.low, 0);
        eq[2].set ('p', 450, sr, p.mid, 0.9);
        eq[3].set ('p', 3200, sr, p.pres, 1);
        eq[4].set ('s', 9000, sr, p.high, 0);
        usa[0] = p.hpf > 0; usa[1] = p.low != 0; usa[2] = p.mid != 0; usa[3] = p.pres != 0; usa[4] = p.high != 0;
        scf.set ('h', p.sc > 0 ? p.sc : 20, sr, 0, 0.7071);
        gthr = std::pow (10.0, p.gateThr / 20); gfl = std::pow (10.0, p.gateRed / 20);
        ea = k (0.002); er = k (0.12); ga = k (0.004); gr = k (0.15); gh = (int) std::lround (0.1 * sr);
        ca = k (p.atk / 1000); cr = k (p.rel / 1000); mixv = std::min (1.0, std::max (0.0, p.mix / 100));
    }

    // L e R no lugar (R pode ser nullptr = mono)
    void processa (float* L, float* R, int n)
    {
        if (! p.ligado) return;
        const bool sc = p.sc > 0;
        const double T = p.thr, Ra = std::max (1.0, p.ratio), W = 6;
        for (int i = 0; i < n; ++i)
        {
            double l = L[i], r = R != nullptr ? R[i] : l;
            if (p.gateOn)
            {
                const double m = std::max (std::abs (l), std::abs (r));
                env = m > env ? ea * env + (1 - ea) * m : er * env + (1 - er) * m;
                double t;
                if (env > gthr) { t = 1; hold = gh; }
                else if (hold > 0) { --hold; t = 1; }
                else t = gfl;
                gg = t > gg ? ga * gg + (1 - ga) * t : gr * gg + (1 - gr) * t;
                l *= gg; r *= gg;
            }
            for (int b = 0; b < 5; ++b)
                if (usa[b]) { l = eq[b].run (0, l); if (R != nullptr) r = eq[b].run (1, r); }
            if (p.compOn)
            {
                const double dl = sc ? scf.run (0, l) : l;
                const double dr = R != nullptr ? (sc ? scf.run (1, r) : r) : dl;
                const double m = std::max (std::abs (dl), std::abs (dr)), x = 20 * std::log10 (m + 1e-12), o = x - T;
                double y;
                if (2 * o < -W) y = x;
                else if (2 * o <= W) { const double u = o + W / 2; y = x + (1 / Ra - 1) * u * u / (2 * W); }
                else y = T + o / Ra;
                const double t = y - x;
                cg = t < cg ? ca * cg + (1 - ca) * t : cr * cg + (1 - cr) * t;
                if (cg < grMin) grMin = cg;
                const double g = std::pow (10.0, (cg + p.mk) / 20), a = 1 - mixv, b = mixv * g;
                l = l * a + l * b; r = r * a + r * b;
            }
            L[i] = (float) l;
            if (R != nullptr) R[i] = (float) r;
        }
    }

private:
    double sr = 48000;
    ParamCanal p;
    Biquad eq[5], scf;
    bool usa[5] {};
    double gthr = 0, gfl = 0, ea = 0, er = 0, ga = 0, gr = 0, ca = 0, cr = 0, mixv = 1;
    int gh = 0, hold = 0;
    double env = 0, gg = 1, cg = 0;
};

// Loudness ao vivo (ITU BS.1770): filtro K e a energia média de cada 100 ms (soma dos canais).
class KMedidor
{
public:
    void preparar (double taxa)
    {
        sr = taxa > 0 ? taxa : 48000.0;
        const double pi = 3.14159265358979323846;
        double K = std::tan (pi * 1681.974450955533 / sr);
        const double Vh = std::pow (10.0, 3.999843853973347 / 20), Vb = std::pow (Vh, 0.4996667741545416), Q1 = 0.7071752369554196;
        double a0 = 1 + K / Q1 + K * K;
        f1.b0 = (Vh + Vb * K / Q1 + K * K) / a0; f1.b1 = 2 * (K * K - Vh) / a0; f1.b2 = (Vh - Vb * K / Q1 + K * K) / a0;
        f1.a1 = 2 * (K * K - 1) / a0; f1.a2 = (1 - K / Q1 + K * K) / a0;
        K = std::tan (pi * 38.13547087602444 / sr);
        const double Q2 = 0.5003270373238773;
        a0 = 1 + K / Q2 + K * K;
        f2.b0 = 1; f2.b1 = -2; f2.b2 = 1; f2.a1 = 2 * (K * K - 1) / a0; f2.a2 = (1 - K / Q2 + K * K) / a0;
        passo = (int) std::lround (0.1 * sr);
        reset();
    }
    void reset() { f1.reset(); f2.reset(); s = 0; n = 0; }

    // chama aoBloco (energia) a cada 100 ms; pico é o maior valor absoluto visto
    template <typename F>
    void processa (const float* L, const float* R, int qtd, float& pico, F&& aoBloco)
    {
        for (int i = 0; i < qtd; ++i)
        {
            const double l = L[i], r = R != nullptr ? R[i] : l;
            pico = std::max (pico, (float) std::max (std::abs (l), std::abs (r)));
            const double kl = f2.run (0, f1.run (0, l)), kr = f2.run (1, f1.run (1, r));
            s += kl * kl + kr * kr;
            if (++n == passo) { aoBloco ((float) (s / n)); s = 0; n = 0; }
        }
    }

private:
    double sr = 48000, s = 0;
    int passo = 4800, n = 0;
    Biquad f1, f2;
};
} // namespace stumix
