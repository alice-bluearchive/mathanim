#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "mathanim/export.hpp"

namespace mathanim {

// ---------------------------------------------------------------------------
// 轻量音频层（无第三方依赖）
//
// 只做两件事：
//   1. 自研 PCM16 WAV 读写 + 简单波形合成 / 混音（Scene::add_sound / add_sine_wave）
//   2. MP4/WebM 导出时把混好的 WAV 交给 ffmpeg 做 AAC/Opus 合成
//
// 样本统一用 float 交错存放：[-1, 1]，双声道时 L,R,L,R...
// ---------------------------------------------------------------------------
struct MATHANIM_API AudioClip {
    std::vector<float> samples;  ///< 交错样本（float，[-1,1]）
    int sample_rate{44100};
    int channels{2};
    double start_time{0.0};  ///< 在场景时间轴上的起始秒
    double volume{1.0};

    double duration() const {
        if (sample_rate <= 0 || channels <= 0) return 0.0;
        return static_cast<double>(samples.size()) /
               static_cast<double>(sample_rate * channels);
    }
};

/// 写 PCM16 WAV（samples 为 [-1,1] 交错 float）
MATHANIM_API bool write_wav(const std::string& path, const std::vector<float>& samples,
                            int sample_rate = 44100, int channels = 2);

/// 读 PCM16 / PCM8 / PCM32 WAV；读出的样本归一化成 float 交错数据
MATHANIM_API bool read_wav(const std::string& path, std::vector<float>& samples,
                           int& sample_rate, int& channels);

/// 合成波形：频率 freq（Hz）、时长 duration（秒）、采样率 sr、幅度 amp（0..1）；
/// 自带 5ms 淡入/淡出包络避免爆音。waveform: 0=正弦 1=方波 2=三角波
MATHANIM_API std::vector<float> synthesize_wave(double freq, double duration, int waveform = 0,
                                                 int sr = 44100, int channels = 2,
                                                 double amp = 0.45);

MATHANIM_API std::vector<float> synthesize_sine(double freq, double duration, int sr = 44100,
                                                 int channels = 2, double amp = 0.45);
MATHANIM_API std::vector<float> synthesize_square(double freq, double duration, int sr = 44100,
                                                   int channels = 2, double amp = 0.45);
MATHANIM_API std::vector<float> synthesize_triangle(double freq, double duration, int sr = 44100,
                                                     int channels = 2, double amp = 0.45);

/// 把多个带 start_time / volume 的片段混成一条时间轴（样本率统一到 sr / channels）
MATHANIM_API std::vector<float> mix_audio(const std::vector<AudioClip>& clips, int sr = 44100,
                                           int channels = 2);

/// 片段总时长（按 start_time + duration 取最大）
MATHANIM_API double audio_mix_duration(const std::vector<AudioClip>& clips);

}  // namespace mathanim
