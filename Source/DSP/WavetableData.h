#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <complex>
#include <memory>
#include <vector>

namespace flux
{
/** An immutable wavetable: up to 256 frames of 2048 samples, plus the spectrum of
    every frame (bins 0..1024). The oscillator interpolates spectra between frames
    and builds band-limited single cycles from them, so no mip-maps are stored.

    Shared between the message thread and voices through shared_ptr<const>. */
class WavetableData
{
public:
    static constexpr int frameSize = 2048;
    static constexpr int fftOrder  = 11;
    static constexpr int numBins   = frameSize / 2 + 1;   // DC .. Nyquist
    static constexpr int maxFrames = 256;

    using Ptr = std::shared_ptr<const WavetableData>;

    /** Builds a table from numFrames * 2048 samples. Removes DC and normalises the
        whole table to a peak of 1 (unless the table is silent). */
    static Ptr fromFrames (const juce::String& name, const float* samples, int numFrames, bool normalise = true);

    /** Builds a table from arbitrary audio: frameSize 2048 if the file says so (Serum "clm "
        chunk) or the length is a multiple of 2048; a short file is resampled to one cycle;
        long audio is cut into up to 256 frames. */
    static Ptr fromAudio (const juce::String& name, const float* samples, int numSamples, int frameSizeHint = 0);

    /** Loads .wav / .aiff / .flac. On failure returns nullptr and sets error. */
    static Ptr fromFile (const juce::File& file, juce::String& error);

    /** Encodes the table as a 32-bit float WAV with a Serum-compatible "clm " chunk. */
    juce::MemoryBlock toWav() const;

    /** Raw little-endian float32 frames (for base64 in presets). */
    juce::MemoryBlock toRawFloats() const;
    static Ptr fromRawFloats (const juce::String& name, const void* data, size_t numBytes);

    juce::String getName() const              { return name; }
    juce::String getFactoryName() const       { return factoryName; }   // empty for user/imported tables
    int getNumFrames() const noexcept         { return numFrames; }
    const float* getFrame (int i) const noexcept { return time.data() + (size_t) juce::jlimit (0, numFrames - 1, i) * frameSize; }
    const std::complex<float>* getSpectrum (int i) const noexcept
    {
        return spectra.data() + (size_t) juce::jlimit (0, numFrames - 1, i) * numBins;
    }

    /** Factory tables are referenced by name in presets instead of being embedded. */
    void setFactoryName (const juce::String& n)  { factoryName = n; }

private:
    WavetableData() = default;

    juce::String name, factoryName;
    int numFrames = 0;
    std::vector<float> time;
    std::vector<std::complex<float>> spectra;
};

//==============================================================================
/** Real FFT helper for 2048-sample cycles with a calibrated inverse scale, so the
    result is identical whether JUCE uses vDSP or its fallback engine. Not thread-safe
    (the fallback engine locks internally): use one instance per thread. */
class CycleFFT
{
public:
    CycleFFT();

    /** time[2048] -> bins[1025] */
    void forward (const float* time, std::complex<float>* bins);
    /** bins[1025] -> time[2048] */
    void inverse (const std::complex<float>* bins, float* time);

private:
    juce::dsp::FFT fft { WavetableData::fftOrder };
    std::vector<float> buffer;
    float inverseScale = 1.0f;
};
}
