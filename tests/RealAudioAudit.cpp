#include "../Source/DSP/TuneEngine.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
bool countAudioAllocations = false;
std::size_t audioAllocations = 0;

std::uint16_t readU16 (const unsigned char* p) { return (std::uint16_t) p[0] | ((std::uint16_t) p[1] << 8); }
std::uint32_t readU32 (const unsigned char* p) { return (std::uint32_t) p[0] | ((std::uint32_t) p[1] << 8) | ((std::uint32_t) p[2] << 16) | ((std::uint32_t) p[3] << 24); }

struct AudioFile
{
    int sampleRate = 0, channels = 0, encoding = 0, bitDepth = 0;
    std::vector<std::array<float, 2>> samples;
};

AudioFile readPcm16Wav (const char* path)
{
    std::ifstream file (path, std::ios::binary);
    char header[12] {};
    file.read (header, sizeof header);
    if (! file || std::string (header, 4) != "RIFF" || std::string (header + 8, 4) != "WAVE")
        throw std::runtime_error ("Input is not a RIFF/WAVE file.");

    AudioFile audio;
    std::vector<unsigned char> data;
    while (file)
    {
        char id[4] {};
        unsigned char sizeBytes[4] {};
        file.read (id, 4);
        file.read ((char*) sizeBytes, 4);
        if (! file) break;
        const auto size = readU32 (sizeBytes);

        if (std::string (id, 4) == "fmt ")
        {
            std::vector<unsigned char> fmt (size);
            file.read ((char*) fmt.data(), size);
            if (! file || size < 16) throw std::runtime_error ("Invalid WAV format chunk.");
            audio.encoding = readU16 (fmt.data());
            audio.channels = readU16 (fmt.data() + 2);
            audio.sampleRate = (int) readU32 (fmt.data() + 4);
            audio.bitDepth = readU16 (fmt.data() + 14);
        }
        else if (std::string (id, 4) == "data")
        {
            data.resize (size);
            file.read ((char*) data.data(), size);
            if (! file) throw std::runtime_error ("Truncated WAV data chunk.");
        }
        else
            file.seekg (size, std::ios::cur);

        if (size & 1) file.seekg (1, std::ios::cur);
    }

    if (audio.encoding != 1 || audio.bitDepth != 16 || (audio.channels != 1 && audio.channels != 2))
        throw std::runtime_error ("This audit reader supports mono/stereo 16-bit PCM WAV only.");

    const auto stride = (std::size_t) audio.channels * 2;
    audio.samples.resize (data.size() / stride);
    for (std::size_t i = 0; i < audio.samples.size(); ++i)
        for (int c = 0; c < 2; ++c)
        {
            const int sourceChannel = audio.channels == 1 ? 0 : c;
            const auto raw = readU16 (data.data() + i * stride + sourceChannel * 2);
            audio.samples[i][(std::size_t) c] = (float) (std::int16_t) raw / 32768.0f;
        }
    return audio;
}

std::vector<std::array<float, 2>> resample (const AudioFile& input, int outputRate)
{
    const auto count = (std::size_t) std::llround ((double) input.samples.size() * outputRate / input.sampleRate);
    std::vector<std::array<float, 2>> output (count);
    for (std::size_t i = 0; i < count; ++i)
    {
        const double position = (double) i * input.sampleRate / outputRate;
        const auto left = (std::size_t) position;
        const float fraction = (float) (position - left);
        const auto right = std::min (left + 1, input.samples.size() - 1);
        for (int c = 0; c < 2; ++c)
            output[i][(std::size_t) c] = input.samples[left][(std::size_t) c]
                                       + fraction * (input.samples[right][(std::size_t) c] - input.samples[left][(std::size_t) c]);
    }
    return output;
}

void writePcm16Wav (const char* path, const std::vector<float>& left, const std::vector<float>& right, int sampleRate, std::size_t latency)
{
    const auto frames = left.size() > latency ? left.size() - latency : 0;
    const std::uint32_t dataBytes = (std::uint32_t) (frames * 4), riffBytes = 36 + dataBytes;
    const std::uint32_t formatBytes = 16, byteRate = (std::uint32_t) sampleRate * 4;
    const std::uint16_t format = 1, channels = 2, align = 4, bits = 16;
    std::ofstream file (path, std::ios::binary);
    file.write ("RIFF", 4); file.write ((char*) &riffBytes, 4); file.write ("WAVEfmt ", 8);
    file.write ((char*) &formatBytes, 4); file.write ((char*) &format, 2); file.write ((char*) &channels, 2);
    file.write ((char*) &sampleRate, 4); file.write ((char*) &byteRate, 4); file.write ((char*) &align, 2); file.write ((char*) &bits, 2);
    file.write ("data", 4); file.write ((char*) &dataBytes, 4);
    for (std::size_t i = 0; i < frames; ++i)
        for (const float x : { left[i + latency], right[i + latency] })
        {
            const auto sample = (std::int16_t) std::lround (std::clamp (x, -1.0f, 1.0f) * 32767.0f);
            file.write ((const char*) &sample, 2);
        }
    if (! file) throw std::runtime_error ("Could not write processed WAV output.");
}

void run (const std::vector<std::array<float, 2>>& input, int sampleRate, int blockSize,
          int key, int scale, const char* outputPath)
{
    std::vector<float> left (input.size()), right (input.size());
    for (std::size_t i = 0; i < input.size(); ++i) { left[i] = input[i][0]; right[i] = input[i][1]; }

    aura::TuneEngine engine;
    engine.prepare (sampleRate, 2);
    aura::TuneSettings settings;
    settings.key = key;
    settings.scale = scale;
    settings.retuneMs = 40.0f;
    settings.transitionMs = 60.0f;
    engine.setSettings (settings);

    audioAllocations = 0;
    std::size_t voicedBlocks = 0;
    const auto started = std::chrono::steady_clock::now();
    countAudioAllocations = true;
    for (std::size_t offset = 0; offset < left.size(); offset += (std::size_t) blockSize)
    {
        const int n = (int) std::min<std::size_t> ((std::size_t) blockSize, left.size() - offset);
        float* channels[] = { left.data() + offset, right.data() + offset };
        engine.process (channels, 2, n);
        if (engine.getTelemetry().voiced) ++voicedBlocks;
    }
    countAudioAllocations = false;
    const double elapsed = std::chrono::duration<double> (std::chrono::steady_clock::now() - started).count();

    const auto latency = (std::size_t) engine.getLatencySamples();
    const auto usable = left.size() > latency ? left.size() - latency : 0;
    aura::YinPitchDetector inputDetector, outputDetector;
    inputDetector.prepare (sampleRate, 60.0f, 1100.0f);
    outputDetector.prepare (sampleRate, 60.0f, 1100.0f);
    inputDetector.setSearchRange (60.0f, 1100.0f);
    outputDetector.setSearchRange (60.0f, 1100.0f);
    aura::ScaleQuantizer quantizer;
    quantizer.setMask (engine.getActiveMask());
    double inputPitchError = 0.0, outputPitchError = 0.0;
    std::size_t inputPitchFrames = 0, outputPitchFrames = 0, inputInTune = 0, outputInTune = 0;
    for (std::size_t i = 0; i < usable; ++i)
    {
        const float inputMono = 0.5f * (input[i][0] + input[i][1]);
        const float outputMono = 0.5f * (left[i + latency] + right[i + latency]);
        const auto measurePitch = [&quantizer] (aura::YinPitchDetector& detector, float sample,
                                                 double& sum, std::size_t& count, std::size_t& inTune)
        {
            if (! detector.pushSample (sample) || detector.getFrequency() <= 0.0f || detector.getConfidence() < 0.8f)
                return;
            const float midi = 69.0f + 12.0f * std::log2 (detector.getFrequency() / 440.0f);
            const int nearest = quantizer.nearest (midi);
            if (nearest < 0) return;
            const double cents = std::abs (midi - nearest) * 100.0;
            sum += cents;
            ++count;
            if (cents <= 25.0) ++inTune;
        };
        measurePitch (inputDetector, inputMono, inputPitchError, inputPitchFrames, inputInTune);
        measurePitch (outputDetector, outputMono, outputPitchError, outputPitchFrames, outputInTune);
    }

    double inputEnergy = 0.0, outputEnergy = 0.0, minWindowRatio = 1.0e9, maxWindowRatio = 0.0;
    double inputMaxStep = 0.0, outputMaxStep = 0.0;
    float inputPeak = 0.0f, outputPeak = 0.0f;
    std::size_t nonFinite = 0, inputLargeSteps = 0, outputLargeSteps = 0;

    for (std::size_t i = 0; i < usable; ++i)
        for (int c = 0; c < 2; ++c)
        {
            const float x = input[i][(std::size_t) c];
            const float y = c == 0 ? left[i + latency] : right[i + latency];
            if (! std::isfinite (y)) ++nonFinite;
            inputEnergy += (double) x * x;
            outputEnergy += (double) y * y;
            inputPeak = std::max (inputPeak, std::abs (x));
            outputPeak = std::max (outputPeak, std::abs (y));
            if (i > 0)
            {
                const double dx = std::abs (input[i][(std::size_t) c] - input[i - 1][(std::size_t) c]);
                const double dy = std::abs ((c == 0 ? left[i + latency] : right[i + latency])
                                          - (c == 0 ? left[i + latency - 1] : right[i + latency - 1]));
                inputMaxStep = std::max (inputMaxStep, dx);
                outputMaxStep = std::max (outputMaxStep, dy);
                if (dx > 0.1) ++inputLargeSteps;
                if (dy > 0.1) ++outputLargeSteps;
            }
        }

    const auto window = (std::size_t) std::max (1, sampleRate / 100);
    for (std::size_t start = 0; start + window < usable; start += window)
    {
        double xEnergy = 0.0, yEnergy = 0.0;
        for (std::size_t i = start; i < start + window; ++i)
            for (int c = 0; c < 2; ++c)
            {
                const double x = input[i][(std::size_t) c];
                const double y = c == 0 ? left[i + latency] : right[i + latency];
                xEnergy += x * x; yEnergy += y * y;
            }
        const double inputRms = std::sqrt (xEnergy / (window * 2));
        if (inputRms > 0.003)
        {
            const double ratio = std::sqrt (yEnergy / (window * 2)) / inputRms;
            minWindowRatio = std::min (minWindowRatio, ratio);
            maxWindowRatio = std::max (maxWindowRatio, ratio);
        }
    }

    if (outputPath != nullptr) writePcm16Wav (outputPath, left, right, sampleRate, latency);
    const double inputRms = std::sqrt (inputEnergy / std::max<std::size_t> (1, usable * 2));
    const double outputRms = std::sqrt (outputEnergy / std::max<std::size_t> (1, usable * 2));
    const double realtimePercent = elapsed * sampleRate * 100.0 / std::max<std::size_t> (1, left.size());
    std::printf ("sr=%d block=%d latency=%zu/%.2fms pitchErr=%.1f->%.1f cents inTune25=%.1f%%->%.1f%% RMS=%.5f->%.5f (%.3f) peak=%.4f->%.4f min/max10ms=%.3f/%.3f maxStep=%.4f->%.4f steps>0.1=%zu->%zu nonfinite=%zu processAllocs=%zu voicedBlockPct=%.1f CPU=%.2f%% realtime\n",
                 sampleRate, blockSize, latency, latency * 1000.0 / sampleRate,
                 inputPitchFrames > 0 ? inputPitchError / inputPitchFrames : 0.0,
                 outputPitchFrames > 0 ? outputPitchError / outputPitchFrames : 0.0,
                 inputPitchFrames > 0 ? 100.0 * inputInTune / inputPitchFrames : 0.0,
                 outputPitchFrames > 0 ? 100.0 * outputInTune / outputPitchFrames : 0.0,
                 inputRms, outputRms,
                 outputRms / std::max (inputRms, 1.0e-12), inputPeak, outputPeak, minWindowRatio, maxWindowRatio,
                 inputMaxStep, outputMaxStep, inputLargeSteps, outputLargeSteps, nonFinite, audioAllocations,
                 100.0 * voicedBlocks / std::max<std::size_t> (1, (left.size() + blockSize - 1) / blockSize), realtimePercent);
}
} // namespace

void* operator new (std::size_t size)
{
    if (countAudioAllocations) ++audioAllocations;
    if (void* p = std::malloc (size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t size)
{
    if (countAudioAllocations) ++audioAllocations;
    if (void* p = std::malloc (size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

int main (int argc, char** argv)
{
    try
    {
        if (argc < 2) throw std::runtime_error ("Usage: RealAudioAudit input.wav [processed-output.wav [sample-rate [block-size]]]");
        const auto input = readPcm16Wav (argv[1]);
        std::printf ("Input PCM16 %d Hz, %d channel(s), %.3f s, %zu frames\n", input.sampleRate, input.channels,
                     (double) input.samples.size() / input.sampleRate, input.samples.size());

        aura::TuneEngine detector;
        detector.prepare (input.sampleRate, 2);
        aura::TuneSettings listen;
        listen.bypass = true;
        listen.scale = aura::ScaleQuantizer::Chromatic;
        detector.setSettings (listen);
        std::vector<float> left (input.samples.size()), right (input.samples.size());
        for (std::size_t i = 0; i < input.samples.size(); ++i) { left[i] = input.samples[i][0]; right[i] = input.samples[i][1]; }
        for (std::size_t offset = 0; offset < left.size(); offset += 512)
        {
            const int n = (int) std::min<std::size_t> (512, left.size() - offset);
            float* channels[] = { left.data() + offset, right.data() + offset };
            detector.process (channels, 2, n);
        }
        const auto keyEstimate = aura::TuneEngine::estimateKey (detector.getNoteHistogram());
        std::printf ("Key analysis: root=%d scale=%d confidence=%.3f reliable=%s voicedData=%.2fs monophony=%.3f\n",
                     keyEstimate.key, keyEstimate.scale, keyEstimate.confidence, keyEstimate.reliable ? "yes" : "no",
                     keyEstimate.seconds, detector.getMonophonyRatio());
        const int key = keyEstimate.key;
        const int scale = keyEstimate.scale;
        if (! keyEstimate.reliable)
            std::printf ("WARNING: key is uncertain; DSP run uses the best candidate only for a test: root=%d scale=%d.\n", key, scale);

        const int sampleRateFilter = argc > 3 ? std::atoi (argv[3]) : 0;
        const int blockSizeFilter = argc > 4 ? std::atoi (argv[4]) : 0;
        for (const int sampleRate : { 44100, 48000, 96000 })
        {
            if (sampleRateFilter != 0 && sampleRate != sampleRateFilter) continue;
            const auto converted = resample (input, sampleRate);
            for (const int blockSize : { 64, 128, 256, 512, 1024 })
            {
                if (blockSizeFilter != 0 && blockSize != blockSizeFilter) continue;
                const bool save = argc > 2 && sampleRate == input.sampleRate && blockSize == 512;
                run (converted, sampleRate, blockSize, key, scale, save ? argv[2] : nullptr);
            }
        }
        return 0;
    }
    catch (const std::exception& e)
    {
        countAudioAllocations = false;
        std::fprintf (stderr, "AUDIO_AUDIT_ERROR: %s\n", e.what());
        return 2;
    }
}
