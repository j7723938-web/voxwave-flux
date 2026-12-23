#include "Controls.h"
#include "sound_engine.h"

namespace flux::ui
{
namespace
{
    bool endsWith (const std::string& s, const char* suffix)
    {
        const auto n = std::strlen (suffix);
        return s.size() >= n && s.compare (s.size() - n, n, suffix) == 0;
    }

    bool startsWith (const std::string& s, const char* prefix) { return s.rfind (prefix, 0) == 0; }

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

    std::string slotControl (int slot, const char* field) { return "modulation_" + std::to_string (slot + 1) + "_" + field; }

    //==========================================================================
    // Undoable modulation edits. Connections are identified by source and
    // destination, because the engine reuses slots.
    struct ConnectAction final : juce::UndoableAction
    {
        ConnectAction (UiContext& c, std::string s, std::string d, float a, bool b, bool connectIt)
            : ctx (c), source (std::move (s)), destination (std::move (d)), amount (a), bipolar (b), connecting (connectIt) {}

        bool perform() override { return connecting ? doConnect() : doDisconnect(); }
        bool undo() override    { return connecting ? doDisconnect() : doConnect(); }

        bool doConnect()
        {
            if (ctx.proc.getConnectionIndex (source, destination) < 0 && ! ctx.proc.connectModulation (source, destination))
                return false;
            const int slot = ctx.proc.getConnectionIndex (source, destination);
            if (slot >= 0)
            {
                ctx.proc.setControlFromUi (slotControl (slot, "amount"), amount);
                ctx.proc.setControlFromUi (slotControl (slot, "bipolar"), bipolar ? 1.0f : 0.0f);
            }
            changed();
            return true;
        }

        bool doDisconnect()
        {
            const int slot = ctx.proc.getConnectionIndex (source, destination);
            if (slot < 0)
                return false;
            if (! connecting)
            {
                amount = ctx.proc.getControlValue (slotControl (slot, "amount"));
                bipolar = ctx.proc.getControlValue (slotControl (slot, "bipolar")) >= 0.5f;
            }
            ctx.proc.disconnectModulation (source, destination);
            changed();
            return true;
        }

        void changed()
        {
            ctx.refreshModulations();
            if (ctx.modulationsChanged)
                ctx.modulationsChanged();
        }

        UiContext& ctx;
        std::string source, destination;
        float amount;
        bool bipolar, connecting;
    };

    struct AmountAction final : juce::UndoableAction
    {
        AmountAction (UiContext& c, std::string s, std::string d, float from, float to)
            : ctx (c), source (std::move (s)), destination (std::move (d)), before (from), after (to) {}

        bool perform() override { return apply (after); }
        bool undo() override    { return apply (before); }

        bool apply (float v)
        {
            const int slot = ctx.proc.getConnectionIndex (source, destination);
            if (slot < 0)
                return false;
            ctx.proc.setControlFromUi (slotControl (slot, "amount"), v);
            if (ctx.modulationsChanged)
                ctx.modulationsChanged();
            return true;
        }

        juce::UndoableAction* createCoalescedAction (juce::UndoableAction* next) override
        {
            if (auto* n = dynamic_cast<AmountAction*> (next))
                if (n->source == source && n->destination == destination)
                    return new AmountAction (ctx, source, destination, before, n->after);
            return nullptr;
        }

        UiContext& ctx;
        std::string source, destination;
        float before, after;
    };
}

//==============================================================================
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

    if (endsWith (c, "_cutoff") || endsWith (c, "_center"))
        return hzText (440.0f * std::pow (2.0f, (v - 69.0f) / 12.0f));

    if (endsWith (c, "_frequency"))
    {
        if (startsWith (c, "delay"))
            return secondsText (1.0f / std::pow (2.0f, v));
        return hzText (std::pow (2.0f, v));
    }

    if (endsWith (c, "_attack") || endsWith (c, "_decay") || endsWith (c, "_release")
        || endsWith (c, "_hold") || (startsWith (c, "env_") && endsWith (c, "_delay")))
        return secondsText (v * v * v * v);

    if (c == "volume")
        return juce::String (std::sqrt (juce::jmax (0.0f, v)) - 80.0f, 1) + " dB";

    if (endsWith (c, "_transpose"))
        return (v > 0.0f ? "+" : "") + juce::String (v, std::abs (v - std::round (v)) < 0.01f ? 0 : 1) + " st";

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

juce::String sourceName (const std::string& s)
{
    auto numbered = [&s] (const char* prefix, const char* label) -> juce::String
    {
        return juce::String (label) + " " + juce::String (s.substr (std::strlen (prefix)));
    };
    if (startsWith (s, "env_"))           return numbered ("env_", "ENV");
    if (startsWith (s, "lfo_"))           return numbered ("lfo_", "LFO");
    if (startsWith (s, "macro_control_")) return numbered ("macro_control_", "Macro");
    if (startsWith (s, "random_"))        return numbered ("random_", "Random");
    static const std::map<std::string, const char*> names {
        { "velocity", "Velocity" }, { "note", "Note" }, { "note_in_octave", "Note in Octave" }, { "aftertouch", "Aftertouch" },
        { "mod_wheel", "Mod Wheel" }, { "pitch_wheel", "Pitch Wheel" }, { "slide", "Slide" }, { "lift", "Lift" },
        { "stereo", "Stereo" }, { "random", "Voice Random" }
    };
    if (auto it = names.find (s); it != names.end())
        return it->second;
    return prettyName (s);
}

juce::String prettyName (const std::string& name)
{
    if (vital::Parameters::isParameter (name))
    {
        const auto display = juce::String (vital::Parameters::getDetails (name).display_name);
        if (display.isNotEmpty())
            return display;
    }
    auto s = juce::String (name).replace ("_", " ");
    return s.substring (0, 1).toUpperCase() + s.substring (1);
}

juce::String describe (const std::string& c)
{
    struct Rule { const char* suffix; const char* text; };
    static const Rule prefixRules[] {
        { "macro_control_", "Macro: one knob that can move many parameters. Drag its name onto any knob to connect it." },
    };
    for (const auto& r : prefixRules)
        if (startsWith (c, r.suffix))
            return r.text;

    static const std::map<std::string, const char*> exact {
        { "portamento_time", "Glide: time the pitch takes to slide from one note to the next." },
        { "polyphony", "Maximum number of notes that sound at the same time." },
        { "volume", "Master output volume of Flux." },
        { "sample_transpose", "Pitch of the noise / sample oscillator." },
        { "sample_level", "Volume of the noise / sample oscillator." },
        { "sample_pan", "Stereo position of the noise / sample oscillator." },
        { "reverb_size", "Size of the virtual room: larger sounds more distant." },
        { "reverb_decay_time", "Length of the reverb tail." },
        { "reverb_delay", "Pre-delay: gap before the reverb starts, keeps the dry sound clear." },
        { "reverb_high_shelf_gain", "Damping: less makes the reverb darker." },
        { "reverb_chorus_amount", "Slow movement inside the reverb tail." },
        { "delay_feedback", "How often the echo repeats." },
        { "delay_frequency", "Time between the echoes." },
        { "delay_tempo", "Time between the echoes, in note values." },
        { "distortion_drive", "How hard the signal is pushed into distortion." },
        { "chorus_voices", "Number of chorus voices." },
        { "compressor_attack", "How fast the compressor reacts." },
        { "compressor_release", "How fast the compressor lets go." },
        { "compressor_low_gain", "Output level of the low band." },
        { "compressor_band_gain", "Output level of the mid band." },
        { "compressor_high_gain", "Output level of the high band." },
    };
    if (auto it = exact.find (c); it != exact.end())
        return it->second;

    static const Rule rules[] {
        { "_level", "Volume of this part." },
        { "_transpose", "Pitch in semitones." },
        { "_tune", "Fine pitch in cents." },
        { "_wave_frame", "Position in the wavetable: sweeps through its frames and changes the tone." },
        { "_unison_voices", "Number of stacked voices: more sounds wider and thicker." },
        { "_unison_detune", "How far the unison voices are detuned: more sounds wider and more chorused." },
        { "_pan", "Position in the stereo field." },
        { "_distortion_amount", "Strength of the warp: bends the waveform for brighter or harsher tones." },
        { "_spectral_morph_amount", "Strength of the morph: reshapes the harmonics of the wave." },
        { "_cutoff", "Filter frequency: lower sounds darker, higher sounds brighter." },
        { "_resonance", "Boost at the cutoff: more gives a sharper, whistling peak." },
        { "_drive", "Pushes the filter harder for a warmer, more saturated sound." },
        { "_blend", "Morphs between the filter types: low-pass, band-pass, high-pass." },
        { "_mix", "Balance between the dry and the processed sound." },
        { "_dry_wet", "Balance between the dry sound and the effect." },
        { "_keytrack", "How much the cutoff follows the note you play." },
        { "_attack", "Time to reach full level after a key press." },
        { "_hold", "Time the envelope stays at full level before the decay." },
        { "_decay", "Time to fall from full level to the sustain level." },
        { "_sustain", "Level held while the key stays down." },
        { "_release", "Fade-out time after the key is released." },
        { "_delay", "Wait before the envelope starts." },
        { "_frequency", "Speed of the movement." },
        { "_tempo", "Speed of the movement, in note values." },
        { "_keytrack_transpose", "Rate follows the played note (keytracked)." },
        { "_phase", "Start point inside the cycle." },
        { "_fade_time", "Time for the LFO to fade in after a note starts." },
        { "_delay_time", "Wait before the LFO starts moving." },
        { "_stereo", "Offset between left and right: widens the movement." },
        { "_mod_depth", "How far the effect moves." },
        { "_feedback", "Feeds the output back in: stronger, more resonant effect." },
        { "_center", "Centre frequency of the effect." },
        { "_gain", "Boost or cut of this band." },
        { "_spread", "Width of the filtered band." },
        { "_resonance_gain", "Resonance of the band." },
    };
    for (const auto& r : rules)
        if (endsWith (c, r.suffix))
            return r.text;

    return prettyName (c);
}

//==============================================================================
void UiContext::refreshModulations()
{
    modulations.clear();
    auto& bank = proc.getModulationBank();
    for (int i = 0; i < vital::kMaxModulationConnections; ++i)
    {
        auto* c = bank.atIndex (i);
        if (c != nullptr && ! c->source_name.empty() && ! c->destination_name.empty())
            modulations.push_back ({ i, c->source_name, c->destination_name });
    }
    ++modVersion;
}

std::vector<ModInfo> UiContext::modulationsTo (const std::string& destination) const
{
    std::vector<ModInfo> out;
    for (const auto& m : modulations)
        if (m.destination == destination)
            out.push_back (m);
    return out;
}

bool UiContext::isConnected (const std::string& source, const std::string& destination) const
{
    for (const auto& m : modulations)
        if (m.source == source && m.destination == destination)
            return true;
    return false;
}

float UiContext::amountOf (int slot) { return proc.getControlValue (slotControl (slot, "amount")); }
bool UiContext::isBipolar (int slot) { return proc.getControlValue (slotControl (slot, "bipolar")) >= 0.5f; }

float UiContext::defaultAmount (const std::string& destination)
{
    // Amounts are fractions of the destination's whole range
    if (endsWith (destination, "_cutoff"))       return 0.30f;
    if (endsWith (destination, "_transpose"))    return 0.10f;
    if (endsWith (destination, "_wave_frame"))   return 0.50f;
    return 0.35f;
}

bool UiContext::connect (const std::string& source, const std::string& destination, float amount, bool bipolar)
{
    if (proc.getConnectionIndex (source, destination) >= 0)
        return false;
    undo.beginNewTransaction ("Connect " + sourceName (source));
    return undo.perform (new ConnectAction (*this, source, destination, amount, bipolar, true));
}

void UiContext::disconnect (const std::string& source, const std::string& destination)
{
    undo.beginNewTransaction ("Remove " + sourceName (source));
    undo.perform (new ConnectAction (*this, source, destination, 0.0f, false, false));
}

void UiContext::setAmount (const std::string& source, const std::string& destination, float amount, bool undoable)
{
    const int slot = proc.getConnectionIndex (source, destination);
    if (slot < 0)
        return;
    const float before = amountOf (slot);
    if (undoable)
        undo.perform (new AmountAction (*this, source, destination, before, amount));
    else
        proc.setControlFromUi (slotControl (slot, "amount"), amount);
}

void UiContext::setSlotFlag (int slot, const char* field, bool on)
{
    proc.setControlFromUi (slotControl (slot, field), on ? 1.0f : 0.0f);
    if (modulationsChanged)
        modulationsChanged();
}

void UiContext::setHover (const juce::String& source, const juce::String& destination)
{
    if (source == hoverSource && destination == hoverDestination)
        return;
    hoverSource = source;
    hoverDestination = destination;
    if (highlightsChanged)
        highlightsChanged();
}

vital::Value* UiContext::findValue (const std::string& name)
{
    auto& controls = proc.getControls();
    const auto it = controls.find (name);
    return it != controls.end() ? it->second : nullptr;
}

const vital::Output* UiContext::monoReadout (const std::string& name)
{
    if (monoReadouts == nullptr && proc.getEngine() != nullptr)
        monoReadouts = &proc.getEngine()->getMonoModulations();
    if (monoReadouts == nullptr)
        return nullptr;
    const auto it = monoReadouts->find (name);
    return it != monoReadouts->end() ? it->second : nullptr;
}

const vital::Output* UiContext::polyReadout (const std::string& name)
{
    if (polyReadouts == nullptr && proc.getEngine() != nullptr)
        polyReadouts = &proc.getEngine()->getPolyModulations();
    if (polyReadouts == nullptr)
        return nullptr;
    const auto it = polyReadouts->find (name);
    return it != polyReadouts->end() ? it->second : nullptr;
}

int UiContext::activeVoices()
{
    if (const auto* status = proc.getStatusOutput ("num_voices"))
    {
        const float v = status->value()[0];
        if (! status->isClearValue (v) && std::isfinite (v))
            return juce::jmax (0, juce::roundToInt (v));
    }
    return 0;
}

//==============================================================================
EngineControl::EngineControl (UiContext& c, std::string control) : ctx (c), name (std::move (control))
{
    ctx.controls.push_back (this);
    value = ctx.findValue (name);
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
    value = ctx.findValue (name);
    controlChanged();
    refresh();
}

float EngineControl::engineValue() const
{
    return value != nullptr ? value->value() : ctx.proc.getControlValue (name);
}

void EngineControl::setEngineValue (float v)
{
    ctx.proc.setControlFromUi (name, v);
}

//==============================================================================
/** The rotary slider inside a Knob. Owns the incremental drag (shift = fine)
    and leaves clicks on the modulation ring to the Knob. */
class Knob::KnobSlider final : public juce::Slider
{
public:
    explicit KnobSlider (Knob& k) : owner (k)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setScrollWheelEnabled (true);
    }

    bool hitTest (int x, int y) override
    {
        const auto k = LookAndFeel::knobGeometry (getLocalBounds().toFloat());
        return k.centre.getDistanceFrom ({ (float) x, (float) y }) <= k.arcRadius + k.arcWidth;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            owner.showMenu();
            return;
        }
        dragging = true;
        lastY = e.position.y;
        lastX = e.position.x;
        if (onDragStart) onDragStart();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;
        const float dy = (lastY - e.position.y) + (e.position.x - lastX) * 0.5f;
        lastY = e.position.y;
        lastX = e.position.x;
        const double span = getMaximum() - getMinimum();
        const double pixels = e.mods.isShiftDown() ? 1100.0 : 220.0;
        const double raw = getValue() + accumulator + dy * span / pixels;
        const double snapped = snapValue (juce::jlimit (getMinimum(), getMaximum(), raw), notDragging);
        const double limited = juce::jlimit (getMinimum(), getMaximum(), snapped);
        const double interval = getInterval();
        if (interval > 0.0)
        {
            // indexed controls: keep the fractional drag until it reaches a step
            const double stepped = getMinimum() + interval * std::round ((raw - getMinimum()) / interval);
            accumulator = raw - stepped;
            setValue (juce::jlimit (getMinimum(), getMaximum(), stepped), juce::sendNotificationSync);
        }
        else
        {
            accumulator = 0.0;
            setValue (limited, juce::sendNotificationSync);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || ! dragging)
            return;
        dragging = false;
        accumulator = 0.0;
        if (onDragEnd) onDragEnd();
    }

    bool dragging = false;

private:
    Knob& owner;
    float lastY = 0.0f, lastX = 0.0f;
    double accumulator = 0.0;
};

Knob::Knob (UiContext& c, std::string control, const juce::String& t, bool bipolarArc)
    : EngineControl (c, std::move (control)), slider (std::make_unique<KnobSlider> (*this)), title (t.toUpperCase())
{
    addAndMakeVisible (*slider);
    if (bipolarArc)
        slider->getProperties().set ("vwBipolar", true);

    slider->textFromValueFunction = [this] (double v) { return formatValue (name, (float) v); };
    slider->onValueChange = [this]
    {
        const auto v = (float) slider->getValue();
        if (! juce::approximatelyEqual (v, engineValue()))
            setEngineValue (v);
    };
    slider->onDragStart = [this] { ctx.proc.beginChangeGesture (name); };
    slider->onDragEnd   = [this] { ctx.proc.endChangeGesture (name); };
    slider->addMouseListener (this, false);

    controlChanged();
    refresh();
}

Knob::~Knob()
{
    slider->removeMouseListener (this);
}

juce::Slider& Knob::getSlider() { return *slider; }

void Knob::controlChanged()
{
    const auto& d = details (name);
    const double interval = d.value_scale == vital::ValueDetails::kIndexed ? 1.0 : 0.0;
    slider->setRange (d.min, juce::jmax (d.min + 0.0001f, d.max), interval);
    slider->setDoubleClickReturnValue (true, d.default_value);
    slider->setTitle (juce::String (d.display_name));
    setTooltip (describe (name));
    slider->setTooltip (describe (name));
    if (endsWith (name, "_pan") || endsWith (name, "_tune") || endsWith (name, "_transpose") || endsWith (name, "_blend"))
        slider->getProperties().set ("vwBipolar", true);
    else
        slider->getProperties().remove ("vwBipolar");
    shownModVersion = -1;
    updateMods();
    repaint();
}

void Knob::place (juce::Point<int> topCentre, int size)
{
    const int w = size + 28;
    setBounds (topCentre.x - w / 2, topCentre.y, w, size + labelHeight);
}

void Knob::resized()
{
    const int size = juce::jmax (8, getHeight() - (titleVisible ? labelHeight : 0));
    slider->setBounds ((getWidth() - size) / 2, 0, size, size);
}

LookAndFeel::KnobGeometry Knob::geometry() const
{
    auto k = LookAndFeel::knobGeometry (slider->getBounds().toFloat());
    return k;
}

float Knob::toProportion (float engine) const
{
    const auto& d = details (name);
    return d.max > d.min ? juce::jlimit (0.0f, 1.0f, (engine - d.min) / (d.max - d.min)) : 0.0f;
}

void Knob::updateMods()
{
    if (shownModVersion == ctx.modVersion)
        return;
    shownModVersion = ctx.modVersion;
    mods = ctx.modulationsTo (name);
    liveValid = false;
    repaint();
}

void Knob::refresh()
{
    updateMods();
    if (slider->dragging)
        return;
    const auto v = engineValue();
    if (! juce::approximatelyEqual ((float) slider->getValue(), v))
        slider->setValue (v, juce::dontSendNotification);
}

void Knob::tickModulation()
{
    if (mods.empty())
        return;
    float v = 0.0f;
    bool valid = false;
    const bool voices = ctx.activeVoices() > 0;
    if (const auto* poly = ctx.polyReadout (name); poly != nullptr && voices)
    {
        v = poly->buffer[0][0];
        valid = std::isfinite (v);
    }
    else if (const auto* mono = ctx.monoReadout (name))
    {
        v = mono->buffer[0][0];
        valid = std::isfinite (v) && (voices || ctx.polyReadout (name) == nullptr);
    }
    if (valid != liveValid || std::abs (toProportion (v) - toProportion (liveValue)) > 0.002f)
    {
        liveValid = valid;
        liveValue = v;
        repaint();
    }
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const auto k = geometry();

    if (titleVisible)
    {
        g.setColour (isEnabled() ? t.textSecondary : t.textInactive);
        g.setFont (LookAndFeel::labelFont (10.0f));
        g.drawFittedText (title, Rectangle<int> (0, getHeight() - labelHeight, getWidth(), labelHeight),
                          Justification::centred, 1, 0.75f);
    }

    const float start = MathConstants<float>::pi * 1.25f, end = MathConstants<float>::pi * 2.75f;
    auto angleOf = [&] (float p) { return start + jlimit (0.0f, 1.0f, p) * (end - start); };

    // Modulation rings
    if (! mods.empty())
    {
        const float base = toProportion (engineValue());
        float r = k.modRadius;
        for (const auto& m : mods)
        {
            const float amount = ctx.amountOf (m.slot);
            const bool bipolar = ctx.isBipolar (m.slot);
            const float a0 = bipolar ? base - std::abs (amount) * 0.5f : base;
            const float a1 = bipolar ? base + std::abs (amount) * 0.5f : base + amount;
            const bool highlighted = m.source == ctx.hoverSource.toStdString();
            Path ring;
            ring.addCentredArc (k.centre.x, k.centre.y, r, r, 0.0f, angleOf (jmin (a0, a1)), angleOf (jmax (a0, a1)), true);
            g.setColour (t.accent.withAlpha (highlighted ? 1.0f : 0.65f));
            g.strokePath (ring, PathStrokeType (highlighted ? 2.4f : 1.6f, PathStrokeType::curved, PathStrokeType::rounded));
            r += 3.0f;
        }
        if (liveValid)
        {
            const float a = angleOf (toProportion (liveValue));
            const Point<float> p (k.centre.x + k.modRadius * std::sin (a), k.centre.y - k.modRadius * std::cos (a));
            g.setColour (t.textOnAccent);
            g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre (p));
            g.setColour (t.accent);
            g.drawEllipse (Rectangle<float> (5.0f, 5.0f).withCentre (p), 1.0f);
        }
    }

    // Drag / hover highlight: possible target, or connected to the hovered source
    const bool target = ctx.dragSource.isNotEmpty();
    const bool sourceHit = ctx.hoverSource.isNotEmpty() && ctx.isConnected (ctx.hoverSource.toStdString(), name);
    if (target || sourceHit || dropHover)
    {
        g.setColour (t.accent.withAlpha (dropHover ? 0.9f : (sourceHit ? 0.7f : 0.45f)));
        g.drawEllipse (k.body().expanded (k.arcRadius - k.bodyRadius + k.arcWidth + 2.0f), dropHover ? 2.5f : 1.5f);
    }
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent != this)
        return;
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }
    // Click on the modulation ring: drag changes the amount
    updateMods();
    const auto k = geometry();
    const float d = k.centre.getDistanceFrom (e.position);
    if (! mods.empty() && d > k.arcRadius && d < k.modRadius + 3.0f * (float) mods.size() + 4.0f)
    {
        const int index = juce::jlimit (0, (int) mods.size() - 1, (int) ((d - k.modRadius) / 3.0f));
        ringDrag = true;
        ringSource = mods[(size_t) index].source;
        ringDestination = name;
        ringStartAmount = ctx.amountOf (mods[(size_t) index].slot);
        ctx.undo.beginNewTransaction ("Modulation amount");
    }
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! ringDrag || e.eventComponent != this)
        return;
    const float scale = e.mods.isShiftDown() ? 0.0012f : 0.006f;
    const float v = juce::jlimit (-1.0f, 1.0f, ringStartAmount - (float) e.getDistanceFromDragStartY() * scale);
    ctx.setAmount (ringSource.toStdString(), ringDestination.toStdString(), v, true);
    repaint();
}

void Knob::mouseUp (const juce::MouseEvent&)
{
    ringDrag = false;
}

void Knob::mouseEnter (const juce::MouseEvent&)
{
    ctx.setHover ({}, name);
}

void Knob::mouseExit (const juce::MouseEvent&)
{
    if (! isMouseOverOrDragging (true))
        ctx.setHover ({}, {});
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return d.description.toString().startsWith ("mod:") && isEnabled();
}

void Knob::itemDragEnter (const SourceDetails&) { dropHover = true; repaint(); }
void Knob::itemDragExit (const SourceDetails&)  { dropHover = false; repaint(); }

void Knob::itemDropped (const SourceDetails& d)
{
    dropHover = false;
    const auto source = d.description.toString().fromFirstOccurrenceOf ("mod:", false, false).toStdString();
    if (ctx.isConnected (source, name))
    {
        if (ctx.toast) ctx.toast (sourceName (source) + " already modulates " + title);
    }
    else if (ctx.connect (source, name, UiContext::defaultAmount (name)))
    {
        if (ctx.toast) ctx.toast (sourceName (source) + " -> " + title + ": drag the thin ring to change the amount");
    }
    updateMods();
    repaint();
}

void Knob::showMenu()
{
    updateMods();
    juce::PopupMenu menu;
    menu.addSectionHeader (title.isNotEmpty() ? title : prettyName (name).toUpperCase());

    struct Item { int id; std::function<void()> action; };
    auto items = std::make_shared<std::vector<Item>>();
    int nextId = 1;
    auto add = [&] (juce::PopupMenu& m, const juce::String& text, std::function<void()> action, bool ticked = false)
    {
        items->push_back ({ nextId, std::move (action) });
        m.addItem (nextId++, text, true, ticked);
    };

    const std::string control = name;
    UiContext* context = &ctx;
    for (const auto& m : mods)
    {
        const auto source = m.source;
        const int slot = m.slot;
        const float amount = ctx.amountOf (slot);
        juce::PopupMenu sub;
        for (float preset : { 0.1f, 0.25f, 0.5f, 1.0f })
            add (sub, "Amount " + juce::String (juce::roundToInt (preset * 100.0f)) + " %",
                 [context, source, control, preset] { context->undo.beginNewTransaction(); context->setAmount (source, control, preset); });
        add (sub, "Invert", [context, source, control, amount] { context->undo.beginNewTransaction(); context->setAmount (source, control, -amount); });
        add (sub, "Bipolar", [context, slot] { context->setSlotFlag (slot, "bipolar", ! context->isBipolar (slot)); }, ctx.isBipolar (slot));
        sub.addSeparator();
        add (sub, "Remove", [context, source, control] { context->disconnect (source, control); });
        menu.addSubMenu (sourceName (source) + "   " + juce::String (juce::roundToInt (amount * 100.0f)) + " %", sub);
    }
    if (! mods.empty())
        menu.addSeparator();

    juce::PopupMenu sources;
    for (const auto& s : ctx.proc.getModulationSourceNames())
        if (! ctx.isConnected (s, control))
            add (sources, sourceName (s), [context, s, control] { context->connect (s, control, UiContext::defaultAmount (control)); });
    menu.addSubMenu ("Add modulation from", sources);
    menu.addSeparator();
    add (menu, "Reset to default", [this] { slider->setValue (details (name).default_value, juce::sendNotificationSync); });
    add (menu, "Show in matrix", [context] { if (context->showTab) context->showTab (2); });

    juce::Component::SafePointer<Knob> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [items, safe] (int result)
    {
        for (const auto& item : *items)
            if (item.id == result && item.action)
                item.action();
        if (safe != nullptr)
            safe->repaint();
    });
}

//==============================================================================
Toggle::Toggle (UiContext& c, std::string control, const juce::String& text)
    : juce::TextButton (text), EngineControl (c, std::move (control))
{
    setClickingTogglesState (false);
    setTooltip (describe (name) == prettyName (name) ? juce::String ("Switches this part on or off.") : describe (name));
    refresh();
}

void Toggle::clicked()
{
    const bool on = ! getToggleState();
    ctx.proc.beginChangeGesture (name);
    setEngineValue (on ? 1.0f : 0.0f);
    ctx.proc.endChangeGesture (name);
    setToggleState (on, juce::dontSendNotification);
}

void Toggle::refresh()
{
    const bool on = engineValue() >= 0.5f;
    if (on != getToggleState())
        setToggleState (on, juce::dontSendNotification);
}

//==============================================================================
Choice::Choice (UiContext& c, std::string control, juce::StringArray n)
    : EngineControl (c, std::move (control)), names (std::move (n))
{
    setJustificationType (juce::Justification::centred);
    onChange = [this]
    {
        const int id = getSelectedId();
        if (id <= 0)
            return;
        const auto v = minValue + (float) (id - 1);
        if (! juce::approximatelyEqual (v, engineValue()))
        {
            ctx.proc.beginChangeGesture (name);
            setEngineValue (v);
            ctx.proc.endChangeGesture (name);
        }
    };
    rebuild();
    refresh();
}

void Choice::controlChanged() { rebuild(); }

void Choice::rebuild()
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
    setTooltip (juce::String (d.display_name));
}

void Choice::refresh()
{
    const int id = juce::roundToInt (engineValue() - minValue) + 1;
    if (id != getSelectedId())
        setSelectedId (id, juce::dontSendNotification);
}

//==============================================================================
void startSourceDrag (juce::Component& from, const juce::String& source)
{
    auto* container = juce::DragAndDropContainer::findParentDragContainerFor (&from);
    if (container == nullptr || container->isDragAndDropActive())
        return;

    const auto& t = LookAndFeel::theme (from);
    const auto label = sourceName (source.toStdString());
    const auto f = LookAndFeel::font (11.0f, true, 1.0f);
    const int w = juce::GlyphArrangement::getStringWidthInt (f, label) + 24;
    juce::Image image (juce::Image::ARGB, w * 2, 48, true);
    {
        juce::Graphics g (image);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, 24.0f).reduced (1.0f);
        g.setColour (t.accent);
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (t.textOnAccent);
        g.setFont (f);
        g.drawText (label, r, juce::Justification::centred);
    }
    container->startDragging ("mod:" + source, &from, juce::ScaledImage (image, 2.0), true);
}

//==============================================================================
SegmentBar::SegmentBar (juce::StringArray l) : labels (std::move (l))
{
    setRepaintsOnMouseActivity (false);
}

juce::Rectangle<float> SegmentBar::segmentBounds (int index) const
{
    const float gap = 3.0f;
    const int count = juce::jmax (1, labels.size());
    const float w = ((float) getWidth() - gap * (float) (count - 1)) / (float) count;
    return { (float) index * (w + gap), 0.0f, w, (float) getHeight() };
}

int SegmentBar::segmentAt (juce::Point<float> p) const
{
    for (int i = 0; i < labels.size(); ++i)
        if (segmentBounds (i).contains (p))
            return i;
    return -1;
}

void SegmentBar::setSelected (int index, bool animate)
{
    index = juce::jlimit (0, juce::jmax (0, labels.size() - 1), index);
    if (index == selected && ! pillAnim.isMoving())
        return;
    const float e = pillAnim.eased();
    const float current = pillFrom + e * (pillTo - pillFrom);
    selected = index;
    if (animate && isShowing())
    {
        pillFrom = current;
        pillTo = (float) index;
        pillAnim.jumpTo (0.0f);
        pillAnim.setTarget (1.0f);
        startTimerHz (60);
    }
    else
    {
        pillFrom = pillTo = (float) index;
        pillAnim.jumpTo (1.0f);
    }
    repaint();
}

void SegmentBar::timerCallback()
{
    if (dragHoverSegment >= 0 && juce::Time::getMillisecondCounterHiRes() - dragHoverSince > 550.0)
    {
        const int s = dragHoverSegment;
        dragHoverSegment = -1;
        if (s != selected)
        {
            setSelected (s);
            if (onSelect) onSelect (s);
        }
    }
    if (! pillAnim.tick() && dragHoverSegment < 0)
        stopTimer();
    repaint();
}

void SegmentBar::paint (juce::Graphics& g)
{
    using namespace juce;
    const auto& t = LookAndFeel::theme (*this);
    const int count = labels.size();
    if (count == 0)
        return;

    for (int i = 0; i < count; ++i)
    {
        const auto r = segmentBounds (i);
        g.setColour (t.knobBody.withMultipliedAlpha (i == hovered || i == dragHoverSegment ? 1.8f : 1.0f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setGradientFill (ColourGradient (t.glassHighlight.withMultipliedAlpha (0.5f), r.getX(), r.getY(),
                                           t.glassHighlight.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (t.panelBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    }

    const float e = pillAnim.eased();
    const float pos = pillFrom + e * (pillTo - pillFrom);
    const auto a = segmentBounds (jlimit (0, count - 1, (int) std::floor (pos)));
    const auto b = segmentBounds (jlimit (0, count - 1, (int) std::ceil (pos)));
    const float frac = pos - std::floor (pos);
    const auto pill = a.withX (a.getX() + frac * (b.getX() - a.getX()));

    Path p;
    p.addRoundedRectangle (pill, 6.0f);
    DropShadow (t.accent.withAlpha (0.35f), 8, {}).drawForPath (g, p);
    g.setColour (t.accent);
    g.fillPath (p);
    g.setGradientFill (ColourGradient (t.glassHighlight.withMultipliedAlpha (0.6f), pill.getX(), pill.getY(),
                                       t.glassHighlight.withAlpha (0.0f), pill.getX(), pill.getCentreY(), false));
    g.fillPath (p);

    const float px = jmin (11.0f, (float) getHeight() * 0.42f);
    g.setFont (LookAndFeel::font (px, true, 1.0f));
    for (int i = 0; i < count; ++i)
    {
        const auto r = segmentBounds (i);
        const float onAmount = jlimit (0.0f, 1.0f, 1.0f - std::abs (pos - (float) i));
        const auto off = i == hovered ? t.textPrimary : t.textSecondary;
        g.setColour (off.interpolatedWith (t.textOnAccent, onAmount));
        g.drawFittedText (labels[i], r.toNearestInt().reduced (3, 0), Justification::centred, 1, 0.7f);

        if (isLit)
        {
            const bool lit = isLit (i);
            const auto dot = Rectangle<float> (5.0f, 5.0f).withCentre ({ r.getRight() - 7.0f, r.getY() + 7.0f });
            g.setColour (lit ? (onAmount > 0.5f ? t.textOnAccent : t.accent) : t.textInactive);
            g.fillEllipse (dot);
        }

        if (sourceFor && context != nullptr)
        {
            const auto source = sourceFor (i);
            const bool connected = context->hoverDestination.isNotEmpty()
                                   && context->isConnected (source.toStdString(), context->hoverDestination.toStdString());
            if (connected || (source.isNotEmpty() && source == context->dragSource))
            {
                g.setColour (t.accent);
                g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 2.0f);
            }
        }
    }
}

void SegmentBar::mouseMove (const juce::MouseEvent& e)
{
    const int h = segmentAt (e.position);
    if (h != hovered)
    {
        hovered = h;
        repaint();
        if (context != nullptr && sourceFor)
            context->setHover (h >= 0 ? sourceFor (h) : juce::String(), {});
    }
}

void SegmentBar::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
    if (context != nullptr && sourceFor)
        context->setHover ({}, {});
}

void SegmentBar::mouseDown (const juce::MouseEvent& e)
{
    pressed = segmentAt (e.position);
    dragStarted = false;
}

void SegmentBar::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 0 || dragStarted || ! sourceFor || e.getDistanceFromDragStart() < 6)
        return;
    const auto source = sourceFor (pressed);
    if (source.isEmpty())
        return;
    dragStarted = true;
    startSourceDrag (*this, source);
}

void SegmentBar::mouseUp (const juce::MouseEvent& e)
{
    if (! dragStarted && pressed >= 0 && pressed == segmentAt (e.position))
    {
        setSelected (pressed);
        if (onSelect) onSelect (pressed);
    }
    pressed = -1;
}

bool SegmentBar::isInterestedInDragSource (const SourceDetails& d)
{
    return switchOnDragHover && d.description.toString().startsWith ("mod:");
}

void SegmentBar::itemDragMove (const SourceDetails& d)
{
    const int s = segmentAt (d.localPosition.toFloat());
    if (s != dragHoverSegment)
    {
        dragHoverSegment = s;
        dragHoverSince = juce::Time::getMillisecondCounterHiRes();
        startTimerHz (30);
        repaint();
    }
}

void SegmentBar::itemDragExit (const SourceDetails&)
{
    dragHoverSegment = -1;
    repaint();
}

//==============================================================================
SourceChip::SourceChip (UiContext& c, juce::String s, juce::String l) : ctx (c), source (std::move (s)), label (std::move (l))
{
    setTooltip ("Drag " + label + " onto a knob to modulate it.");
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void SourceChip::paint (juce::Graphics& g)
{
    const auto& t = LookAndFeel::theme (*this);
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool hover = isMouseOver();
    const bool connected = ctx.hoverDestination.isNotEmpty() && ctx.isConnected (source.toStdString(), ctx.hoverDestination.toStdString());
    const bool used = [&] { for (const auto& m : ctx.modulations) if (m.source == source.toStdString()) return true; return false; }();

    g.setColour (hover ? t.knobBody.withMultipliedAlpha (1.8f) : t.knobBody);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (connected || source == ctx.dragSource ? t.accent : (hover ? t.accent.withAlpha (0.6f) : t.panelBorder));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, connected ? 2.0f : 1.0f);

    // grip dots
    g.setColour (used ? t.accent : t.textSecondary);
    for (int i = 0; i < 3; ++i)
        g.fillEllipse (r.getX() + 8.0f, r.getCentreY() - 5.0f + (float) i * 4.0f, 2.5f, 2.5f);

    g.setColour (hover ? t.textPrimary : t.textSecondary);
    g.setFont (LookAndFeel::font (10.0f, true, 1.0f));
    g.drawFittedText (label.toUpperCase(), r.toNearestInt().withTrimmedLeft (16).withTrimmedRight (6), juce::Justification::centred, 1, 0.7f);
}

void SourceChip::mouseEnter (const juce::MouseEvent&) { ctx.setHover (source, {}); repaint(); }
void SourceChip::mouseExit (const juce::MouseEvent&)  { ctx.setHover ({}, {}); repaint(); }

void SourceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 4)
        startSourceDrag (*this, source);
}

//==============================================================================
void layoutKnobRow (juce::Rectangle<int> area, std::initializer_list<Knob*> knobs, int knobSize)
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

void drawPanelTitle (juce::Graphics& g, const Theme& t, const juce::String& text, juce::Rectangle<int> r, bool accent)
{
    g.setColour (accent ? t.accent : t.textSecondary);
    g.setFont (LookAndFeel::labelFont (10.0f));
    g.drawText (text, r, juce::Justification::centredLeft);
}
}
