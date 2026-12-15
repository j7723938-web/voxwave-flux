#include "LFOEngine.h"
#include "EnvelopeGenerator.h"

namespace flux
{
void LfoShapeData::sanitise()
{
    for (auto& p : points)
    {
        p.x = juce::jlimit (0.0f, 1.0f, std::isfinite (p.x) ? p.x : 0.0f);
        p.y = juce::jlimit (0.0f, 1.0f, std::isfinite (p.y) ? p.y : 0.0f);
        p.curve = juce::jlimit (-1.0f, 1.0f, std::isfinite (p.curve) ? p.curve : 0.0f);
    }

    std::stable_sort (points.begin(), points.end(), [] (const Point& a, const Point& b) { return a.x < b.x; });

    if (points.size() < 2)
        points = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } };

    points.front().x = 0.0f;
    points.back().x = 1.0f;

    if (points.size() > 64)
        points.resize (64);
}

float LfoShapeData::evaluate (float x) const
{
    if (points.empty())
        return 0.0f;

    x = juce::jlimit (0.0f, 1.0f, x);
    for (size_t i = 0; i + 1 < points.size(); ++i)
    {
        const auto& a = points[i];
        const auto& b = points[i + 1];
        if (x <= b.x)
        {
            const float w = b.x - a.x;
            const float t = w > 1.0e-6f ? (x - a.x) / w : 1.0f;
            return a.y + (b.y - a.y) * EnvelopeGenerator::shape (t, EnvelopeGenerator::curveToB (a.curve));
        }
    }
    return points.back().y;
}

void LfoShapeData::render (Lut& lut) const
{
    for (int i = 0; i <= lutSize; ++i)
        lut[(size_t) i] = evaluate ((float) i / (float) lutSize);
}

juce::String LfoShapeData::toString() const
{
    juce::StringArray parts;
    for (const auto& p : points)
        parts.add (juce::String (p.x, 4) + "," + juce::String (p.y, 4) + "," + juce::String (p.curve, 3));
    return parts.joinIntoString (";");
}

LfoShapeData LfoShapeData::fromString (const juce::String& s)
{
    LfoShapeData d;
    d.points.clear();
    for (const auto& part : juce::StringArray::fromTokens (s, ";", ""))
    {
        const auto v = juce::StringArray::fromTokens (part, ",", "");
        if (v.size() >= 2)
            d.points.push_back ({ v[0].getFloatValue(), v[1].getFloatValue(), v.size() > 2 ? v[2].getFloatValue() : 0.0f });
    }
    d.sanitise();
    return d;
}

LfoShapeData LfoShapeData::forShape (int shape)
{
    LfoShapeData d;
    switch (shape)
    {
        case 0:  d.points = { { 0, 0.5f, 0.45f }, { 0.25f, 1, -0.45f }, { 0.5f, 0.5f, 0.45f }, { 0.75f, 0, -0.45f }, { 1, 0.5f, 0 } }; break;
        case 1:  d.points = { { 0, 0, 0 }, { 0.5f, 1, 0 }, { 1, 0, 0 } }; break;
        case 2:  d.points = { { 0, 0, 0 }, { 1, 1, 0 } }; break;
        case 3:  d.points = { { 0, 1, 0 }, { 1, 0, 0 } }; break;
        case 4:  d.points = { { 0, 1, 0 }, { 0.499f, 1, 0 }, { 0.5f, 0, 0 }, { 1, 0, 0 } }; break;
        default: d.points = { { 0, 0, 0 }, { 0.5f, 1, 0 }, { 1, 0, 0 } }; break;
    }
    return d;
}

bool LfoShapeData::operator== (const LfoShapeData& o) const
{
    if (points.size() != o.points.size())
        return false;
    for (size_t i = 0; i < points.size(); ++i)
        if (points[i].x != o.points[i].x || points[i].y != o.points[i].y || points[i].curve != o.points[i].curve)
            return false;
    return true;
}

float LfoEngine::shapeValue (int shape, float p, const LfoShapeData::Lut* lut) noexcept
{
    p -= std::floor (p);
    switch (shape)
    {
        case 0:  return 0.5f + 0.5f * std::sin (p * juce::MathConstants<float>::twoPi);
        case 1:  return p < 0.5f ? 2.0f * p : 2.0f - 2.0f * p;
        case 2:  return p;
        case 3:  return 1.0f - p;
        case 4:  return p < 0.5f ? 1.0f : 0.0f;
        case 7:
            if (lut != nullptr)
            {
                const float pos = p * (float) LfoShapeData::lutSize;
                const int i = juce::jmin (LfoShapeData::lutSize - 1, (int) pos);
                const float f = pos - (float) i;
                return (*lut)[(size_t) i] + f * ((*lut)[(size_t) i + 1] - (*lut)[(size_t) i]);
            }
            return 0.5f;
        default: return 0.5f;
    }
}
}
