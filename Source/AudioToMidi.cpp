#include "AudioToMidi.h"
#include "Text.h"
#include "AudioDecodeWin.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <array>
#include <complex>
#include <algorithm>
#include <numeric>
#include <mutex>
#include <onnxruntime_c_api.h>
#include "BinaryData.h"


namespace AudioToMidi
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;
}

// ============================================================================
// Audio
// ============================================================================

bool loadMono (const juce::File& file, std::vector<float>& out, double& sampleRate, juce::String& error)
{
    out.clear();
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    if (std::unique_ptr<juce::AudioFormatReader> reader { formats.createReaderFor (file) })
    {
        const auto length = (juce::int64) reader->lengthInSamples;
        if (length <= 0) { error = U ("el audio está vacío"); return false; }
        if (length > (juce::int64) (reader->sampleRate * 60.0 * 20.0)) { error = U ("el audio dura más de 20 minutos"); return false; }
        const int channels = juce::jmax (1, (int) reader->numChannels);
        juce::AudioBuffer<float> buffer (channels, (int) length);
        reader->read (&buffer, 0, (int) length, 0, true, true);
        out.assign ((size_t) length, 0.0f);
        for (int c = 0; c < channels; ++c)
        {
            auto* d = buffer.getReadPointer (c);
            for (juce::int64 i = 0; i < length; ++i) out[(size_t) i] += d[i] / (float) channels;
        }
        sampleRate = reader->sampleRate;
        return true;
    }
   #if JUCE_WINDOWS
    std::string why;
    if (decodeWithMediaFoundation (file.getFullPathName().toWideCharPointer(), out, sampleRate, why) && ! out.empty())
        return true;
    error = U ("no se pudo leer ") + file.getFileName() + (why.empty() ? juce::String() : U (" (") + juce::String (why) + U (")"));
   #else
    error = U ("formato de audio no soportado (usa wav, aiff, flac, ogg o mp3)");
   #endif
    return false;
}

// Remuestreo con sinc enventanada (Blackman) y corte en la mitad de la frecuencia menor: sin aliasing.
// El núcleo se precalcula en una tabla (512 posiciones por muestra) para que sea rápido.
std::vector<float> resample (const std::vector<float>& in, double fromRate, double toRate)
{
    if (in.empty() || fromRate <= 0 || toRate <= 0) return {};
    if (std::abs (fromRate - toRate) < 1.0e-6) return in;
    const double ratio = fromRate / toRate;                           // muestras de entrada por muestra de salida
    const double cutoff = 0.5 * std::min (1.0, 1.0 / ratio) * 0.97;   // en ciclos por muestra de entrada
    const int half = (int) std::ceil (16.0 / (2.0 * cutoff));         // 16 pasos por cero a cada lado
    constexpr int res = 512;
    std::vector<float> table ((size_t) (half + 1) * res + 2);
    for (size_t i = 0; i < table.size(); ++i)
    {
        const double x = (double) i / res;
        const double w = x >= half + 1 ? 0.0 : 0.42 + 0.5 * std::cos (kPi * x / (half + 1)) + 0.08 * std::cos (2.0 * kPi * x / (half + 1));
        const double arg = 2.0 * cutoff * x;
        const double sinc = arg < 1.0e-9 ? 1.0 : std::sin (kPi * arg) / (kPi * arg);
        table[i] = (float) (2.0 * cutoff * sinc * w);
    }
    auto kernel = [&] (double x)
    {
        const double p = std::abs (x) * res;
        const size_t i = (size_t) p;
        const float frac = (float) (p - (double) i);
        return table[i] + frac * (table[i + 1] - table[i]);
    };
    const size_t outLen = (size_t) std::floor ((double) in.size() / ratio);
    std::vector<float> out (outLen);
    const int n = (int) in.size();
    for (size_t o = 0; o < outLen; ++o)
    {
        const double centre = (double) o * ratio;
        const int base = (int) std::floor (centre);
        float acc = 0.0f, norm = 0.0f;
        for (int i = base - half + 1; i <= base + half; ++i)
        {
            const float k = kernel ((double) i - centre);
            norm += k;
            if (i >= 0 && i < n) acc += k * in[(size_t) i];
        }
        out[o] = norm != 0.0f ? acc / norm : 0.0f;
    }
    return out;
}

// ============================================================================
// Ataques por bandas (STFT de 2048 puntos, salto de 128 a 44,1 kHz)
// ============================================================================

namespace
{
    // FFT radix 2 con tablas precalculadas (inversión de bits y giros).
    struct Fft
    {
        explicit Fft (size_t size) : n (size), rev (size), tw (size / 2)
        {
            for (size_t i = 0, j = 0; i < n; ++i)
            {
                rev[i] = j;
                size_t bit = n >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
            }
            for (size_t k = 0; k < n / 2; ++k)
                tw[k] = { (float) std::cos (-2.0 * kPi * (double) k / (double) n), (float) std::sin (-2.0 * kPi * (double) k / (double) n) };
        }
        void run (std::vector<std::complex<float>>& a) const
        {
            for (size_t i = 0; i < n; ++i) if (i < rev[i]) std::swap (a[i], a[rev[i]]);
            for (size_t len = 2; len <= n; len <<= 1)
            {
                const size_t step = n / len, h = len / 2;
                for (size_t i = 0; i < n; i += len)
                    for (size_t k = 0; k < h; ++k)
                    {
                        // Producto complejo a mano: std::complex comprueba NaN y es mucho más lento.
                        const auto u = a[i + k], x = a[i + k + h], w = tw[k * step];
                        const std::complex<float> v (x.real() * w.real() - x.imag() * w.imag(), x.real() * w.imag() + x.imag() * w.real());
                        a[i + k] = { u.real() + v.real(), u.imag() + v.imag() };
                        a[i + k + h] = { u.real() - v.real(), u.imag() - v.imag() };
                    }
            }
        }
        size_t n;
        std::vector<size_t> rev;
        std::vector<std::complex<float>> tw;
    };

    float medianOf (std::vector<float> v)
    {
        if (v.empty()) return 0.0f;
        auto mid = v.begin() + (long) v.size() / 2;
        std::nth_element (v.begin(), mid, v.end());
        return *mid;
    }
}

std::vector<Onset> detectOnsets (const std::vector<float>& monoIn, double sampleRate)
{
    constexpr double rate = 44100.0;
    constexpr int nfft = 2048, hop = 128, bins = nfft / 2 + 1;
    const auto mono = resample (monoIn, sampleRate, rate);
    if (mono.size() < (size_t) nfft) return {};

    const int frames = 1 + (int) mono.size() / hop;
    std::vector<float> window (nfft);
    for (int i = 0; i < nfft; ++i) window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / nfft));

    auto binOf = [&] (double hz) { return juce::jlimit (0, bins - 1, (int) std::round (hz * nfft / rate)); };
    const int lowA = binOf (35), lowB = binOf (160), midB = binOf (3000), hiA = binOf (6000), hiB = binOf (16000);

    std::vector<float> low ((size_t) frames), mid ((size_t) frames), high ((size_t) frames), env ((size_t) frames, 0.0f);
    // Suelo de -80 dB respecto al máximo posible (como librosa con top_db = 80): el pico del audio por la ganancia de la ventana.
    float peak = 1.0e-6f;
    for (auto v : mono) peak = std::max (peak, std::abs (v));
    const float floorMag = peak * (float) nfft * 0.5f * 1.0e-4f;

    // Una sola pasada; dos marcos por FFT compleja (uno en la parte real y otro en la imaginaria).
    std::vector<float> prevDb (bins, 20.0f * std::log10 (floorMag));
    std::vector<std::complex<float>> buf (nfft);
    const Fft fft ((size_t) nfft);
    auto sampleAt = [&] (int s) { return (s >= 0 && s < (int) mono.size()) ? mono[(size_t) s] : 0.0f; };
    auto analyse = [&] (int f, auto&& magAt)
    {
        float l = 0, m = 0, h = 0;
        double sum = 0.0;
        for (int b = 0; b < bins; ++b)
        {
            const float mag = magAt (b);
            if (b >= lowA && b < lowB) l += mag;
            else if (b >= lowB && b < midB) m += mag;
            if (b >= hiA && b < hiB) h += mag;
            const float v = 20.0f * std::log10 (std::max (mag, floorMag));
            if (f > 0) sum += std::max (0.0f, v - prevDb[(size_t) b]);
            prevDb[(size_t) b] = v;
        }
        low[(size_t) f] = l; mid[(size_t) f] = m; high[(size_t) f] = h;
        env[(size_t) f] = (float) (sum / bins);
    };
    for (int f = 0; f < frames; f += 2)
    {
        const int s1 = f * hop - nfft / 2, s2 = s1 + hop;   // marcos centrados
        for (int i = 0; i < nfft; ++i)
            buf[(size_t) i] = { sampleAt (s1 + i) * window[(size_t) i], sampleAt (s2 + i) * window[(size_t) i] };
        fft.run (buf);
        // X1[k] = (Z[k] + conj Z[N-k]) / 2 ; X2[k] = (Z[k] - conj Z[N-k]) / 2i
        analyse (f, [&] (int k)
        {
            const auto z = buf[(size_t) k], c = buf[(size_t) ((nfft - k) % nfft)];
            const float re = 0.5f * (z.real() + c.real()), im = 0.5f * (z.imag() - c.imag());
            return std::sqrt (re * re + im * im);
        });
        if (f + 1 < frames)
            analyse (f + 1, [&] (int k)
            {
                const auto z = buf[(size_t) k], c = buf[(size_t) ((nfft - k) % nfft)];
                const float re = 0.5f * (z.imag() + c.imag()), im = 0.5f * (c.real() - z.real());
                return std::sqrt (re * re + im * im);
            });
    }
    // Flujo de los graves aparte: un kick limpio (casi una senoide) apenas mueve la media de todo el espectro.
    std::vector<float> lowFlux ((size_t) frames, 0.0f);
    const float lowGate = *std::max_element (low.begin(), low.end()) * 0.02f;   // graves casi en silencio: no cuentan
    for (int f = 1; f < frames; ++f)
        if (low[(size_t) f] > lowGate)
            lowFlux[(size_t) f] = std::max (0.0f, 20.0f * std::log10 ((low[(size_t) f] + 1.0e-6f) / (low[(size_t) f - 1] + 1.0e-6f)));

    // Umbral adaptativo (mediana de 63 marcos + 0,1) y picos separados al menos 60 ms (se quedan los más altos).
    const int medHalf = 31, minDist = (int) (0.06 * rate / hop);
    auto pickPeaks = [&] (std::vector<float> e)
    {
        std::vector<int> peaks;
        const float mx = *std::max_element (e.begin(), e.end());
        if (mx <= 0.0f) return peaks;
        for (auto& v : e) v /= mx;
        std::vector<int> candidates;
        std::vector<float> win;
        for (int f = 1; f + 1 < frames; ++f)
        {
            if (! (e[(size_t) f] > e[(size_t) f - 1] && e[(size_t) f] >= e[(size_t) f + 1])) continue;
            win.clear();
            for (int k = f - medHalf; k <= f + medHalf; ++k) win.push_back (k >= 0 && k < frames ? e[(size_t) k] : 0.0f);
            if (e[(size_t) f] >= medianOf (win) + 0.1f) candidates.push_back (f);
        }
        std::vector<int> order (candidates.size());
        std::iota (order.begin(), order.end(), 0);
        std::stable_sort (order.begin(), order.end(), [&] (int x, int y) { return e[(size_t) candidates[(size_t) x]] > e[(size_t) candidates[(size_t) y]]; });
        std::vector<bool> keep (candidates.size(), true);
        for (size_t oi = 0; oi < order.size(); ++oi)
        {
            const int i = order[oi];
            if (! keep[(size_t) i]) continue;
            for (int j = i - 1; j >= 0 && candidates[(size_t) i] - candidates[(size_t) j] < minDist; --j) keep[(size_t) j] = false;
            for (int j = i + 1; j < (int) candidates.size() && candidates[(size_t) j] - candidates[(size_t) i] < minDist; ++j) keep[(size_t) j] = false;
        }
        for (size_t i = 0; i < candidates.size(); ++i) if (keep[i]) peaks.push_back (candidates[i]);
        return peaks;
    };
    const float envMax = *std::max_element (env.begin(), env.end());
    if (envMax <= 0.0f) return {};
    for (auto& e : env) e /= envMax;
    auto peaks = pickPeaks (env);
    const float lowFluxMax = *std::max_element (lowFlux.begin(), lowFlux.end());
    // Golpes de graves que no tienen ya un ataque cerca (a menos de 60 ms).
    for (int f : pickPeaks (lowFlux))
    {
        // Solo si los graves mandan sobre los medios (un kick limpio); en un kick distorsionado ya hay ataque ancho.
        double l = 0, m = 0;
        for (int k = f; k < std::min (frames, f + 13); ++k) { l += low[(size_t) k]; m += mid[(size_t) k]; }
        if (l <= m) continue;
        const auto it = std::lower_bound (peaks.begin(), peaks.end(), f - minDist + 1);
        if (it == peaks.end() || *it >= f + minDist) peaks.insert (it, f);
    }

    // Energía de cada banda justo después del ataque (8 a 21 marcos: 23-61 ms, donde el kick ya ha bajado de tono)
    // y subida de graves respecto a lo que sonaba justo antes.
    auto meanOf = [&] (const std::vector<float>& v, int a, int b)
    {
        a = juce::jlimit (0, frames, a); b = juce::jlimit (0, frames, b);
        if (b <= a) return 0.0f;
        double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i];
        return (float) (s / (b - a));
    };
    std::vector<Onset> result;
    for (int f : peaks)
    {
        Onset o;
        o.time = (double) f * hop / rate + 0.0155;   // la ventana de 2048 ve el golpe unos 15 ms antes de que suene
        o.strength = std::max (env[(size_t) f], lowFluxMax > 0 ? lowFlux[(size_t) f] / lowFluxMax : 0.0f);
        o.low = meanOf (low, f + 8, f + 21);
        o.mid = meanOf (mid, f + 8, f + 21);
        o.high = meanOf (high, f + 8, f + 21);
        // Dos medidas: kick con barrido largo (hardcore: los graves llegan tarde) y kick seco (los graves desde el golpe).
        const float lateRise = o.low / (meanOf (low, f - 5, f + 8) + 1.0e-9f);
        const float earlyRise = meanOf (low, f, f + 13) / (meanOf (low, f - 14, f - 1) + 1.0e-9f);
        o.lowRise = lateRise;
        o.earlyRise = earlyRise;
        result.push_back (o);
    }
    return result;
}

// ============================================================================
// Tempo y rejilla
// ============================================================================

Grid detectGrid (const std::vector<Onset>& onsets, double preferredBpm, double minBpm, double maxBpm)
{
    Grid g;
    if (onsets.size() < 8) return g;

    // 1) Tempo aproximado: autocorrelación del tren de ataques (200 por segundo, suavizado).
    constexpr double fps = 200.0;
    const double last = onsets.back().time;
    const int n = (int) (last * fps) + 64;
    std::vector<float> train ((size_t) n, 0.0f);
    for (auto& o : onsets)
        for (int k = -3; k <= 3; ++k)
        {
            const int i = (int) std::round (o.time * fps) + k;
            if (i >= 0 && i < n) train[(size_t) i] += o.strength * (float) std::exp (-0.5 * k * k / 2.0);
        }
    const int minLag = (int) std::floor (fps * 60.0 / maxBpm), maxLag = (int) std::ceil (fps * 60.0 / minBpm);
    std::vector<double> ac ((size_t) maxLag + 2, 0.0);
    for (int lag = minLag - 1; lag <= maxLag + 1; ++lag)
    {
        double s = 0;
        for (int i = 0; i + lag < n; ++i) s += (double) train[(size_t) i] * train[(size_t) (i + lag)];
        ac[(size_t) lag] = s;
    }
    int best = minLag;
    for (int lag = minLag; lag <= maxLag; ++lag) if (ac[(size_t) lag] > ac[(size_t) best]) best = lag;
    double lag = best;
    {
        const double a = ac[(size_t) best - 1], b = ac[(size_t) best], c = ac[(size_t) best + 1];
        const double den = a - 2 * b + c;
        if (std::abs (den) > 1e-12) lag += 0.5 * (a - c) / den;
    }
    double bpm = 60.0 * fps / lag;

    // Doble o mitad: el más cercano al tempo preferido (el del proyecto), o el que cae en 85-175.
    std::vector<double> options;
    for (double m : { 0.5, 1.0, 2.0 }) if (bpm * m >= minBpm && bpm * m <= maxBpm) options.push_back (bpm * m);
    auto score = [&] (double b)
    {
        const double ref = preferredBpm > 0 ? preferredBpm : 130.0;
        return std::abs (std::log (b / ref));
    };
    bpm = *std::min_element (options.begin(), options.end(), [&] (double a, double b) { return score (a) < score (b); });

    // 2) Ajuste fino: el tempo (±2 %) en el que más ataques caen en semicorcheas exactas, y su fase.
    double bestR = -1, bestBpm = bpm, bestPhase = 0;
    double totalW = 0; for (auto& o : onsets) totalW += o.strength;
    for (double b = bpm * 0.98; b <= bpm * 1.02; b += 0.005)
    {
        const double per = 60.0 / b / 4.0;
        double re = 0, im = 0;
        for (auto& o : onsets)
        {
            const double a = 2.0 * kPi * o.time / per;
            re += o.strength * std::cos (a); im += o.strength * std::sin (a);
        }
        const double r = std::sqrt (re * re + im * im) / totalW;
        if (r > bestR)
        {
            bestR = r; bestBpm = b;
            double ph = std::atan2 (im, re) / (2.0 * kPi);
            ph -= std::floor (ph);
            bestPhase = ph * per;
        }
    }
    // Redondeo a 0,01 BPM si apenas cambia (los temas suelen tener tempos "redondos").
    const double rounded = std::round (bestBpm * 10.0) / 10.0;
    g.bpm = rounded;
    g.confidence = bestR;

    // 3) Qué semicorchea es el tiempo: la que acumula más golpes fuertes.
    const double per16 = 60.0 / g.bpm / 4.0;
    double sums[4] = {};
    for (auto& o : onsets)
    {
        const long idx = std::lround ((o.time - bestPhase) / per16);
        sums[((idx % 4) + 4) % 4] += o.strength * (1.0 + o.lowRise);
    }
    const int q = (int) (std::max_element (sums, sums + 4) - sums);
    const double beat = 60.0 / g.bpm;
    double first = bestPhase + q * per16;
    first -= std::floor (first / beat) * beat;
    g.firstBeat = first;

    // 4) Kick a negras al doble de tempo (hardcore, techno rápido): si hay kick en casi todos los tiempos
    //    y también en casi todas las corcheas de en medio, el tempo de verdad es el doble (el preferido no manda).
    if (g.bpm * 2.0 <= maxBpm)
    {
        const double span = onsets.back().time - g.firstBeat;
        const int beats = (int) (span / beat);
        if (beats >= 12)
        {
            // Peso de cada tiempo y de cada corchea de en medio: el golpe más fuerte cerca (los graves cuentan más).
            std::vector<double> onBeat ((size_t) beats + 1, 0.0), offBeat ((size_t) beats + 1, 0.0);
            int kicksOn = 0, kicksOff = 0;
            for (auto& o : onsets)
            {
                const bool kick = o.lowRise > 5.0f || (o.earlyRise > 20.0f && o.low > o.mid);
                const double w = o.strength * (1.0 + std::max (0.0f, o.lowRise));
                const double pos = (o.time - g.firstBeat) / beat;
                const long b = std::lround (pos);
                const long h = std::lround (pos - 0.5);
                if (b >= 0 && b <= beats && std::abs (pos - (double) b) < 0.08)
                {
                    onBeat[(size_t) b] = std::max (onBeat[(size_t) b], w);
                    if (kick) ++kicksOn;
                }
                else if (h >= 0 && h <= beats && std::abs (pos - 0.5 - (double) h) < 0.08)
                {
                    offBeat[(size_t) h] = std::max (offBeat[(size_t) h], w);
                    if (kick) ++kicksOff;
                }
            }
            // Mediana: lo típico de un tiempo frente a lo típico de una corchea de en medio.
            auto median = [] (std::vector<double> v) { std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end()); return v[v.size() / 2]; };
            const double on = median (onBeat), off = median (offBeat);
            if (juce::SystemStats::getEnvironmentVariable ("RHYTHMAI_DEBUG", {}).isNotEmpty())
                std::fprintf (stderr, "tiempos %d: mediana en el tiempo %.3f, entre medias %.3f; kicks %d / %d\n", beats, on, off, kicksOn, kicksOff);
            const bool kickEvery8th = kicksOn >= beats * 0.5 && kicksOff >= kicksOn * 0.7;
            if (kickEvery8th || (on > 0.0 && off >= on * 0.8))
            {
                g.bpm = std::round (g.bpm * 20.0) / 10.0;
                const double newBeat = 60.0 / g.bpm;   // el primer tiempo vuelve a ser el primero del audio
                g.firstBeat -= std::floor (g.firstBeat / newBeat) * newBeat;
            }
        }
    }
    return g;
}

// ============================================================================
// Batería
// ============================================================================

std::vector<DrumHit> classifyDrums (const std::vector<Onset>& onsets)
{
    std::vector<DrumHit> hits;
    float maxE = 0.0f;
    for (auto& o : onsets) maxE = std::max (maxE, o.low + o.mid + o.high);
    for (auto& o : onsets)
    {
        // Kick: los graves suben mucho justo después del golpe (barrido largo, hardcore) o, en un kick limpio,
        // aparecen de golpe y mandan sobre los medios.
        const bool kick = o.lowRise > 5.0f || (o.earlyRise > 20.0f && o.low > o.mid);
        Piece p = kick ? Piece::Kick : (o.high > o.mid * 0.6f ? Piece::Hat : Piece::Snare);
        const float e = o.low + o.mid + o.high;
        const int vel = juce::jlimit (1, 127, (int) (40.0f + 87.0f * std::log1p (e) / std::log1p (std::max (maxE, 1.0e-6f))));
        hits.push_back ({ o.time, p, vel });
    }
    return hits;
}

// ============================================================================
// Basic Pitch: de la salida del modelo a notas (note_creation.py, sin pitch bends)
// ============================================================================

namespace
{
    constexpr int kNotes = 88, kMidiOffset = 21, kFftHop = 256, kAnnotFrames = 172, kAudioSamples = 43844;
    constexpr double kFps = kModelRate / kFftHop;   // 86,13 marcos por segundo

    double frameToTime (int frame)
    {
        const double windowOffset = ((double) kFftHop / kModelRate) * (kAnnotFrames - (double) kAudioSamples / kFftHop) + 0.0018;
        return (double) frame * kFftHop / kModelRate - windowOffset * std::floor ((double) frame / kAnnotFrames);
    }
}

std::vector<NoteEvent> notesFromPosteriorgram (Posteriorgram pg, const PitchOptions& opt)
{
    const int T = pg.frames;
    std::vector<NoteEvent> result;
    if (T <= 2 || pg.note.size() < (size_t) T * kNotes || pg.onset.size() < (size_t) T * kNotes) return result;
    auto& frames = pg.note;
    auto& onsets = pg.onset;
    auto at = [] (int t, int f) { return (size_t) t * kNotes + (size_t) f; };

    // Límite de notas.
    const int fLo = juce::jlimit (0, kNotes, opt.minPitch - kMidiOffset), fHi = juce::jlimit (0, kNotes, opt.maxPitch - kMidiOffset + 1);
    for (int t = 0; t < T; ++t)
        for (int f = 0; f < kNotes; ++f)
            if (f < fLo || f >= fHi) { frames[at (t, f)] = 0; onsets[at (t, f)] = 0; }

    if (opt.inferOnsets)
    {
        constexpr int nDiff = 2;
        std::vector<float> diff ((size_t) T * kNotes, 0.0f);
        float maxDiff = 0, maxOnset = 0;
        for (auto v : onsets) maxOnset = std::max (maxOnset, v);
        for (int t = nDiff; t < T; ++t)
            for (int f = 0; f < kNotes; ++f)
            {
                float d = std::numeric_limits<float>::max();
                for (int k = 1; k <= nDiff; ++k) d = std::min (d, frames[at (t, f)] - frames[at (t - k, f)]);
                d = std::max (0.0f, d);
                diff[at (t, f)] = d;
                maxDiff = std::max (maxDiff, d);
            }
        if (maxDiff > 0)
            for (size_t i = 0; i < diff.size(); ++i) onsets[i] = std::max (onsets[i], maxOnset * diff[i] / maxDiff);
    }

    const int minLen = (int) std::round (opt.minNoteMs / 1000.0 * kFps);
    constexpr int energyTol = 11;
    std::vector<float> remaining = frames;

    // Picos de ataque en el tiempo (estrictamente mayores que sus vecinos), recorridos hacia atrás.
    std::vector<std::pair<int, int>> peaks;
    for (int t = 1; t + 1 < T; ++t)
        for (int f = 0; f < kNotes; ++f)
        {
            const float v = onsets[at (t, f)];
            if (v > onsets[at (t - 1, f)] && v > onsets[at (t + 1, f)] && v >= opt.onsetThreshold) peaks.push_back ({ t, f });
        }
    auto meanFrames = [&] (int a, int b, int f)
    {
        double s = 0; for (int t = a; t < b; ++t) s += frames[at (t, f)];
        return b > a ? (float) (s / (b - a)) : 0.0f;
    };
    auto clearAround = [&] (int t, int f)
    {
        remaining[at (t, f)] = 0;
        if (f < kNotes - 1) remaining[at (t, f + 1)] = 0;
        if (f > 0) remaining[at (t, f - 1)] = 0;
    };
    for (auto it = peaks.rbegin(); it != peaks.rend(); ++it)
    {
        const int start = it->first, f = it->second;
        if (start >= T - 1) continue;
        int i = start + 1, k = 0;
        while (i < T - 1 && k < energyTol)
        {
            if (remaining[at (i, f)] < opt.frameThreshold) ++k; else k = 0;
            ++i;
        }
        i -= k;
        if (i - start <= minLen) continue;
        for (int t = start; t < i; ++t) clearAround (t, f);
        result.push_back ({ frameToTime (start), frameToTime (i), f + kMidiOffset, meanFrames (start, i, f) });
    }

    if (opt.melodiaTrick)
    {
        for (;;)
        {
            size_t bestIdx = 0; float best = -1;
            for (size_t j = 0; j < remaining.size(); ++j) if (remaining[j] > best) { best = remaining[j]; bestIdx = j; }
            if (best <= opt.frameThreshold) break;
            const int mid = (int) (bestIdx / kNotes), f = (int) (bestIdx % kNotes);
            remaining[bestIdx] = 0;

            int i = mid + 1, k = 0;
            while (i < T - 1 && k < energyTol)
            {
                if (remaining[at (i, f)] < opt.frameThreshold) ++k; else k = 0;
                clearAround (i, f);
                ++i;
            }
            const int end = i - 1 - k;
            i = mid - 1; k = 0;
            while (i > 0 && k < energyTol)
            {
                if (remaining[at (i, f)] < opt.frameThreshold) ++k; else k = 0;
                clearAround (i, f);
                --i;
            }
            const int begin = i + 1 + k;
            if (end - begin <= minLen) continue;
            result.push_back ({ frameToTime (begin), frameToTime (end), f + kMidiOffset, meanFrames (begin, end, f) });
        }
    }

    std::sort (result.begin(), result.end(), [] (const NoteEvent& a, const NoteEvent& b)
               { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
    return result;
}

std::vector<NoteEvent> joinHeldNotes (std::vector<NoteEvent> notes, const Posteriorgram& pg, float frameThreshold)
{
    const int T = pg.frames;
    if (notes.size() < 2 || T <= 2 || pg.note.size() < (size_t) T * kNotes) return notes;
    // Marco de un tiempo (las notas salen de frameToTime, así que se busca el marco exacto).
    auto frameOf = [T] (double t)
    {
        int f = juce::jlimit (0, T - 1, (int) std::floor (t * kFps));
        while (f > 0 && frameToTime (f) > t + 1.0e-6) --f;
        while (f + 1 < T && frameToTime (f + 1) <= t + 1.0e-6) ++f;
        return f;
    };
    std::sort (notes.begin(), notes.end(), [] (const NoteEvent& a, const NoteEvent& b)
               { return a.pitch != b.pitch ? a.pitch < b.pitch : a.start < b.start; });
    const double touch = 1.5 / kFps;   // pegadas: sin hueco (o de un marco)
    std::vector<NoteEvent> out;
    out.reserve (notes.size());
    for (auto& n : notes)
    {
        if (! out.empty())
        {
            auto& prev = out.back();
            if (prev.pitch == n.pitch && n.start - prev.end < touch && n.start >= prev.start)
            {
                const int f = n.pitch - kMidiOffset;
                const int cut = frameOf (n.start);
                // Lo que suena justo antes del corte (sin contar el ataque de la nota anterior).
                const int from = std::max (frameOf (prev.start) + 3, cut - 8);
                float lowest = 1.0f;
                if (juce::isPositiveAndBelow (f, kNotes))
                    for (int t = from; t <= cut && t < T; ++t) lowest = std::min (lowest, pg.note[(size_t) t * kNotes + (size_t) f]);
                if (lowest >= frameThreshold)
                {
                    const double a = prev.end - prev.start, b = n.end - n.start;
                    prev.amplitude = (float) ((prev.amplitude * a + n.amplitude * b) / std::max (a + b, 1.0e-9));
                    prev.end = std::max (prev.end, n.end);
                    continue;
                }
            }
        }
        out.push_back (n);
    }
    std::sort (out.begin(), out.end(), [] (const NoteEvent& a, const NoteEvent& b)
               { return a.start != b.start ? a.start < b.start : a.pitch < b.pitch; });
    return out;
}

// ============================================================================
// ONNX Runtime: se carga solo al convertir (si falta, el resto del plugin sigue igual)
// ============================================================================

namespace
{
    juce::File& overrideFile() { static juce::File f; return f; }

    struct Runtime
    {
        const OrtApi* api = nullptr;
        OrtEnv* env = nullptr;
        OrtSession* session = nullptr;
        juce::String error;
        bool tried = false;

        bool check (OrtStatus* s)
        {
            if (s == nullptr) return true;
            error = juce::String (api->GetErrorMessage (s));
            api->ReleaseStatus (s);
            return false;
        }

        bool load()
        {
            if (tried) return session != nullptr;
            tried = true;
            const auto lib = runtimeLibrary();
            if (! lib.existsAsFile()) { error = U ("falta ") + lib.getFileName() + U (" junto al plugin (reinstala Rhythm AI)"); return false; }
            using GetBase = const OrtApiBase* (ORT_API_CALL*) ();
            GetBase getBase = nullptr;
            // juce::DynamicLibrary: LoadLibrary en Windows, dlopen en Linux (sin incluir windows.h, que rompe std::min/max).
            static juce::DynamicLibrary library;
            if (library.open (lib.getFullPathName()))
                getBase = reinterpret_cast<GetBase> (library.getFunction ("OrtGetApiBase"));
            if (getBase == nullptr) { error = U ("no se pudo cargar ") + lib.getFileName(); return false; }
            api = getBase()->GetApi (ORT_API_VERSION);
            if (api == nullptr) { error = U ("la versión de ONNX Runtime es antigua"); return false; }
            if (! check (api->CreateEnv (ORT_LOGGING_LEVEL_ERROR, "rhythmai", &env))) return false;
            OrtSessionOptions* options = nullptr;
            if (! check (api->CreateSessionOptions (&options))) return false;
            const int threads = juce::jlimit (1, 8, juce::SystemStats::getNumCpus() - 1);
            api->SetIntraOpNumThreads (options, threads);
            api->SetInterOpNumThreads (options, 1);
            const bool ok = check (api->CreateSessionFromArray (env, BinaryData::basic_pitch_nmp_onnx, (size_t) BinaryData::basic_pitch_nmp_onnxSize, options, &session));
            api->ReleaseSessionOptions (options);
            return ok;
        }
    };

    Runtime& runtime() { static Runtime r; return r; }
    std::mutex& runtimeLock() { static std::mutex m; return m; }
}

void setRuntimeLibraryOverride (const juce::File& f) { overrideFile() = f; }

juce::File runtimeLibrary()
{
    if (overrideFile() != juce::File()) return overrideFile();
    const auto dir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
   #if JUCE_WINDOWS
    return dir.getChildFile ("RhythmAI-onnxruntime.dll");
   #elif JUCE_MAC
    return dir.getChildFile ("libonnxruntime.dylib");
   #else
    return dir.getChildFile ("libonnxruntime.so");
   #endif
}

bool basicPitchAvailable (juce::String& error)
{
    std::lock_guard<std::mutex> lock (runtimeLock());
    auto& rt = runtime();
    if (rt.load()) return true;
    error = rt.error;
    return false;
}

bool runBasicPitch (const std::vector<float>& audio, Posteriorgram& out, juce::String& error, std::function<bool (double)> progress)
{
    std::lock_guard<std::mutex> lock (runtimeLock());
    auto& rt = runtime();
    if (! rt.load()) { error = rt.error; return false; }
    auto* api = rt.api;

    constexpr int overlapFrames = 30, overlap = overlapFrames * kFftHop, hopSize = kAudioSamples - overlap, keepFrames = kAnnotFrames - overlapFrames;
    std::vector<float> padded ((size_t) overlap / 2, 0.0f);
    padded.insert (padded.end(), audio.begin(), audio.end());
    const int windows = (int) ((padded.size() + hopSize - 1) / hopSize);
    const int totalFrames = (int) std::floor ((double) audio.size() * 86.0 / kModelRate);   // ANNOTATIONS_FPS = 22050 // 256

    OrtMemoryInfo* memory = nullptr;
    if (! rt.check (api->CreateCpuMemoryInfo (OrtArenaAllocator, OrtMemTypeDefault, &memory))) { error = rt.error; return false; }

    std::vector<float> note, onset;
    note.reserve ((size_t) windows * keepFrames * kNotes);
    onset.reserve ((size_t) windows * keepFrames * kNotes);
    std::vector<float> input ((size_t) kAudioSamples);
    const int64_t shape[3] = { 1, kAudioSamples, 1 };
    const char* inputNames[] = { "serving_default_input_2:0" };
    const char* outputNames[] = { "StatefulPartitionedCall:1", "StatefulPartitionedCall:2" };   // nota y ataque
    bool ok = true;

    for (int w = 0; w < windows && ok; ++w)
    {
        const size_t start = (size_t) w * hopSize;
        for (size_t i = 0; i < (size_t) kAudioSamples; ++i)
            input[i] = start + i < padded.size() ? padded[start + i] : 0.0f;
        OrtValue* in = nullptr;
        OrtValue* outs[2] = { nullptr, nullptr };
        ok = rt.check (api->CreateTensorWithDataAsOrtValue (memory, input.data(), input.size() * sizeof (float), shape, 3,
                                                            ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in));
        if (ok) ok = rt.check (api->Run (rt.session, nullptr, inputNames, &in, 1, outputNames, 2, outs));
        for (int o = 0; o < 2 && ok; ++o)
        {
            float* data = nullptr;
            ok = rt.check (api->GetTensorMutableData (outs[o], (void**) &data));
            if (! ok) break;
            auto& dest = o == 0 ? note : onset;
            const float* from = data + (size_t) (overlapFrames / 2) * kNotes;
            dest.insert (dest.end(), from, from + (size_t) keepFrames * kNotes);
        }
        for (auto* v : outs) if (v != nullptr) api->ReleaseValue (v);
        if (in != nullptr) api->ReleaseValue (in);
        if (ok && progress && ! progress ((double) (w + 1) / windows)) { error = U ("cancelado"); ok = false; }
    }
    api->ReleaseMemoryInfo (memory);
    if (! ok) { if (error.isEmpty()) error = rt.error; return false; }

    out.frames = juce::jmin (totalFrames, (int) (note.size() / kNotes));
    note.resize ((size_t) out.frames * kNotes);
    onset.resize ((size_t) out.frames * kNotes);
    out.note = std::move (note);
    out.onset = std::move (onset);
    return true;
}

// ============================================================================
// Todo junto
// ============================================================================

bool convert (const juce::File& file, bool drums, double preferredBpm, Conversion& out, juce::String& error,
              std::function<bool (double)> progress)
{
    out = {};
    out.drums = drums;
    out.name = file.getFileNameWithoutExtension();
    std::vector<float> mono;
    double rate = 0.0;
    if (! loadMono (file, mono, rate, error)) return false;
    out.seconds = (double) mono.size() / rate;
    if (progress && ! progress (0.05)) { error = U ("cancelado"); return false; }

    out.print = fingerprint (mono, rate);
    const auto onsets = detectOnsets (mono, rate);
    if (onsets.size() < 4) { error = U ("no se oyen golpes ni notas (¿el audio está en silencio?)"); return false; }
    out.grid = detectGrid (onsets, preferredBpm);
    if (out.grid.bpm <= 0.0) { error = U ("no se pudo sacar el tempo (el audio es muy corto)"); return false; }
    if (progress && ! progress (0.2)) { error = U ("cancelado"); return false; }

    if (drums)
    {
        out.hits = classifyDrums (onsets);
        if (progress) progress (1.0);
        return true;
    }

    const auto audio = resample (mono, rate, kModelRate);
    Posteriorgram pg;
    if (! runBasicPitch (audio, pg, error, [&] (double p) { return ! progress || progress (0.2 + 0.75 * p); })) return false;
    const PitchOptions options;
    out.notes = joinHeldNotes (notesFromPosteriorgram (pg, options), pg, options.frameThreshold);
    if (progress) progress (1.0);
    if (out.notes.empty()) { error = U ("no se encontraron notas"); return false; }
    return true;
}

// ============================================================================
// Alinear audios: correlación de la subida de energía por bandas (con FFT)
// ============================================================================

Fingerprint fingerprint (const std::vector<float>& monoIn, double sampleRate)
{
    constexpr double rate = 22050.0;
    constexpr int nfft = 1024, hop = 441, bins = nfft / 2 + 1, numBands = 24;
    Fingerprint fp;
    const auto mono = resample (monoIn, sampleRate, rate);
    if (mono.size() < (size_t) nfft) return fp;
    const int frames = 1 + (int) mono.size() / hop;
    // Bandas logarítmicas de 40 Hz a 10 kHz.
    std::array<int, numBands + 1> edge {};
    for (int b = 0; b <= numBands; ++b)
        edge[(size_t) b] = juce::jlimit (1, bins - 1, (int) std::round (40.0 * std::pow (250.0, (double) b / numBands) * nfft / rate));
    std::vector<float> window (nfft);
    for (int i = 0; i < nfft; ++i) window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / nfft));
    const Fft fft ((size_t) nfft);
    std::vector<std::complex<float>> buf (nfft);
    fp.bands.assign (numBands, std::vector<float> ((size_t) frames, 0.0f));
    std::array<float, numBands> prev {};
    for (int f = 0; f < frames; ++f)
    {
        const int start = f * hop - nfft / 2;
        for (int i = 0; i < nfft; ++i)
        {
            const int k = start + i;
            buf[(size_t) i] = { (k >= 0 && k < (int) mono.size()) ? mono[(size_t) k] * window[(size_t) i] : 0.0f, 0.0f };
        }
        fft.run (buf);
        for (int b = 0; b < numBands; ++b)
        {
            double e = 0;
            for (int k = edge[(size_t) b]; k < std::max (edge[(size_t) b] + 1, edge[(size_t) b + 1]); ++k)
                e += (double) buf[(size_t) k].real() * buf[(size_t) k].real() + (double) buf[(size_t) k].imag() * buf[(size_t) k].imag();
            const float l = (float) std::log (e + 1.0e-10);
            fp.bands[(size_t) b][(size_t) f] = f > 0 ? std::max (0.0f, l - prev[(size_t) b]) : 0.0f;
            prev[(size_t) b] = l;
        }
    }
    for (auto& band : fp.bands)   // media 0 y desviación 1 en cada banda
    {
        double m = 0, v = 0;
        for (auto x : band) m += x;
        m /= (double) band.size();
        for (auto x : band) v += (x - m) * (x - m);
        const double sd = std::sqrt (v / (double) band.size()) + 1.0e-9;
        for (auto& x : band) x = (float) ((x - m) / sd);
    }
    return fp;
}

double alignOffset (const Fingerprint& ref, const Fingerprint& other, double& quality)
{
    quality = 1.0;
    if (ref.empty() || other.empty()) return 0.0;
    const size_t a = ref.bands.front().size(), b = other.bands.front().size();
    size_t n = 1;
    while (n < a + b) n <<= 1;
    const Fft fft (n);
    std::vector<double> total (n, 0.0);
    std::vector<std::complex<float>> x (n), y (n);
    for (size_t band = 0; band < ref.bands.size() && band < other.bands.size(); ++band)
    {
        std::fill (x.begin(), x.end(), std::complex<float>());
        std::fill (y.begin(), y.end(), std::complex<float>());
        for (size_t i = 0; i < a; ++i) x[i] = { ref.bands[band][i], 0.0f };
        for (size_t i = 0; i < b; ++i) y[i] = { other.bands[band][i], 0.0f };
        fft.run (x);
        fft.run (y);
        // Correlación: IFFT (X · conj Y) = conj (FFT (conj X · Y)) / n
        for (size_t i = 0; i < n; ++i)
        {
            const auto p = x[i], q = y[i];
            std::complex<float> v { p.real() * q.real() + p.imag() * q.imag(), p.real() * q.imag() - p.imag() * q.real() };   // conj (X · conj Y)
            // Medio blanqueado (PHAT con raíz): pesa igual todos los ritmos, así el pico de verdad destaca sobre
            // los que se repiten cada tiempo (una batería se parece a sí misma cada negra).
            const float m = std::abs (v);
            v = m > 1.0e-12f ? v / std::sqrt (m) : std::complex<float>();
            x[i] = v;
        }
        fft.run (x);
        for (size_t i = 0; i < n; ++i) total[i] += x[i].real() / (double) n;
    }
    size_t best = 0;
    for (size_t i = 1; i < n; ++i) if (total[i] > total[best]) best = i;
    double second = -1.0e300;
    const size_t guard = (size_t) (0.1 * ref.fps);
    for (size_t i = 0; i < n; ++i)
    {
        const size_t d = i > best ? i - best : best - i;
        if (std::min (d, n - d) > guard) second = std::max (second, total[i]);
    }
    quality = second > 0 ? total[best] / second : 1.0;
    if (juce::SystemStats::getEnvironmentVariable ("RHYTHMAI_DEBUG", {}).isNotEmpty()) std::fprintf (stderr, "alinear: pico/segundo %.3f\n", quality);
    const long lag = best < n / 2 ? (long) best : (long) best - (long) n;
    return (double) lag / ref.fps;
}

void alignTo (Conversion& c, const Grid& ref, double offset)
{
    c.grid.bpm = ref.bpm;
    c.grid.firstBeat = ref.firstBeat - offset;   // puede ser negativo: el audio empieza a mitad del tema
    c.grid.confidence = ref.confidence;
}

int gmNoteFor (Piece p)
{
    switch (p)
    {
        case Piece::Kick:  return 36;
        case Piece::Snare: return 38;
        case Piece::Hat:   return 42;
    }
    return 36;
}

namespace
{
    // Semicorchea o, si encaja claramente mejor, tresillo de semicorchea.
    double snap (double beat)
    {
        const double s16 = std::round (beat * 4.0) / 4.0, s12 = std::round (beat * 6.0) / 6.0;
        return std::abs (beat - s12) < 0.5 * std::abs (beat - s16) ? s12 : s16;
    }
}

std::vector<BeatNote> toBeats (const Conversion& c)
{
    std::vector<BeatNote> result;
    const auto& g = c.grid;
    if (g.bpm <= 0.0) return result;
    // Desfase sistemático respecto a la rejilla (Basic Pitch marca los ataques ~15 ms antes): la mediana
    // de lo que se aleja cada ataque de su semicorchea, si es clara, se corrige en todas las notas.
    double shift = 0.0;
    {
        std::vector<double> r;
        auto add = [&] (double t) { const double b = g.secondsToBeats (t) * 4.0; r.push_back (b - std::round (b)); };
        if (c.drums) for (auto& h : c.hits) add (h.time); else for (auto& n : c.notes) add (n.start);
        if (r.size() >= 8)
        {
            std::nth_element (r.begin(), r.begin() + (long) r.size() / 2, r.end());
            const double med = r[r.size() / 2];
            if (std::abs (med) > 0.05 && std::abs (med) < 0.35) shift = -med / 4.0;
        }
    }
    auto beatOf = [&] (double t) { return g.secondsToBeats (t) + shift; };
    const double nudge = c.nudgeBeats;   // "Mover": después de ajustar a la rejilla (así no cambia qué notas son tresillos)
    if (c.drums)
    {
        for (auto& h : c.hits)
        {
            const double b = snap (beatOf (h.time)) + nudge;
            result.push_back ({ b, b + 0.25, gmNoteFor (h.piece), h.velocity });
        }
    }
    else
    {
        float maxAmp = 0.0f;
        for (auto& n : c.notes) maxAmp = std::max (maxAmp, n.amplitude);
        for (auto& n : c.notes)
        {
            const double b = snap (beatOf (n.start)) + nudge;
            const double e = std::max (b + 0.125, snap (beatOf (n.end)) + nudge);
            const int vel = juce::jlimit (1, 127, (int) std::round (50.0 + 77.0 * n.amplitude / std::max (maxAmp, 1.0e-6f)));
            result.push_back ({ b, e, n.pitch, vel });
        }
    }
    // Lo que suena antes del primer tiempo (una anacrusa) desplaza todo un compás.
    double first = 0.0;
    for (auto& n : result) first = std::min (first, n.start);
    if (first < 0.0)
        for (auto& n : result) { n.start += 4.0; n.end += 4.0; }
    // Sin duplicados (misma nota en el mismo sitio).
    std::sort (result.begin(), result.end(), [] (const BeatNote& a, const BeatNote& b)
               { return a.start != b.start ? a.start < b.start : (a.pitch != b.pitch ? a.pitch < b.pitch : a.velocity > b.velocity); });
    result.erase (std::unique (result.begin(), result.end(), [] (const BeatNote& a, const BeatNote& b)
                               { return std::abs (a.start - b.start) < 1.0e-6 && a.pitch == b.pitch; }), result.end());
    return result;
}

int busiestWindow (const std::vector<BeatNote>& notes, int maxBars)
{
    if (notes.empty()) return 0;
    int lastBar = 0;
    for (auto& n : notes) lastBar = std::max (lastBar, (int) (n.start / 4.0));
    std::vector<int> perBar ((size_t) lastBar + 1, 0);
    for (auto& n : notes) ++perBar[(size_t) (n.start / 4.0)];
    int best = 0, bestCount = -1;
    for (int start = 0; start <= std::max (0, lastBar + 1 - maxBars); ++start)
    {
        int count = 0;
        for (int b = start; b < std::min (lastBar + 1, start + maxBars); ++b) count += perBar[(size_t) b];
        if (count > bestCount) { bestCount = count; best = start; }
    }
    return best;
}

bool writeMidi (const std::vector<BeatNote>& notes, double bpm, const juce::File& file, const juce::String& trackName, int pitch)
{
    constexpr int tpq = 96;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, trackName), 0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / bpm)), 0);
    for (auto& n : notes)
    {
        const int p = pitch >= 0 ? pitch : n.pitch;
        const double on = std::round (n.start * tpq), off = std::max (on + 1.0, std::round (n.end * tpq) - 1.0);
        seq.addEvent (juce::MidiMessage::noteOn (1, p, (juce::uint8) n.velocity), on);
        seq.addEvent (juce::MidiMessage::noteOff (1, p), off);
    }
    seq.sort();
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && mf.writeTo (out);
}

} // namespace AudioToMidi
