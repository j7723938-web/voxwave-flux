#include "EngineControls.h"

namespace flux::ui
{
namespace
{
    bool endsWith (const std::string& s, const char* suffix)
    {
        const auto n = std::strlen (suffix);
        return s.size() >= n && s.compare (s.size() - n, n, suffix) == 0;
    }

    juce::String hzText (float hz)
    {
        if (hz >= 1000.0f)
            return juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz";
        return juce::String (hz, hz < 10.0f ? 2 : (hz < 100.0f ? 1 : 0)) + " Hz";
    }

    juce::String secondsText (float s)
    {
        if (s < 1.0f)
            return juce::String (s * 1000.0f, s < 0.01f ? 1 : 0) + " ms";
        return juce::String (s, 2) + " s";
    }

    float skew (const vital::ValueDetails& d, float v)
    {
        switch (d.value_scale)
        {
            case vital::ValueDetails::kQuadratic:   return v * v;
            case vital::ValueDetails::kCubic:       return v * v * v;
            case vital::ValueDetails::kQuartic:     return v * v * v * v;
            case vital::ValueDetails::kExponential: return d.display_invert ? 1.0f / std::pow (2.0f, v) : std::pow (2.0f, v);
            case vital::ValueDetails::kSquareRoot:  return std::sqrt (juce::jmax (0.0f, v));
            default:                                return v;
        }
    }

    const vital::ValueDetails& fallbackDetails()
    {
        static const vital::ValueDetails d {};
        return d;
    }
}

const vital::ValueDetails& details (const std::string& control)
{
    return vital::Parameters::isParameter (control) ? vital::Parameters::getDetails (control) : fallbackDetails();
}

juce::StringArray choiceNames (const std::string& control)
{
    const auto& d = details (control);
    juce::StringArray names;
    if (d.value_scale != vital::ValueDetails::kIndexed || d.string_lookup == nullptr)
        return names;
    // Filter styles depend on the model; their lookup table is shorter than the range
    if (control.find ("filter") != std::string::npos && endsWith (control, "_style"))
        return names;
    const int count = juce::roundToInt (d.max - d.min) + 1;
    if (count <= 0 || count > 64)
        return names;
    for (int i = 0; i < count; ++i)
        names.add (juce::String (d.string_lookup[i]));
    return names;
}

juce::String formatValue (const std::string& c, float v)
{
    const auto& d = details (c);

    if (d.value_scale == vital::ValueDetails::kIndexed)
    {
        if (endsWith (c, "_tempo"))
        {
            static const juce::StringArray tempo { "Freeze", "32/1", "16/1", "8/1", "4/1", "2/1", "1/1", "1/2", "1/4",
                                                   "1/8", "1/16", "1/32", "1/64" };
            return tempo[juce::jlimit (0, tempo.size() - 1, juce::roundToInt (v))];
        }
        const auto names = choiceNames (c);
        const int i = juce::roundToInt (v - d.min);
        if (names.size() > 0)
            return names[juce::jlimit (0, names.size() - 1, i)];
        if (endsWith (c, "_transpose"))
            return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st";
        return juce::String (juce::roundToInt (v));
    }

    // Frequencies stored as MIDI notes
    if (endsWith (c, "_cutoff") || endsWith (c, "_center"))
        return hzText (440.0f * std::pow (2.0f, (v - 69.0f) / 12.0f));

    // Rates stored as log2 Hz (shown in Hz)
    if (endsWith (c, "_frequency"))
    {
        if (c.rfind ("delay", 0) == 0)
            return secondsText (1.0f / std::pow (2.0f, v));
        return hzText (std::pow (2.0f, v));
    }

    if (endsWith (c, "_attack") || endsWith (c, "_decay") || endsWith (c, "_release")
        || endsWith (c, "_hold") || (c.rfind ("env_", 0) == 0 && endsWith (c, "_delay")))
        return secondsText (v * v * v * v);

    if (c == "volume")
        return juce::String (std::sqrt (juce::jmax (0.0f, v)) - 80.0f, 1) + " dB";

    if (endsWith (c, "_tune"))
        return (v > 0.0f ? "+" : "") + juce::String (juce::roundToInt (v * 100.0f)) + " ct";

    if (endsWith (c, "_pan"))
    {
        if (std::abs (v) < 0.005f)
            return "C";
        return juce::String (juce::roundToInt (std::abs (v) * 100.0f)) + (v < 0.0f ? " L" : " R");
    }

    if (endsWith (c, "_wave_frame"))
        return juce::String (juce::roundToInt (v));

    if (c == "portamento_time")
        return v <= -9.99f ? juce::String ("Off") : secondsText (std::pow (2.0f, v));

    if (endsWith (c, "_decay_time"))
        return secondsText (std::pow (2.0f, v));

    const float display = d.display_multiply * skew (d, v) + d.post_offset;
    const auto units = juce::String (d.display_units);

    if (units == "%")
        return juce::String (juce::roundToInt (display)) + " %";
    if (units.containsIgnoreCase ("dB"))
        return juce::String (display, 1) + " dB";
    if (units.contains ("secs"))
        return secondsText (display);
    if (units.contains ("semitones"))
        return juce::String (display, 1) + " st";

    const auto absolute = std::abs (display);
    return juce::String (display, absolute < 10.0f ? 2 : (absolute < 100.0f ? 1 : 0)) + units.trim();
}

//==============================================================================
EngineControl::EngineControl (UiContext& c, std::string control) : ctx (c), name (std::move (control))
{
    ctx.controls.push_back (this);
}

EngineControl::~EngineControl()
{
    auto& v = ctx.controls;
    v.erase (std::remove (v.begin(), v.end(), this), v.end());
}

void EngineControl::setControl (std::string control)
{
    if (control == name)
        return;
    name = std::move (control);
    controlChanged();
    refresh();
}

//==============================================================================
EngineKnob::EngineKnob (UiContext& c, std::string control, const juce::String& title)
    : EngineControl (c, std::move (control)), knob (title)
{
    addAndMakeVisible (knob);

    auto& slider = knob.getSlider();
    slider.textFromValueFunction = [this] (double v) { return formatValue (name, (float) v); };

    knob.onValueChange = [this]
    {
        const auto v = (float) knob.getSlider().getValue();
        if (! juce::approximatelyEqual (v, ctx.proc.getControlValue (name)))
            ctx.proc.setControlFromUi (name, v);
    };
    knob.onDragStart = [this] { dragging = true; ctx.proc.beginChangeGesture (name); };
    knob.onDragEnd   = [this] { dragging = false; ctx.proc.endChangeGesture (name); };

    controlChanged();
    refresh();
}

void EngineKnob::controlChanged()
{
    const auto& d = details (name);
    auto& slider = knob.getSlider();
    const double interval = d.value_scale == vital::ValueDetails::kIndexed ? 1.0 : 0.0;
    slider.setRange (d.min, juce::jmax (d.min + 0.0001f, d.max), interval);
    slider.setDoubleClickReturnValue (true, d.default_value);
    slider.setTitle (juce::String (d.display_name));
}

void EngineKnob::place (juce::Point<int> topCentre, int size)
{
    constexpr int overlap = 4;
    setBounds (topCentre.x - size / 2, topCentre.y, size, voxwave::GlassKnob::titleHeight - overlap + size);
}

void EngineKnob::refresh()
{
    if (dragging)
        return;
    const auto v = ctx.proc.getControlValue (name);
    auto& slider = knob.getSlider();
    if (! juce::approximatelyEqual ((float) slider.getValue(), v))
        slider.setValue (v, juce::sendNotificationSync);   // knob animates; onValueChange sees no difference
}

//==============================================================================
EngineToggle::EngineToggle (UiContext& c, std::string control, const juce::String& text)
    : voxwave::GlassButton (text, 6.0f), EngineControl (c, std::move (control))
{
    setClickingTogglesState (false);
    refresh();
}

void EngineToggle::clicked()
{
    const bool on = ! getToggleState();
    ctx.proc.beginChangeGesture (name);
    ctx.proc.setControlFromUi (name, on ? 1.0f : 0.0f);
    ctx.proc.endChangeGesture (name);
    setToggleState (on, juce::dontSendNotification);
}

void EngineToggle::refresh()
{
    const bool on = ctx.proc.getControlValue (name) >= 0.5f;
    if (on != getToggleState())
        setToggleState (on, juce::dontSendNotification);
}

//==============================================================================
EngineChoice::EngineChoice (UiContext& c, std::string control, juce::StringArray n)
    : EngineControl (c, std::move (control)), names (std::move (n))
{
    setJustificationType (juce::Justification::centred);
    onChange = [this]
    {
        const int id = getSelectedId();
        if (id <= 0)
            return;
        const auto v = minValue + (float) (id - 1);
        if (! juce::approximatelyEqual (v, ctx.proc.getControlValue (name)))
        {
            ctx.proc.beginChangeGesture (name);
            ctx.proc.setControlFromUi (name, v);
            ctx.proc.endChangeGesture (name);
        }
    };
    rebuild();
    refresh();
}

void EngineChoice::controlChanged()
{
    rebuild();
}

void EngineChoice::rebuild()
{
    const auto& d = details (name);
    minValue = d.min;
    auto list = names;
    if (list.isEmpty())
        list = choiceNames (name);
    if (list.isEmpty())
        for (int i = juce::roundToInt (d.min); i <= juce::roundToInt (d.max); ++i)
            list.add (juce::String (i));

    clear (juce::dontSendNotification);
    for (int i = 0; i < list.size(); ++i)
        addItem (list[i], i + 1);
}

void EngineChoice::refresh()
{
    const int id = juce::roundToInt (ctx.proc.getControlValue (name) - minValue) + 1;
    if (id != getSelectedId())
        setSelectedId (id, juce::dontSendNotification);
}

//==============================================================================
void layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<EngineKnob*> knobs, int knobSize)
{
    const int n = (int) knobs.size();
    if (n == 0)
        return;
    const float step = (float) area.getWidth() / (float) n;
    float x = (float) area.getX() + step * 0.5f;
    for (auto* k : knobs)
    {
        k->place ({ juce::roundToInt (x), area.getY() }, knobSize);
        x += step;
    }
}
}
