#pragma once
// MAEL76 compressor core v2, fitted to ~500 measurements of the reference plugin. Pure C++, no JUCE dependency.
//  input knob  -> gain (table) -> detector + static law (table) -> three parallel gain-reduction stages
//  gain reduction applied between a pre-GR and a post-GR distortion node, then output gain (table) and a 0 dBFS clip.
#include <algorithm>
#include <cmath>
#include "DspData.h"

namespace mael76
{
inline double interpTable (const double* xs, const double* ys, int n, double x)
{
    if (x <= xs[0]) return ys[0];
    if (x >= xs[n - 1]) return ys[n - 1];
    int i = 1;
    while (xs[i] < x) ++i;
    const double f = (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
    return ys[i - 1] * (1.0 - f) + ys[i] * f;
}
inline double inputGainDb (double v)  { return interpTable (data::kInV, data::kInDb, 41, v); }
inline double outputGainDb (double v) { return interpTable (data::kOutV, data::kOutDb, 41, v) - interpTable (data::kOutV, data::kOutDb, 41, 0.5); }
inline double knobLnTau (const double* t, double k)
{
    k = std::clamp (k, 1.0, 7.0);
    const int i = std::min ((int) k, 6);
    const double f = k - i;
    return t[i - 1] * (1.0 - f) + t[i] * f;
}

class Compressor
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { x[0] = x[1] = x[2] = 0.0; env = 1e-9; lastGr = 0.0; }

    // ratioIdx 0..3 = 4, 8, 12, 20; attack/release knob positions 1..7; input/output knobs normalised 0..1
    void setParams (int ratioIdx, double attack, double release, double inputV, double outputV)
    {
        ratioIdx = std::clamp (ratioIdx, 0, 3);
        static const double* tabs[4] = { data::kTab4, data::kTab8, data::kTab12, data::kTab20 };
        tab = tabs[ratioIdx];
        const double fa = data::kScaleA[ratioIdx], fr = data::kScaleR[ratioIdx];
        const double tauA[3] = { std::exp (knobLnTau (data::kLtAf, attack) + fa), std::exp (data::k_lt_am + fa), std::exp (data::k_lt_as) };
        const double tauR[3] = { std::exp (knobLnTau (data::kLtRf, release) + fr), std::exp (data::k_lt_rm + fr), std::exp (data::k_lt_rs + fr) };
        for (int j = 0; j < 3; ++j) { aA[j] = 1.0 - std::exp (-1.0 / (sr * tauA[j])); rR[j] = 1.0 / (sr * tauR[j]); }
        det = std::exp (-1.0 / (sr * data::k_det_decay));
        adet = 1.0 - std::exp (-1.0 / (sr * data::k_det_att));
        gL = std::pow (10.0, inputGainDb (inputV) / 20.0);
        gO = std::pow (10.0, outputGainDb (outputV) / 20.0);
    }

    // Stereo-linked: both channels share one detector and one gain reduction.
    void processFrame (double& l, double& r)
    {
        const double ul = l * gL, ur = r * gL;
        const double ab = std::max (std::abs (ul), std::abs (ur));
        env = ab > env ? env + adet * (ab - env) : env * det;
        const double L = 20.0 * std::log10 (env + 1e-12) + data::k_det_off;
        const double T = lookup (L);
        double sm = data::k_s_m + data::k_s_m1 * T / 30.0, ss = data::k_s_s + data::k_s_s1 * T / 30.0;
        sm = std::max (sm, 0.0); ss = std::max (ss, 0.0);
        if (sm + ss > 1.0) { const double q = sm + ss; sm /= q; ss /= q; }
        const double sh[3] = { 1.0 - sm - ss, sm, ss };
        double gr = x[0] + x[1] + x[2];
        const double slow = 1.0 + data::k_beta * gr / 30.0;
        for (int j = 0; j < 3; ++j)
        {
            const double tg = T * sh[j];
            const double rate = tg > x[j] ? aA[j] : 1.0 - std::exp (-rR[j] / slow);
            x[j] += rate * (tg - x[j]);
        }
        gr = x[0] + x[1] + x[2];
        const double g = std::exp (-gr * 0.11512925464970229);
        l = shape (ul, g);
        r = shape (ur, g);
        lastGr = gr;
    }

    double getGainReductionDb() const { return lastGr; }

private:
    double shape (double u, double g) const
    {
        const double v = u + data::kB2 * u * u + data::kB3 * u * u * u;   // before the gain reduction
        double z = v * g;
        z = z + data::kA2 * z * z + data::kA3 * z * z * z;                // after it
        z *= gO;
        return std::clamp (z, -1.0, 1.0);                                 // the reference clips at 0 dBFS
    }
    double lookup (double L) const
    {
        const int n = data::kTabN;
        const double xi = (L - data::kL0) / data::kDL;
        if (xi <= 0.0) return 0.0;
        if (xi >= n - 1) return tab[n - 1] + (tab[n - 1] - tab[n - 9]) / 8.0 * (xi - (n - 1));
        const int i = (int) xi;
        const double f = xi - i;
        return tab[i] * (1.0 - f) + tab[i + 1] * f;
    }

    double sr = 48000.0, gL = 1.0, gO = 1.0, env = 1e-9, det = 0.0, adet = 1.0, lastGr = 0.0;
    double x[3] = { 0, 0, 0 }, aA[3] = { 0, 0, 0 }, rR[3] = { 0, 0, 0 };
    const double* tab = data::kTab4;
};
} // namespace mael76
