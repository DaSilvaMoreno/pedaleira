#pragma once
// Utilitários de DSP em C++ puro: sem alocação na thread de áudio.
#include <cmath>
#include <vector>
#include <algorithm>
#include <cstring>

namespace ped
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

inline float dbToGain (float db)    { return db <= -96.0f ? 0.0f : std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)     { return g <= 1.0e-5f ? -100.0f : 20.0f * std::log10 (g); }
inline float clampf (float v, float lo, float hi) { return std::min (hi, std::max (lo, v)); }

// Coeficiente de um filtro de 1 polo para um tempo (ms) até ~63%.
inline float timeCoef (float ms, double sr)
{
    if (ms <= 0.0f) return 0.0f;
    return std::exp (-1.0f / (0.001f * ms * (float) sr));
}

// Suaviza parâmetros para evitar estalos (zipper noise).
struct Smoothed
{
    float current = 0.0f, target = 0.0f, coef = 0.0f;
    void prepare (double sr, float ms = 20.0f) { coef = timeCoef (ms, sr); }
    void setTarget (float t) { target = t; }
    void snap (float v) { current = target = v; }
    inline float next() { current = target + (current - target) * coef; return current; }
};

// Biquad (fórmulas do "Audio EQ Cookbook", RBJ). Forma direta transposta II.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0.0f; }

    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setNormalised (float B0, float B1, float B2, float A0, float A1, float A2)
    {
        const float inv = 1.0f / A0;
        b0 = B0 * inv; b1 = B1 * inv; b2 = B2 * inv; a1 = A1 * inv; a2 = A2 * inv;
    }

    void lowPass (double sr, float f, float q = 0.7071f)
    {
        const float w = kTwoPi * clampf (f, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float c = std::cos (w), al = std::sin (w) / (2.0f * q);
        setNormalised ((1 - c) * 0.5f, 1 - c, (1 - c) * 0.5f, 1 + al, -2 * c, 1 - al);
    }
    void highPass (double sr, float f, float q = 0.7071f)
    {
        const float w = kTwoPi * clampf (f, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float c = std::cos (w), al = std::sin (w) / (2.0f * q);
        setNormalised ((1 + c) * 0.5f, -(1 + c), (1 + c) * 0.5f, 1 + al, -2 * c, 1 - al);
    }
    // passa-faixa com ganho 0 dB no pico (wah)
    void bandPass (double sr, float f, float q)
    {
        const float w = kTwoPi * clampf (f, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float c = std::cos (w), al = std::sin (w) / (2.0f * q);
        setNormalised (al, 0.0f, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak (double sr, float f, float q, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * clampf (f, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float c = std::cos (w), al = std::sin (w) / (2.0f * q);
        setNormalised (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (double sr, float f, float gainDb, float q = 0.7071f)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * clampf (f, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float c = std::cos (w), al = std::sin (w) / (2.0f * q), s = 2 * std::sqrt (A) * al;
        setNormalised (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
                       (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }
    void highShelf (double sr, float f, float gainDb, float q = 0.7071f)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * clampf (f, 10.0f, 0.49f * (float) sr) / (float) sr;
        const float c = std::cos (w), al = std::sin (w) / (2.0f * q), s = 2 * std::sqrt (A) * al;
        setNormalised (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
                       (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }
};

// Filtro de 1 polo (passa-baixa), barato, para tons e detectores.
struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void setCutoff (double sr, float f) { a = std::exp (-kTwoPi * f / (float) sr); }
    void reset() { z = 0.0f; }
    inline float lp (float x) { z = x + (z - x) * a; return z; }
    inline float hp (float x) { return x - lp (x); }
};

// Linha de atraso circular com leitura fracionária (interpolação cúbica Hermite).
struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }

    // atraso em amostras (>= 1); lê relativo à última amostra escrita
    inline float read (float delay) const
    {
        const float pos = (float) w - 1.0f - delay;
        const int   i   = (int) std::floor (pos);
        const float f   = pos - (float) i;
        const float y0 = buf[(size_t) ((i - 1) & mask)], y1 = buf[(size_t) (i & mask)];
        const float y2 = buf[(size_t) ((i + 1) & mask)], y3 = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    inline float readInt (int delay) const { return buf[(size_t) ((w - 1 - delay) & mask)]; }
};

// Oscilador de baixa frequência (LFO).
struct Lfo
{
    float phase = 0.0f, inc = 0.0f;
    void setRate (double sr, float hz) { inc = hz / (float) sr; }
    void reset (float p = 0.0f) { phase = p; }
    inline float sine()     { const float v = std::sin (kTwoPi * phase); advance(); return v; }
    inline float triangle() { const float v = 4.0f * std::fabs (phase - 0.5f) - 1.0f; advance(); return v; }
    inline void advance()   { phase += inc; if (phase >= 1.0f) phase -= 1.0f; }
};
} // namespace ped
