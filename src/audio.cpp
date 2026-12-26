#include "mathanim/audio.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "paths.hpp"

namespace mathanim {

namespace {

constexpr double kPi = 3.14159265358979323846;

void write_u16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}

void write_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFF));
}

std::uint16_t read_u16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (static_cast<std::uint16_t>(p[1]) << 8));
}

std::uint32_t read_u32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

}  // namespace

bool write_wav(const std::string& path, const std::vector<float>& samples, int sample_rate,
               int channels) {
    if (sample_rate <= 0 || channels <= 0 || channels > 8) return false;
    const std::uint32_t data_bytes =
        static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
    std::vector<std::uint8_t> out;
    out.reserve(44 + data_bytes);
    out.insert(out.end(), {'R', 'I', 'F', 'F'});
    write_u32(out, 36 + data_bytes);
    out.insert(out.end(), {'W', 'A', 'V', 'E'});
    out.insert(out.end(), {'f', 'm', 't', ' '});
    write_u32(out, 16);
    write_u16(out, 1);  // PCM
    write_u16(out, static_cast<std::uint16_t>(channels));
    write_u32(out, static_cast<std::uint32_t>(sample_rate));
    write_u32(out, static_cast<std::uint32_t>(sample_rate * channels * 2));
    write_u16(out, static_cast<std::uint16_t>(channels * 2));
    write_u16(out, 16);
    out.insert(out.end(), {'d', 'a', 't', 'a'});
    write_u32(out, data_bytes);
    for (float s : samples) {
        const float v = std::clamp(s, -1.0f, 1.0f);
        const auto q = static_cast<std::int16_t>(std::lround(v * 32767.0f));
        out.push_back(static_cast<std::uint8_t>(static_cast<std::uint16_t>(q) & 0xFF));
        out.push_back(static_cast<std::uint8_t>((static_cast<std::uint16_t>(q) >> 8) & 0xFF));
    }
    std::ofstream f(internal::to_path(path), std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    return static_cast<bool>(f);
}

bool read_wav(const std::string& path, std::vector<float>& samples, int& sample_rate,
              int& channels) {
    std::ifstream f(internal::to_path(path), std::ios::binary | std::ios::ate);
    if (!f) return false;
    const std::streamoff sz = f.tellg();
    if (sz < 44) return false;
    f.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> data(static_cast<std::size_t>(sz));
    if (!f.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size())))
        return false;
    if (std::memcmp(data.data(), "RIFF", 4) != 0 || std::memcmp(data.data() + 8, "WAVE", 4) != 0)
        return false;

    int fmt = 0, ch = 0, sr = 0, bits = 0;
    const std::uint8_t* pcm = nullptr;
    std::size_t pcm_len = 0;
    std::size_t pos = 12;
    while (pos + 8 <= data.size()) {
        const std::uint8_t* id = data.data() + pos;
        const std::uint32_t len = read_u32(data.data() + pos + 4);
        pos += 8;
        if (pos + len > data.size()) break;
        if (std::memcmp(id, "fmt ", 4) == 0 && len >= 16) {
            fmt = read_u16(data.data() + pos);
            ch = read_u16(data.data() + pos + 2);
            sr = static_cast<int>(read_u32(data.data() + pos + 4));
            bits = read_u16(data.data() + pos + 14);
        } else if (std::memcmp(id, "data", 4) == 0) {
            pcm = data.data() + pos;
            pcm_len = len;
        }
        pos += len + (len & 1u);
    }
    if (!pcm || ch <= 0 || ch > 8 || sr <= 0) return false;
    if (!(fmt == 1 || (fmt == 0xFFFE && bits == 16))) return false;
    const std::size_t bytes_per_sample = static_cast<std::size_t>(bits / 8);
    if (bytes_per_sample == 0 || bytes_per_sample > 4) return false;
    const std::size_t frames = pcm_len / bytes_per_sample;
    samples.clear();
    samples.reserve(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        const std::uint8_t* p = pcm + i * bytes_per_sample;
        float v = 0.0f;
        if (bits == 8) {
            v = (static_cast<int>(p[0]) - 128) / 128.0f;
        } else if (bits == 16) {
            v = static_cast<float>(static_cast<std::int16_t>(read_u16(p))) / 32768.0f;
        } else if (bits == 24) {
            std::int32_t s = static_cast<std::int32_t>(p[0]) |
                             (static_cast<std::int32_t>(p[1]) << 8) |
                             (static_cast<std::int32_t>(p[2]) << 16);
            if (s & 0x800000) s |= ~0xFFFFFF;
            v = static_cast<float>(s) / 8388608.0f;
        } else if (bits == 32) {
            const std::uint32_t u = read_u32(p);
            v = static_cast<float>(static_cast<std::int32_t>(u)) / 2147483648.0f;
        }
        samples.push_back(std::clamp(v, -1.0f, 1.0f));
    }
    sample_rate = sr;
    channels = ch;
    return true;
}

std::vector<float> synthesize_wave(double freq, double duration, int waveform, int sr,
                                   int channels, double amp) {
    if (sr <= 0 || channels <= 0 || duration <= 0.0) return {};
    const std::size_t frames =
        static_cast<std::size_t>(std::llround(std::max(0.0, duration) * sr));
    if (frames == 0) return {};
    std::vector<float> out(frames * static_cast<std::size_t>(channels), 0.0f);
    const double f = std::max(0.0, freq);
    const double env_n = std::max(1.0, 0.005 * sr);  // 5ms 淡入淡出
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(sr);
        const double phase = f * t;
        double v = 0.0;
        if (waveform == 1) {
            v = std::fmod(phase, 1.0) < 0.5 ? 1.0 : -1.0;
        } else if (waveform == 2) {
            const double u = std::fmod(phase, 1.0);
            v = u < 0.5 ? (4.0 * u - 1.0) : (3.0 - 4.0 * u);
        } else {
            v = std::sin(2.0 * kPi * phase);
        }
        // 包络：起止各 5ms 线性淡入淡出
        double env = 1.0;
        const double d = static_cast<double>(frames);
        if (i < env_n) env = static_cast<double>(i) / env_n;
        if (d - 1.0 - static_cast<double>(i) < env_n) {
            env = std::min(env, (d - 1.0 - static_cast<double>(i)) / env_n);
        }
        const float s = static_cast<float>(v * amp * env);
        for (int c = 0; c < channels; ++c) out[i * static_cast<std::size_t>(channels) + c] = s;
    }
    return out;
}

std::vector<float> synthesize_sine(double freq, double duration, int sr, int channels,
                                   double amp) {
    return synthesize_wave(freq, duration, 0, sr, channels, amp);
}
std::vector<float> synthesize_square(double freq, double duration, int sr, int channels,
                                     double amp) {
    return synthesize_wave(freq, duration, 1, sr, channels, amp);
}
std::vector<float> synthesize_triangle(double freq, double duration, int sr, int channels,
                                       double amp) {
    return synthesize_wave(freq, duration, 2, sr, channels, amp);
}

double audio_mix_duration(const std::vector<AudioClip>& clips) {
    double d = 0.0;
    for (const auto& c : clips) d = std::max(d, c.start_time + c.duration());
    return d;
}

std::vector<float> mix_audio(const std::vector<AudioClip>& clips, int sr, int channels) {
    if (sr <= 0 || channels <= 0 || clips.empty()) return {};
    const double total = audio_mix_duration(clips);
    if (total <= 0.0) return {};
    const std::size_t out_frames =
        static_cast<std::size_t>(std::llround(total * static_cast<double>(sr)));
    std::vector<double> acc(out_frames * static_cast<std::size_t>(channels), 0.0);
    for (const auto& clip : clips) {
        if (clip.sample_rate <= 0 || clip.channels <= 0 || clip.samples.empty()) continue;
        const double ratio = static_cast<double>(clip.sample_rate) / static_cast<double>(sr);
        const std::size_t clip_frames =
            clip.samples.size() / static_cast<std::size_t>(clip.channels);
        if (clip_frames == 0) continue;
        const std::size_t start_frame =
            static_cast<std::size_t>(std::llround(std::max(0.0, clip.start_time) * sr));
        const std::size_t copy_frames = std::min(
            out_frames > start_frame ? out_frames - start_frame : 0,
            static_cast<std::size_t>(std::ceil(static_cast<double>(clip_frames) / ratio)) + 1);
        for (std::size_t i = 0; i < copy_frames; ++i) {
            const double src_pos = static_cast<double>(i) * ratio;
            const auto i0 = static_cast<std::size_t>(src_pos);
            if (i0 >= clip_frames) break;
            const auto i1 = std::min(clip_frames - 1, i0 + 1);
            const double fr = src_pos - static_cast<double>(i0);
            for (int c = 0; c < channels; ++c) {
                const int sc = std::min(c, clip.channels - 1);
                const double s0 = clip.samples[i0 * static_cast<std::size_t>(clip.channels) +
                                                static_cast<std::size_t>(sc)];
                const double s1 = clip.samples[i1 * static_cast<std::size_t>(clip.channels) +
                                                static_cast<std::size_t>(sc)];
                const double s = s0 + (s1 - s0) * fr;
                acc[(start_frame + i) * static_cast<std::size_t>(channels) +
                    static_cast<std::size_t>(c)] += s * clip.volume;
            }
        }
    }
    std::vector<float> out(acc.size(), 0.0f);
    for (std::size_t i = 0; i < acc.size(); ++i) {
        out[i] = static_cast<float>(std::clamp(acc[i], -1.0, 1.0));
    }
    return out;
}

}  // namespace mathanim
