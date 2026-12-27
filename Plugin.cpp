#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;

enum { Style, Part, Key, Theme, Bars, Variation, Density, Swing, NumParams };
struct Note { double step, len; int num; float vel; };

static std::vector<Note> generate (const std::array<int, NumParams>& v)
{
    static const int scales[4][7] = { {0,2,3,5,7,8,10}, {0,1,3,5,7,8,10}, {0,2,3,5,7,9,10}, {0,2,3,5,7,8,10} };
    static const int progs[2][3][4] = { {{0,0,0,0},{0,0,0,6},{0,0,5,6}}, {{0,5,2,6},{0,3,0,4},{0,6,5,6}} };
    // bass grooves as 16-step strings: x root, o octave, - rest
    static const char* bass[2][3] = { {"--xx--x---xo--x-", "--x--x-o--x--x-x", "-x-x--x--x-x--x-"},
                                      {"--x---x---x---x-", "--x---o---x--xo-", "x--x--x---x---o-"} };
    Random r (v[Variation] * 7919);
    std::vector<Note> out;
    const int prog = r.nextInt (3), groove = r.nextInt (3);
    int hook[16]; for (auto& h : hook) h = r.nextBool() ? r.nextInt (7) : -1;
    hook[2] = 0;

    auto semi = [&] (int d) { return scales[v[Theme]][d % 7] + 12 * (d / 7); };
    auto add = [&] (int bar, int step, double len, int num, float vel)
    {
        if (step % 4 != 0 && r.nextInt (100) >= v[Density]) return;
        const double late = (step % 2) ? v[Swing] / 100.0 : 0.0;
        out.push_back ({ bar * 16 + step + late, len * 0.9, num, vel });
    };

    for (int bar = 0; bar < v[Bars]; ++bar)
    {
        const int deg = progs[v[Style]][prog][bar % 4];
        for (int s = 0; s < 16; ++s)
        {
            if (v[Part] == 0 && bass[v[Style]][groove][s] != '-')
                add (bar, s, v[Style] == 1 ? 2 : 1, 36 + v[Key] + semi (deg) + (bass[v[Style]][groove][s] == 'o' ? 12 : 0), 0.8f);
            if (v[Part] == 1 && (v[Style] == 1 ? s % 4 == 2 : (s == 3 || s == 11)))
                for (int o = 0; o < 8; o += 2) add (bar, s, v[Style] == 1 ? 2 : 1, 48 + v[Key] + semi (deg + o), 0.65f);
            if (v[Part] == 2 && hook[s] >= 0)
                add (bar, s, 1, 60 + v[Key] + semi (hook[s]), 0.75f);
            if (v[Part] == 3)
            {
                if (s % 4 == 0) add (bar, s, 1, 36, 0.95f);
                if (s == 4 || s == 12) add (bar, s, 1, 39, 0.8f);
                if (s % 4 == 2) add (bar, s, 1, 46, 0.65f);
                if (s % 2 == 1 && v[Style] == 0) add (bar, s, 0.5, 42, 0.45f);
            }
            if (v[Part] == 4 && s % 4 != 0)
                add (bar, s, 1, 60 + v[Key] + semi (deg + 2 * ((s + bar) % 4)), 0.6f);
            if (v[Part] == 5 && s == 0)
                for (int o = 0; o < 8; o += 2) add (bar, 0, 16, 48 + v[Key] + semi (deg + o), 0.55f);
        }
    }
    return out;
}

class Processor : public AudioProcessor
{
public:
    Processor() : AudioProcessor (BusesProperties().withOutput ("Out", AudioChannelSet::stereo(), true)) {}
    std::array<int, NumParams> values { 0, 0, 9, 0, 4, 1, 100, 10 };
    const String getName() const override { return "House Generator"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (AudioBuffer<float>& a, MidiBuffer&) override { a.clear(); }
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const String getProgramName (int) override { return {}; }
    void changeProgramName (int, const String&) override {}
    void getStateInformation (MemoryBlock& m) override { m.replaceAll (values.data(), sizeof (values)); }
    void setStateInformation (const void* d, int size) override
    {
        if (size == (int) sizeof (values)) std::memcpy (values.data(), d, sizeof (values));
    }
};

class Editor : public AudioProcessorEditor
{
public:
    explicit Editor (Processor& p) : AudioProcessorEditor (p), proc (p)
    {
        look.setColour (Slider::rotarySliderFillColourId, Colour (0xff00f0ff));
        look.setColour (Slider::thumbColourId, Colour (0xffff2bd6));
        look.setColour (ComboBox::backgroundColourId, Colour (0xff17122b));
        look.setColour (ComboBox::outlineColourId, Colour (0xff00f0ff));
        setLookAndFeel (&look);
        const StringArray lists[4] = { {"Tech House", "House"},
            {"Bassline", "Chords", "Lead hook", "Drums", "Synth arp", "Synth pad"},
            {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"},
            {"Classic Club", "Dark Warehouse", "Ibiza Sunset", "Acid Rave"} };
        for (int i = 0; i < 4; ++i)
        {
            auto& b = boxes[i];
            b.addItemList (lists[i], 1);
            b.setSelectedItemIndex (proc.values[i], dontSendNotification);
            b.onChange = [this, i] { proc.values[i] = boxes[i].getSelectedItemIndex(); repaint(); };
            addAndMakeVisible (b);
        }
        const int lo[4] = { 1, 1, 30, 0 }, hi[4] = { 16, 100, 100, 50 };
        for (int i = 0; i < 4; ++i)
        {
            auto& k = knobs[i];
            k.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (Slider::TextBoxBelow, false, 60, 18);
            k.setRange (lo[i], hi[i], 1);
            k.setValue (proc.values[Bars + i], dontSendNotification);
            k.onValueChange = [this, i] { proc.values[Bars + i] = (int) knobs[i].getValue(); repaint(); };
            addAndMakeVisible (k);
        }
        setSize (640, 440);
    }
    ~Editor() override { setLookAndFeel (nullptr); }

    void paint (Graphics& g) override
    {
        g.setGradientFill (ColourGradient (Colour (0xff0b0718), 0, 0, Colour (0xff2a0a3d), 0, 440, false));
        g.fillAll();
        g.setColour (Colour (0xffff2bd6));
        g.setFont (28.0f);
        g.drawText ("HOUSE GENERATOR", 20, 10, 600, 36, Justification::centred);
        g.setColour (Colours::white);
        g.setFont (13.0f);
        const char* names[4] = { "Bars", "Variation", "Density", "Swing" };
        for (int i = 0; i < 4; ++i) g.drawText (names[i], 20 + i * 150, 92, 150, 18, Justification::centred);

        g.setColour (Colour (0xff00f0ff).withAlpha (0.4f));
        g.drawRoundedRectangle (roll, 8.0f, 1.5f);
        auto notes = generate (proc.values);
        int low = 127, high = 0;
        for (auto& n : notes) { low = jmin (low, n.num); high = jmax (high, n.num); }
        const auto area = roll.reduced (8.0f);
        const float w = area.getWidth() / (proc.values[Bars] * 16.0f), h = area.getHeight() / (float) jmax (12, high - low + 1);
        g.setColour (Colour (0xff00f0ff));
        for (auto& n : notes)
            g.fillRect (area.getX() + (float) n.step * w, area.getBottom() - (n.num - low + 1) * h,
                        jmax (2.0f, (float) n.len * w), jmin (h, 8.0f));
        g.setColour (Colours::white);
        g.drawText ("Drag from the preview into the FL Studio piano roll", 20, 410, 600, 20, Justification::centred);
    }

    void resized() override
    {
        for (int i = 0; i < 4; ++i)
        {
            boxes[i].setBounds (20 + i * 150 + 5, 56, 140, 28);
            knobs[i].setBounds (20 + i * 150, 110, 150, 80);
        }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (dragging || ! roll.contains (e.mouseDownPosition)) return;
        MidiMessageSequence seq;
        for (auto& n : generate (proc.values))
        {
            const int channel = proc.values[Part] == 3 ? 10 : 1;
            seq.addEvent (MidiMessage::noteOn (channel, n.num, n.vel), n.step * 24.0);
            seq.addEvent (MidiMessage::noteOff (channel, n.num), (n.step + n.len) * 24.0);
        }
        seq.updateMatchedPairs();
        MidiFile midi;
        midi.setTicksPerQuarterNote (96);
        midi.addTrack (seq);
        auto file = File::getSpecialLocation (File::tempDirectory).getChildFile ("HouseGen-" + boxes[Part].getText() + ".mid");
        file.deleteFile();
        {
            FileOutputStream stream (file);
            if (! stream.openedOk() || ! midi.writeTo (stream)) return;
        }
        dragging = DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                         [this] { dragging = false; });
    }
    void mouseUp (const MouseEvent&) override { dragging = false; }

private:
    Processor& proc;
    LookAndFeel_V4 look;
    ComboBox boxes[4];
    Slider knobs[4];
    const Rectangle<float> roll { 20.0f, 200.0f, 600.0f, 200.0f };
    bool dragging = false;
};

AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
