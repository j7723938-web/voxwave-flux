#include "WavetableData.h"

namespace flux
{
//==============================================================================
CycleFFT::CycleFFT() : buffer ((size_t) WavetableData::frameSize * 2, 0.0f)
{
    // Calibrate the inverse scale: a unit impulse at DC must come back as 1.0
    std::vector<std::complex<float>> bins ((size_t) WavetableData::numBins, { 0.0f, 0.0f });
    bins[0] = { 1.0f, 0.0f };
    std::fill (buffer.begin(), buffer.end(), 0.0f);
    std::memcpy (buffer.data(), bins.data(), sizeof (float) * 2 * (size_t) WavetableData::numBins);
    fft.performRealOnlyInverseTransform (buffer.data());
    inverseScale = std::abs (buffer[0]) > 1.0e-12f ? 1.0f / (buffer[0] * (float) WavetableData::frameSize) : 1.0f;
    // After calibration a spectrum produced by forward() round-trips exactly:
    // forward() is unscaled (sum), so inverse must divide by N.
}

void CycleFFT::forward (const float* time, std::complex<float>* bins)
{
    std::fill (buffer.begin(), buffer.end(), 0.0f);
    std::memcpy (buffer.data(), time, sizeof (float) * WavetableData::frameSize);
    fft.performRealOnlyForwardTransform (buffer.data(), true);
    std::memcpy (bins, buffer.data(), sizeof (float) * 2 * (size_t) WavetableData::numBins);
}

void CycleFFT::inverse (const std::complex<float>* bins, float* time)
{
    std::memcpy (buffer.data(), bins, sizeof (float) * 2 * (size_t) WavetableData::numBins);
    std::fill (buffer.begin() + 2 * WavetableData::numBins, buffer.end(), 0.0f);
    fft.performRealOnlyInverseTransform (buffer.data());
    const float scale = inverseScale;
    for (int i = 0; i < WavetableData::frameSize; ++i)
        time[i] = buffer[(size_t) i] * scale;
}

//==============================================================================
WavetableData::Ptr WavetableData::fromFrames (const juce::String& tableName, const float* samples, int frames, bool normalise)
{
    frames = juce::jlimit (1, maxFrames, frames);

    std::shared_ptr<WavetableData> t (new WavetableData());
    t->name = tableName;
    t->numFrames = frames;
    t->time.assign (samples, samples + (size_t) frames * frameSize);

    // Remove DC per frame, sanitise
    float peak = 0.0f;
    for (int f = 0; f < frames; ++f)
    {
        float* x = t->time.data() + (size_t) f * frameSize;
        double sum = 0.0;
        for (int i = 0; i < frameSize; ++i)
        {
            if (! std::isfinite (x[i])) x[i] = 0.0f;
            sum += x[i];
        }
        const auto mean = (float) (sum / frameSize);
        for (int i = 0; i < frameSize; ++i)
        {
            x[i] -= mean;
            peak = juce::jmax (peak, std::abs (x[i]));
        }
    }

    if (normalise && peak > 1.0e-6f)
        for (auto& v : t->time)
            v /= peak;

    t->spectra.resize ((size_t) frames * numBins);
    CycleFFT fft;
    for (int f = 0; f < frames; ++f)
    {
        auto* bins = t->spectra.data() + (size_t) f * numBins;
        fft.forward (t->time.data() + (size_t) f * frameSize, bins);
        bins[0] = { 0.0f, 0.0f };
    }

    return t;
}

namespace
{
    /** Cubic (Catmull-Rom) resampling of one periodic cycle to 2048 samples. */
    void resampleCycle (const float* in, int inSize, float* out)
    {
        for (int i = 0; i < WavetableData::frameSize; ++i)
        {
            const double pos = (double) i * inSize / WavetableData::frameSize;
            const int i1 = (int) pos;
            const float f = (float) (pos - i1);
            auto at = [&] (int k) { return in[((k % inSize) + inSize) % inSize]; };
            const float y0 = at (i1 - 1), y1 = at (i1), y2 = at (i1 + 1), y3 = at (i1 + 2);
            out[i] = y1 + 0.5f * f * (y2 - y0 + f * (2.0f * y0 - 5.0f * y1 + 4.0f * y2 - y3 + f * (3.0f * (y1 - y2) + y3 - y0)));
        }
    }

    /** Reads the frame size from a Serum "clm " chunk ("<!>2048 ..."), 0 if none. */
    int readClmFrameSize (const juce::File& file)
    {
        juce::FileInputStream in (file);
        if (! in.openedOk() || in.readInt() != (int) juce::ByteOrder::littleEndianInt ("RIFF"))
            return 0;
        in.readInt();
        if (in.readInt() != (int) juce::ByteOrder::littleEndianInt ("WAVE"))
            return 0;

        while (! in.isExhausted())
        {
            const auto id = in.readInt();
            const auto size = (juce::uint32) in.readInt();
            if (id == (int) juce::ByteOrder::littleEndianInt ("clm "))
            {
                juce::MemoryBlock mb;
                in.readIntoMemoryBlock (mb, (ssize_t) juce::jmin<juce::uint32> (size, 256));
                const auto text = mb.toString();
                if (text.startsWith ("<!>"))
                    return text.substring (3).getIntValue();
                return 0;
            }
            if (! in.setPosition (in.getPosition() + size + (size & 1)))
                break;
        }
        return 0;
    }
}

WavetableData::Ptr WavetableData::fromAudio (const juce::String& tableName, const float* samples, int numSamples, int frameSizeHint)
{
    if (numSamples <= 0)
        return nullptr;

    int srcFrame = frameSizeHint > 0 ? frameSizeHint
                 : (numSamples % frameSize == 0 ? frameSize
                 : (numSamples <= 4096 ? numSamples : frameSize));

    srcFrame = juce::jlimit (16, numSamples, srcFrame);
    int frames = juce::jmax (1, numSamples / srcFrame);
    const int usedFrames = juce::jmin (frames, maxFrames);

    std::vector<float> out ((size_t) usedFrames * frameSize);
    for (int f = 0; f < usedFrames; ++f)
    {
        // Long audio: spread the 256 frames evenly over the file
        const int srcIndex = frames > maxFrames ? (int) ((int64_t) f * (frames - 1) / (usedFrames - 1)) : f;
        const float* src = samples + (size_t) srcIndex * (size_t) srcFrame;
        if (srcFrame == frameSize)
            std::copy (src, src + frameSize, out.data() + (size_t) f * frameSize);
        else
            resampleCycle (src, srcFrame, out.data() + (size_t) f * frameSize);
    }

    return fromFrames (tableName, out.data(), usedFrames);
}

WavetableData::Ptr WavetableData::fromFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        error = "Unsupported audio file: " + file.getFileName();
        return nullptr;
    }

    const auto length = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) maxFrames * frameSize * 8);
    if (length <= 0)
    {
        error = "The file is empty.";
        return nullptr;
    }

    juce::AudioBuffer<float> buffer ((int) reader->numChannels, length);
    reader->read (&buffer, 0, length, 0, true, true);

    // Mono sum
    std::vector<float> mono ((size_t) length);
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        juce::FloatVectorOperations::add (mono.data(), buffer.getReadPointer (c), length);
    if (buffer.getNumChannels() > 1)
        juce::FloatVectorOperations::multiply (mono.data(), 1.0f / (float) buffer.getNumChannels(), length);

    auto table = fromAudio (file.getFileNameWithoutExtension(), mono.data(), length, readClmFrameSize (file));
    if (table == nullptr)
        error = "Could not build a wavetable from " + file.getFileName();
    return table;
}

//==============================================================================
juce::MemoryBlock WavetableData::toRawFloats() const
{
    juce::MemoryBlock mb (time.size() * sizeof (float));
    auto* dst = static_cast<float*> (mb.getData());
    for (size_t i = 0; i < time.size(); ++i)
        dst[i] = juce::ByteOrder::swapIfBigEndian (time[i]);
    return mb;
}

WavetableData::Ptr WavetableData::fromRawFloats (const juce::String& tableName, const void* data, size_t numBytes)
{
    const auto count = (int) (numBytes / sizeof (float));
    const int frames = juce::jmin (maxFrames, count / frameSize);
    if (frames <= 0)
        return nullptr;

    std::vector<float> samples ((size_t) frames * frameSize);
    const auto* src = static_cast<const float*> (data);
    for (size_t i = 0; i < samples.size(); ++i)
    {
        float v;
        std::memcpy (&v, src + i, sizeof (float));
        samples[i] = juce::ByteOrder::swapIfBigEndian (v);
    }
    return fromFrames (tableName, samples.data(), frames, false);
}

juce::MemoryBlock WavetableData::toWav() const
{
    juce::MemoryOutputStream out;
    const juce::String clmText = "<!>2048 01000000 wavetable (VoxWave Flux)";
    const auto clmSize = (juce::uint32) clmText.getNumBytesAsUTF8();
    const auto dataSize = (juce::uint32) (time.size() * sizeof (float));
    const juce::uint32 fmtSize = 16;
    const juce::uint32 riffSize = 4 + (8 + fmtSize) + (8 + clmSize + (clmSize & 1)) + (8 + dataSize);

    out.write ("RIFF", 4);         out.writeInt ((int) riffSize);
    out.write ("WAVE", 4);
    out.write ("fmt ", 4);         out.writeInt ((int) fmtSize);
    out.writeShort (3);            // IEEE float
    out.writeShort (1);            // mono
    out.writeInt (44100);
    out.writeInt (44100 * 4);
    out.writeShort (4);
    out.writeShort (32);
    out.write ("clm ", 4);         out.writeInt ((int) clmSize);
    out.write (clmText.toRawUTF8(), clmSize);
    if (clmSize & 1) out.writeByte (0);
    out.write ("data", 4);         out.writeInt ((int) dataSize);
    for (auto v : time)
        out.writeFloat (v);
    return out.getMemoryBlock();
}
}
