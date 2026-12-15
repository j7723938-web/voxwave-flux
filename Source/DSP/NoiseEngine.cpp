#include "NoiseEngine.h"

namespace flux
{
//==============================================================================
SampleData::Ptr SampleData::fromFile (const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Unsupported audio file: " + file.getFileName();
        return nullptr;
    }

    const auto length = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * maxSeconds));
    if (length <= 0)
    {
        error = "The file is empty.";
        return nullptr;
    }

    auto s = std::make_shared<SampleData>();
    s->name = file.getFileNameWithoutExtension();
    s->sampleRate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
    s->audio.setSize (juce::jmin (2, (int) reader->numChannels), length);
    reader->read (&s->audio, 0, length, 0, true, s->audio.getNumChannels() > 1);

    // Normalise to -1 dBFS peak
    const auto peak = s->audio.getMagnitude (0, length);
    if (peak > 1.0e-5f)
        s->audio.applyGain (0.89f / peak);
    return s;
}

SampleData::Ptr SampleData::fromInterleaved (const juce::String& n, const float* left, const float* right, int numSamples, double rate)
{
    if (numSamples <= 0 || left == nullptr)
        return nullptr;

    auto s = std::make_shared<SampleData>();
    s->name = n;
    s->sampleRate = rate > 0 ? rate : 44100.0;
    s->audio.setSize (right != nullptr ? 2 : 1, numSamples);
    s->audio.copyFrom (0, 0, left, numSamples);
    if (right != nullptr)
        s->audio.copyFrom (1, 0, right, numSamples);
    return s;
}

juce::MemoryBlock SampleData::toWav() const
{
    juce::MemoryBlock block;
    {
        auto stream = std::make_unique<juce::MemoryOutputStream> (block, false);
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sampleRate,
                                                                             (unsigned int) audio.getNumChannels(), 16, {}, 0));
        if (writer != nullptr)
        {
            stream.release();   // owned by the writer now
            writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
        }
    }
    return block;
}

SampleData::Ptr SampleData::fromWav (const juce::String& n, const juce::MemoryBlock& data)
{
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (new juce::MemoryInputStream (data, false), true));
    if (reader == nullptr)
        return nullptr;

    const auto length = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * maxSeconds));
    auto s = std::make_shared<SampleData>();
    s->name = n;
    s->sampleRate = reader->sampleRate;
    s->audio.setSize (juce::jmin (2, (int) reader->numChannels), juce::jmax (1, length));
    reader->read (&s->audio, 0, length, 0, true, s->audio.getNumChannels() > 1);
    return s;
}

//==============================================================================
void NoiseEngine::prepare (double sampleRate)
{
    sr = sampleRate;
    colL = colR = {};
    lpL = lpR = hpL = hpR = 0.0f;
}

void NoiseEngine::noteOn (juce::Random& rng, const SampleData* s, float startPosition)
{
    seed = (uint32_t) rng.nextInt();
    seed2 = (uint32_t) rng.nextInt();
    sample = s;
    sampleDone = false;
    samplePos = s != nullptr ? juce::jlimit (0.0, 1.0, (double) startPosition) * (s->audio.getNumSamples() - 1) : 0.0;
    colL = colR = {};
}

void NoiseEngine::setParams (const Params& p, const SampleData* s) noexcept
{
    params = p;
    sample = s;

    lpCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (20.0f, (float) sr * 0.49f, p.lowpass) / (float) sr);
    hpCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (5.0f, (float) sr * 0.49f, p.highpass) / (float) sr);
    hasHighpass = p.highpass > 21.0f;

    const float angle = (juce::jlimit (-1.0f, 1.0f, p.pan) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    const float level = p.level * p.level;
    gainL = level * std::cos (angle) * juce::MathConstants<float>::sqrt2;
    gainR = level * std::sin (angle) * juce::MathConstants<float>::sqrt2;

    crackleProb = 0.0002f + p.color * p.color * 0.02f;
    staticRate = (5.0f + p.color * 80.0f) / (float) sr;
    digitalStep = juce::jlimit (0.0001f, 1.0f, 300.0f * std::exp2 (p.color * 7.0f) * p.rate / (float) sr);
}

float NoiseEngine::colourSample (Colour& c, float w) noexcept
{
    switch (params.type)
    {
        case 1:   // Pink (Paul Kellet, economy)
            c.b0 = 0.99765f * c.b0 + w * 0.0990460f;
            c.b1 = 0.96300f * c.b1 + w * 0.2965164f;
            c.b2 = 0.57000f * c.b2 + w * 1.0526913f;
            return (c.b0 + c.b1 + c.b2 + w * 0.1848f) * 0.25f;

        case 2:   // Brown
            c.brown = (c.brown + 0.02f * w) / 1.02f;
            return c.brown * 3.5f;

        case 3:   // Blue: differentiated pink
        {
            c.b0 = 0.99765f * c.b0 + w * 0.0990460f;
            c.b1 = 0.96300f * c.b1 + w * 0.2965164f;
            c.b2 = 0.57000f * c.b2 + w * 1.0526913f;
            const float pink = (c.b0 + c.b1 + c.b2 + w * 0.1848f) * 0.25f;
            const float out = (pink - c.prevPink) * 1.6f;
            c.prevPink = pink;
            return out;
        }

        case 4:   // Violet: differentiated white
        {
            const float out = (w - c.prevWhite) * 0.5f;
            c.prevWhite = w;
            return out;
        }

        case 5:   // Crackle: sparse decaying impulses
        {
            if (std::abs (w) < crackleProb)
                c.crackle = (w >= 0 ? 1.0f : -1.0f) * (0.3f + 0.7f * std::abs (white2()));
            c.crackle *= 0.6f + 0.3f * params.color;
            return c.crackle;
        }

        case 6:   // Static: white noise gated by a jittery envelope
        {
            c.holdCounter += staticRate;
            if (c.holdCounter >= 1.0f)
            {
                c.holdCounter -= 1.0f;
                const float r = std::abs (white2());
                c.staticTarget = r > 0.6f ? 1.0f : r * 0.3f;
            }
            c.staticGate += 0.01f * (c.staticTarget - c.staticGate);
            return w * c.staticGate;
        }

        case 7:   // Digital: sample & hold noise, 3-bit
        {
            c.holdCounter += digitalStep;
            if (c.holdCounter >= 1.0f)
            {
                c.holdCounter -= 1.0f;
                c.held = std::round (w * 4.0f) / 4.0f;
            }
            return c.held * 0.8f;
        }

        case 0:
        default:
            return w;
    }
}

void NoiseEngine::generate (float& a, float& b) noexcept
{
    if (params.type == 8)   // Sample
    {
        a = b = 0.0f;
        if (sample == nullptr || sampleDone)
            return;

        const int n = sample->audio.getNumSamples();
        const int i0 = (int) samplePos;
        const float f = (float) (samplePos - i0);
        const int i1 = i0 + 1 < n ? i0 + 1 : (params.loop ? 0 : i0);
        const float* l = sample->audio.getReadPointer (0);
        const float* r = sample->audio.getReadPointer (sample->audio.getNumChannels() > 1 ? 1 : 0);
        a = l[i0] + f * (l[i1] - l[i0]);
        b = r[i0] + f * (r[i1] - r[i0]);

        // Width (mid/side)
        const float mid = 0.5f * (a + b), side = 0.5f * (a - b) * params.width;
        a = mid + side;
        b = mid - side;

        samplePos += params.rate * sample->sampleRate / sr;
        if (samplePos >= n - 1)
        {
            if (params.loop) samplePos = std::fmod (samplePos, (double) (n - 1));
            else sampleDone = true;
        }
        return;
    }

    const float w1 = white();
    const float w2 = white2();
    a = colourSample (colL, w1);
    const float other = colourSample (colR, w2);
    b = a + params.width * (other - a);
}
}
