#include <juce_audio_utils/juce_audio_utils.h>
#include "FacetEditor.h"
#include "FacetMpe.h"
#include <iostream>
#include <chrono>

template<class T>
static T* findControl(juce::Component& parent, const juce::String& name)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* match = dynamic_cast<T*>(child))
        {
            if constexpr (std::is_same_v<T, juce::ComboBox>)
            {
                if (match->getItemText(0) == name) return match;
            }
            else if (match->getButtonText() == name) return match;
        }
        if (auto* match = findControl<T>(*child, name)) return match;
    }
    return nullptr;
}

static bool checkKeyswitchSettings(juce::AudioProcessor& processor, juce::Component& setup)
{
    const auto fail = [](int line) { std::cerr << "Keyswitch check failed at line " << line << "\n"; return false; };
    auto* reset = findControl<juce::TextButton>(setup, "Reset Keyswitches");
    auto* table = reset ? dynamic_cast<guitar_ui::KeyswitchSettings*>(reset->getParentComponent()) : nullptr;
    auto* viewport = table ? table->findParentComponentOfClass<juce::Viewport>() : nullptr;
    if (!table || !viewport || table->getHeight() <= viewport->getHeight()) return fail(__LINE__);
    auto findNote = [&](int action)
    {
        return dynamic_cast<juce::ComboBox*>(table->findChildWithID("keyswitchNote_" + juce::String(action)));
    };
    for (size_t i = 0; i < FacetKeyswitchMap::actions.size(); ++i)
    {
        const int action = FacetKeyswitchMap::actions[i];
        const int assigned = FacetKeyswitchMap::defaults[i];
        const auto* note = findNote(action);
        if (!note || note->getBounds().isEmpty() || !table->getLocalBounds().contains(note->getBounds())
            || note->getText() != (assigned < 0 ? juce::String("Unassigned") : guitar_ui::noteName(assigned))
            || note->getNumItems() != 68 || note->getItemText(0) != "Unassigned")
            return fail(__LINE__);
        for (int item = 1; item < note->getNumItems(); ++item)
        {
            const int midi = note->getItemId(item) - 1;
            if (!FacetKeyswitchMap::isAssignable(midi) || note->getItemText(item) != guitar_ui::noteName(midi))
                return fail(__LINE__);
        }
    }

    auto* lockFirst = findNote(35);
    auto* lockSecond = findNote(34);
    const auto* tuning = findControl<juce::TextButton>(setup, "FACGCE")
        ->findParentComponentOfClass<guitar_ui::TuningAndCcSubpage>();
    if (!tuning || tuning->getBottom() >= table->getY()
        || lockFirst->getBottom() >= findNote(strumDownNote)->getY()) return fail(__LINE__);
    const auto oldScroll = viewport->getViewPosition();
    const auto lastRow = findNote(FacetKeyswitchMap::strumUpHigh)->getBoundsInParent().translated(table->getX(), table->getY());
    viewport->setViewPosition(0, lastRow.getBottom() - viewport->getMaximumVisibleHeight() + 10);
    if (!viewport->getViewArea().contains(lastRow)) return fail(__LINE__);
    viewport->setViewPosition(oldScroll);

    auto assign = [lockFirst](int midi)
    {
        lockFirst->setSelectedId(midi + 1, juce::dontSendNotification);
        lockFirst->onChange();
    };
    assign(34);
    if (lockSecond->getText() != "B0" || lockFirst->getText() != "A#0") return fail(__LINE__);
    lockFirst->setSelectedItemIndex(0, juce::dontSendNotification);
    lockFirst->onChange();
    if (lockFirst->getText() != "Unassigned") return fail(__LINE__);
    reset->onClick();
    assign(97);
    if (lockFirst->getText() != "C#6") return fail(__LINE__);

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    auto render = [&](int key, bool restore)
    {
        std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
        if (restore) plugin->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
        plugin->prepareToPlay(48000, 512);
        juce::AudioBuffer<float> audio(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, key, .8f), 0);
        midi.addEvent(juce::MidiMessage::noteOn(1, 41, .8f), 16);
        plugin->processBlock(audio, midi);
        return audio.getMagnitude(0, 512);
    };
    const bool routingWorks = render(97, true) == 0.f && render(35, true) > 0.f
                           && render(35, false) == 0.f && render(97, false) > 0.f;
    reset->onClick();
    if (!routingWorks || lockFirst->getText() != "B0" || lockSecond->getText() != "A#0") return fail(__LINE__);

    FacetKeyswitchMap legacy;
    legacy.restore("0,1,2,3,4,5,6,7,8,9,10,11,12,13,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35");
    FacetKeyswitchMap legacy33;
    legacy33.restore("0,1,2,3,4,5,6,7,8,9,10,11,12,13,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,12,13");
    FacetKeyswitchMap roundTrip;
    roundTrip.restore(legacy.serialise());
    return FacetKeyswitchMap::actionFor(roundTrip.snapshot(), 12, false) == holdHammerKey
        && FacetKeyswitchMap::actionFor(roundTrip.snapshot(), 12, true) == FacetKeyswitchMap::strumDownHigh
        && FacetKeyswitchMap::actionFor(legacy33.snapshot(), 17, false) == naturalHarmonicKey
        && FacetKeyswitchMap::actionFor(legacy33.snapshot(), 18, false) == artificialHarmonicKey
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 17, false) == naturalHarmonicKey
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 18, false) == artificialHarmonicKey
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 17, true) == -1
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 18, true) == -1
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 21, false) == -1
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 21, true) == strumDownNote
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 25, true) == -1
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 28, true) == -1
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 27, true) == 27
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 29, true) == -1
        && FacetKeyswitchMap::actionFor(FacetKeyswitchMap::defaults, 35, true) == -1;
}

static bool checkStrumAudio()
{
    auto render = [](int trigger, int chordSample, int triggerSample)
    {
        std::unique_ptr<juce::AudioProcessor> plugin(createPluginFilter());
        for (auto* param : plugin->getParameters())
            if (auto* id = dynamic_cast<juce::AudioProcessorParameterWithID*>(param); id && id->paramID == "strum")
                param->setValueNotifyingHost(1.f);
        plugin->prepareToPlay(48000, 2048);
        juce::AudioBuffer<float> audio(2, 2048);
        juce::MidiBuffer midi;
        if (trigger >= 0) midi.addEvent(juce::MidiMessage::noteOn(1, trigger, .8f), triggerSample);
        for (int note : {41, 45, 48, 55, 60, 64})
            midi.addEvent(juce::MidiMessage::noteOn(1, note, .8f), chordSample);
        plugin->processBlock(audio, midi);
        const int start = std::min(chordSample, triggerSample);
        if (audio.getMagnitude(0, start) != 0.f) return -1.f;
        return audio.getMagnitude(0, 2048);
    };
    return render(21, 32, 32) > 0.f && render(22, 32, 32) > 0.f
        && render(12, 32, 32) > 0.f && render(13, 32, 32) > 0.f
        && render(21, 32, 33) > 0.f && render(21, 33, 32) == 0.f
        && render(-1, 32, 32) == 0.f;
}

static bool checkMpeRouting()
{
    FacetEngine guitar;
    guitar.prepare(48000);
    FacetMpe mpe;
    mpe.reset(48);
    auto send = [&](const juce::MidiMessage& msg) { mpe.handleExpression(guitar, msg); };
    auto bend = [&](int string, double expected)
    {
        return std::abs(guitar.stringView(string).bendSemitones - expected) < .01;
    };
    auto cc = [&](int ch, int controller, int value)
    {
        send(juce::MidiMessage::controllerEvent(ch, controller, value));
    };
    auto rpn = [&](int ch, int parameter, int value)
    {
        cc(ch, 101, 0);
        cc(ch, 100, parameter);
        cc(ch, 6, value);
    };

    cc(1, 64, 127);
    send(juce::MidiMessage::pitchWheel(16, 9216));
    const int low = mpe.noteOn(guitar, juce::MidiMessage::noteOn(16, 41, .8f));
    const int high = mpe.noteOn(guitar, juce::MidiMessage::noteOn(2, 64, .8f));
    if (low != 0 || high != 5 || !bend(low, 6) || !bend(high, 0)) return false;
    rpn(2, 0, 12);
    if (!bend(low, 1.5) || !bend(high, 0)) return false;
    mpe.noteOff(guitar, juce::MidiMessage::noteOff(16, 41));
    send(juce::MidiMessage::pitchWheel(16, 8192));
    if (!guitar.stringView(low).held || !bend(low, 1.5)) return false;
    const int next = mpe.noteOn(guitar, juce::MidiMessage::noteOn(16, 45, .8f));
    if (next != 1 || !bend(next, 0)) return false;
    send(juce::MidiMessage::pitchWheel(1, 16383));
    if (!bend(low, 3.5) || !bend(high, 2) || !bend(next, 2)) return false;
    cc(1, 64, 0);
    if (guitar.stringView(low).held || !guitar.stringView(next).held) return false;
    rpn(1, 6, 4);
    if (mpe.isMember(16) || !mpe.isMember(5) || guitar.stringView(next).activeFret >= 0) return false;
    send(juce::MidiMessage::pitchWheel(2, 9216));
    const int restarted = mpe.noteOn(guitar, juce::MidiMessage::noteOn(2, 41, .8f));
    if (restarted != 0 || !bend(restarted, 6)) return false;

    // A late Note Off for a replaced fret must leave the new note sounding.
    const int higherFret = mpe.noteOn(guitar, juce::MidiMessage::noteOn(2, 43, .8f), 0);
    mpe.noteOff(guitar, juce::MidiMessage::noteOff(2, 41));
    if (higherFret != 0 || !guitar.stringView(0).held || guitar.stringView(0).activeFret != 2) return false;
    cc(1, 64, 127);
    cc(1, 123, 0);
    if (!guitar.stringView(0).held || !bend(0, 6)) return false;
    cc(1, 64, 0);
    if (guitar.stringView(0).held) return false;
    cc(1, 120, 0);
    if (guitar.stringView(0).activeFret >= 0) return false;
    if (mpe.noteOn(guitar, juce::MidiMessage::noteOn(2, 41, .8f), 0) != 0 || !bend(0, 6)) return false;

    // Six playable strings must stay independent even with aggressive hand-position scoring.
    mpe.panic(guitar);
    mpe.reset(48);
    guitar.setHandPosition(20);
    for (int s = 0; s < 6; ++s)
        mpe.noteOn(guitar, juce::MidiMessage::noteOn(s + 8, 64, .8f));
    for (int s = 0; s < 6; ++s)
        if (!guitar.stringView(s).held) return false;
    return true;
}

static bool checkMpeProcessor(juce::AudioProcessor& processor, juce::TextButton& mpeMode)
{
    using Message = juce::MidiMessage;
    auto render = [&](int changedChannel, bool applyPressure, int timbre)
    {
        processor.reset();
        juce::AudioBuffer<float> audio(2, 2048);
        juce::MidiBuffer midi;
        midi.addEvent(Message::noteOn(16, 41, .8f), 32);
        if (applyPressure) midi.addEvent(Message::channelPressureChange(changedChannel, 127), 192);
        if (timbre >= 0) midi.addEvent(Message::controllerEvent(changedChannel, 74, timbre), 192);
        processor.processBlock(audio, midi);
        return audio;
    };
    auto difference = [](const auto& a, const auto& b, int start, int end)
    {
        float max = 0;
        for (int i = start; i < end; ++i)
            max = std::max(max, std::abs(a.getSample(0, i) - b.getSample(0, i)));
        return max;
    };

    if (!processor.supportsMPE() || mpeMode.getToggleState()) return false;
    mpeMode.setToggleState(true, juce::sendNotificationSync);
    if (mpeMode.getButtonText() != "MPE: ON") return false;
    const auto dry = render(16, false, -1);
    const auto pressure = render(16, true, -1);
    const auto timbre = render(16, false, 0);
    const auto other = render(2, true, 0);
    const auto global = render(1, true, 0);
    if (dry.getMagnitude(0, 32) != 0 || dry.getMagnitude(32, 2016) == 0
        || difference(dry, pressure, 0, 192) != 0 || difference(dry, pressure, 192, 2048) < .00001f
        || difference(dry, timbre, 192, 2048) < .00001f || difference(dry, global, 192, 2048) < .00001f
        || difference(dry, other, 0, 2048) != 0)
        return false;

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    std::unique_ptr<juce::AudioProcessor> restored(createPluginFilter());
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    bool enabled = false;
    for (auto* param : restored->getParameters())
        if (auto* id = dynamic_cast<juce::AudioProcessorParameterWithID*>(param); id && id->paramID == "mpe")
            enabled = param->getValue() == 1;
    mpeMode.setToggleState(false, juce::sendNotificationSync);
    processor.reset();
    return enabled;
}

static bool checkMpePerString(juce::AudioProcessor& processor, juce::TextButton& mpeMode,
                              guitar_ui::SettingsSubpage& settings)
{
    auto& midiSetup = *mpeMode.getParentComponent();
    auto* fixed = findControl<juce::TextButton>(midiSetup, "MPE Per String");
    auto* order = findControl<juce::TextButton>(midiSetup, "Ch 1 = low string");
    if (!fixed || !order || fixed->isVisible() || fixed->getToggleState()) return false;

    auto plays = [&](int channel, int note)
    {
        processor.reset();
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(channel, note, .8f), 0);
        processor.processBlock(audio, midi);
        return audio.getMagnitude(0, audio.getNumSamples()) > .00001f;
    };
    auto syncUi = [&] { settings.syncState(FretboardSnapshot{}, 0, 0); };
    mpeMode.setToggleState(true, juce::sendNotificationSync);
    syncUi();
    if (!fixed->isVisible() || order->isEnabled() || !plays(8, 41)) return false;
    fixed->setToggleState(true, juce::sendNotificationSync);
    syncUi();
    if (!order->isEnabled() || order->getButtonText() != "Ch 2 = low string"
        || !plays(2, 88) || plays(2, 41) || !plays(7, 41) || plays(8, 41)) return false;

    juce::AudioBuffer<float> beforeSwitch(2, 256);
    juce::MidiBuffer pedal;
    pedal.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
    pedal.addEvent(juce::MidiMessage::noteOn(2, 88, .8f), 0);
    processor.processBlock(beforeSwitch, pedal);
    if (beforeSwitch.getMagnitude(0, 256) <= .00001f) return false;
    order->setToggleState(true, juce::sendNotificationSync);
    juce::AudioBuffer<float> afterSwitch(2, 256);
    juce::MidiBuffer empty;
    processor.processBlock(afterSwitch, empty);
    if (afterSwitch.getMagnitude(192, 64) > .00001f) return false;

    // A pedal pressed before the order change must still sustain new notes.
    juce::AudioBuffer<float> sustained(2, 4096), held(2, 4096);
    juce::MidiBuffer phrase;
    phrase.addEvent(juce::MidiMessage::noteOn(2, 41, .8f), 0);
    phrase.addEvent(juce::MidiMessage::noteOff(2, 41), 64);
    processor.processBlock(sustained, phrase);
    processor.reset();
    phrase.addEvent(juce::MidiMessage::noteOn(2, 41, .8f), 0);
    processor.processBlock(held, phrase);
    if (held.getMagnitude(2048, 2048) <= .00001f
        || std::abs(sustained.getMagnitude(2048, 2048) - held.getMagnitude(2048, 2048)) > .00001f)
        return false;
    if (!plays(2, 41) || plays(2, 88) || !plays(7, 88)) return false;

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    std::unique_ptr<juce::AudioProcessor> restored(createPluginFilter());
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    juce::AudioProcessorParameter* fixedParameter = nullptr;
    for (auto* param : restored->getParameters())
        if (auto* id = dynamic_cast<juce::AudioProcessorParameterWithID*>(param); id && id->paramID == "mpeByString")
            fixedParameter = param;
    if (!fixedParameter || fixedParameter->getValue() != 1) return false;

    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    if (!xml) return false;
    auto legacyState = juce::ValueTree::fromXml(*xml);
    legacyState.removeChild(legacyState.getChildWithProperty("id", "mpeByString"), nullptr);
    juce::AudioProcessor::copyXmlToBinary(*legacyState.createXml(), saved);
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    if (fixedParameter->getValue() != 0) return false;

    order->setToggleState(false, juce::sendNotificationSync);
    fixed->setToggleState(false, juce::sendNotificationSync);
    const bool autoRestored = plays(8, 41);
    mpeMode.setToggleState(false, juce::sendNotificationSync);
    processor.reset();
    syncUi();
    return autoRestored && !fixed->isVisible();
}

static bool checkCapo(juce::AudioProcessor& processor, juce::AudioProcessorEditor& editor)
{
    auto* capoBtn = findControl<juce::TextButton>(editor, "Capo: OFF");
    if (!capoBtn || capoBtn->findParentComponentOfClass<juce::Viewport>() || !capoBtn->isVisible()
        || capoBtn->getBounds().isEmpty() || capoBtn->getToggleState())
        return false;

    auto plays = [&](int note)
    {
        processor.reset();
        juce::AudioBuffer<float> audio(2, 256);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, note, .8f), 0);
        processor.processBlock(audio, midi);
        return audio.getMagnitude(0, audio.getNumSamples()) > .00001f;
    };

    if (!plays(41)) return false;
    capoBtn->setToggleState(true, juce::sendNotificationSync);
    if (capoBtn->getButtonText() != "Capo: F2") return false;
    if (plays(41) || !plays(43)) return false;

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    std::unique_ptr<juce::AudioProcessor> restored(createPluginFilter());
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    juce::AudioProcessorParameter* capoOnParam = nullptr;
    for (auto* param : restored->getParameters())
        if (auto* id = dynamic_cast<juce::AudioProcessorParameterWithID*>(param); id && id->paramID == "capoOn")
            capoOnParam = param;
    if (!capoOnParam || capoOnParam->getValue() != 1.f) return false;

    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    if (!xml) return false;
    auto legacyState = juce::ValueTree::fromXml(*xml);
    legacyState.removeChild(legacyState.getChildWithProperty("id", "capoOn"), nullptr);
    legacyState.removeChild(legacyState.getChildWithProperty("id", "capoFret"), nullptr);
    juce::AudioProcessor::copyXmlToBinary(*legacyState.createXml(), saved);
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    if (capoOnParam->getValue() != 0.f) return false;

    capoBtn->setToggleState(false, juce::sendNotificationSync);
    const bool restoredOff = capoBtn->getButtonText() == "Capo: OFF" && plays(41);
    processor.reset();
    return restoredOff;
}

static bool checkGuitarOrientation(juce::AudioProcessor& processor, juce::AudioProcessorEditor& editor)
{
    auto* orientation = findControl<juce::ComboBox>(editor, "Headstock Left");
    if (!orientation || orientation->getNumItems() != 2
        || orientation->getItemText(1) != "Headstock Right"
        || orientation->getSelectedId() != 1
        || orientation->getBounds().isEmpty()
        || !orientation->findParentComponentOfClass<juce::Viewport>())
        return false;

    guitar_ui::FullGuitarStage* stage = nullptr;
    std::function<void(juce::Component&)> findStage = [&](juce::Component& parent)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* candidate = dynamic_cast<guitar_ui::FullGuitarStage*>(child)) { stage = candidate; return; }
            findStage(*child);
            if (stage) return;
        }
    };
    findStage(editor);
    if (!stage || !stage->isHeadstockLeft()) return false;

    orientation->setSelectedId(2, juce::sendNotificationSync);
    if (stage->isHeadstockLeft()) return false;

    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    std::unique_ptr<juce::AudioProcessor> restored(createPluginFilter());
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    juce::AudioParameterChoice* orientParam = nullptr;
    for (auto* param : restored->getParameters())
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(param); choice && choice->paramID == "guitarOrientation")
            orientParam = choice;
    if (!orientParam || orientParam->getIndex() != 1) return false;

    auto xml = juce::AudioProcessor::getXmlFromBinary(saved.getData(), static_cast<int>(saved.getSize()));
    if (!xml) return false;
    auto legacyState = juce::ValueTree::fromXml(*xml);
    legacyState.removeChild(legacyState.getChildWithProperty("id", "guitarOrientation"), nullptr);
    juce::AudioProcessor::copyXmlToBinary(*legacyState.createXml(), saved);
    restored->setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    if (orientParam->getIndex() != 0) return false;

    orientation->setSelectedId(1, juce::sendNotificationSync);
    return stage->isHeadstockLeft();
}

// Measure complete processor callbacks, including event dispatch, voicing and output filters.
static void benchmark(double rate, int block, bool strum)
{
    using Clock = std::chrono::steady_clock;
    std::unique_ptr<juce::AudioProcessor> p(createPluginFilter());
    for (auto* param : p->getParameters())
        if (auto* id = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
        {
            if (id->paramID == "strum") param->setValueNotifyingHost(strum ? 1.f : 0.f);
            if (id->paramID == "pickup") param->setValueNotifyingHost(.5f);
        }
    p->prepareToPlay(rate, block);
    juce::AudioBuffer<float> audio(2, block);
    juce::MidiBuffer midi;
    midi.ensureSize(512);
    std::vector<double> times;
    const int frames = static_cast<int>(rate * 4);
    const int step = static_cast<int>(rate * .06);
    const int open[] = {41, 45, 48, 55, 60, 64};
    int next = 0, beat = 0;
    for (int start = 0; start < frames; start += block)
    {
        midi.clear();
        if (next < start + block)
        {
            const int at = next - start;
            if (beat == 0 && !strum)
                midi.addEvent(juce::MidiMessage::noteOn(1, 25, .6f), at);
            if (!strum || beat == 0)
                for (int s = 0; s < 6; ++s)
                    midi.addEvent(juce::MidiMessage::noteOn(s + 2, open[s] + (beat % 2 ? 8 : 5), .8f), at);
            if (strum) midi.addEvent(juce::MidiMessage::noteOn(1, 21 + beat % 2, .85f), at);
            ++beat;
            next += step;
        }
        const auto before = Clock::now();
        p->processBlock(audio, midi);
        const double us = std::chrono::duration<double, std::micro>(Clock::now() - before).count();
        if (start >= rate * .25) times.push_back(us);
    }
    std::sort(times.begin(), times.end());
    const double deadline = 1e6 * block / rate;
    std::cout << rate << "," << block << "," << (strum ? "strum" : "slides") << ","
              << deadline << "," << times[times.size() / 2] << "," << times[times.size() * 99 / 100]
              << "," << times.back() << "," << (times.end() - std::upper_bound(times.begin(), times.end(), deadline)) << "\n";
    p->releaseResources();
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc == 2 && juce::String(argv[1]) == "--benchmark")
    {
        std::cout << "rate,block,phrase,deadline_us,median_us,p99_us,max_us,overruns\n";
        for (double rate : {48000., 96000.})
            for (int block : {64, 128})
                for (bool strum : {false, true}) benchmark(rate, block, strum);
        return 0;
    }
    std::unique_ptr<juce::AudioProcessor> processor(createPluginFilter());
    processor->prepareToPlay(48000, 64);
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor->createEditorAndMakeActive());
    if (processor->getName() != "SONFORM: Facet") return 1;
    if (!checkStrumAudio())
    {
        std::cerr << "Strum MIDI audio routing failed\n";
        return 1;
    }
    if (argc == 3 && juce::String(argv[1]).startsWith("--preview"))
    {
        auto& ui = static_cast<guitar_ui::FacetEditor&>(*editor);
        if (juce::String(argv[1]) == "--preview-right")
            if (auto* orientation = findControl<juce::ComboBox>(*editor, "Headstock Left"))
                orientation->setSelectedId(2, juce::sendNotificationSync);
        if (juce::String(argv[1]) == "--preview-settings") ui.selectPage(1);
        if (juce::String(argv[1]) == "--preview-technique")
            if (auto* gear = dynamic_cast<juce::TextButton*>(editor->findChildWithID("playerControlsButton")))
                gear->onClick();
        auto* preview = static_cast<juce::Component*>(editor.get());
        if (juce::String(argv[1]) == "--preview-keyswitches")
        {
            ui.selectPage(1);
            auto* reset = findControl<juce::TextButton>(*editor, "Reset Keyswitches");
            if (!reset) return 1;
            preview = reset->getParentComponent();
        }
        auto image = preview->createComponentSnapshot(preview->getLocalBounds(), true, 2.f);
        juce::FileOutputStream output(juce::File::getCurrentWorkingDirectory().getChildFile(argv[2]));
        if (!output.openedOk() || !output.setPosition(0) || output.truncate().failed()) return 1;
        return juce::PNGImageFormat().writeImageToStream(image, output) ? 0 : 1;
    }
    guitar_ui::BrightGuitarKeyboard* keyboard = nullptr;
    for (auto* child : editor->getChildren())
        if (auto* candidate = dynamic_cast<guitar_ui::BrightGuitarKeyboard*>(child)) keyboard = candidate;
    if (!keyboard || keyboard->getRangeStart() != 12 || keyboard->getRangeEnd() != 100
        || keyboard->getOctaveForMiddleC() != 3
        || guitar_ui::noteName(12) != "C-1" || guitar_ui::noteName(36) != "C1"
        || guitar_ui::noteName(60) != "C3" || guitar_ui::noteName(96) != "C6"
        || keyboard->getRectangleForKey(holdHammerKey).getCentreX() >= keyboard->getRectangleForKey(holdSlideKey).getCentreX()
        || keyboard->getRectangleForKey(holdSlideKey).getCentreX() >= keyboard->getRectangleForKey(23).getCentreX()
        || !guitar_ui::keyswitchFullName(holdHammerKey).startsWith("C-1  |  ")
        || !guitar_ui::keyswitchFullName(holdSlideKey).startsWith("C#-1  |  ")
        || !guitar_ui::keyswitchFullName(FacetKeyswitchMap::strumUpHigh).contains("Upstroke")
        || guitar_ui::keyswitchFullName(30) != "Lock string 6" || guitar_ui::keyswitchFullName(35) != "Lock string 1")
    {
        std::cerr << "Keyboard hold and string switch layout failed\n";
        return 1;
    }
    auto* keyboardRight = findControl<juce::TextButton>(*editor, ">");
    auto* keyboardFit = findControl<juce::TextButton>(*editor, "Fit");
    if (!keyboardRight || !keyboardFit) return 1;
    keyboardRight->onClick();
    if (keyboard->getRangeStart() != 24 || keyboard->getRangeEnd() != 112) return 1;
    keyboardFit->onClick();
    if (keyboard->getRangeStart() != 12 || keyboard->getRangeEnd() != 100) return 1;
    auto* mode = findControl<juce::TextButton>(*editor, "MIDI Guitar: OFF");
    auto* mpeMode = findControl<juce::TextButton>(*editor, "MPE: OFF");
    auto* menu = findControl<juce::ComboBox>(*editor, "Auto string");
    if (!mode || !mode->isVisible()
        || mode->getBounds().isEmpty() || !menu) return 1;
    if (!mpeMode || !mpeMode->isVisible() || mpeMode->getBounds().isEmpty()
        || !checkMpeRouting() || !checkMpeProcessor(*processor, *mpeMode))
    {
        std::cerr << "MPE routing, expression or state failed\n";
        return 1;
    }
    auto* settings = menu->findParentComponentOfClass<guitar_ui::SettingsSubpage>();
    if (!settings) return 1;
    auto* panic = findControl<juce::TextButton>(*editor, "PANIC");
    auto* playerView = panic ? panic->getParentComponent() : nullptr;
    auto* gear = dynamic_cast<juce::TextButton*>(editor->findChildWithID("playerControlsButton"));
    auto* back = findControl<juce::TextButton>(*editor, "Back to Player");
    auto* setupView = mode->findParentComponentOfClass<juce::Viewport>();
    auto* facgce = findControl<juce::TextButton>(*editor, "FACGCE");
    auto* standard = findControl<juce::TextButton>(*editor, "Standard");
    if (!playerView || !setupView || panic->findParentComponentOfClass<juce::Viewport>() || !playerView->isVisible()
        || settings->isVisible() || setupView->isVisible() || !gear || !gear->isVisible() || !back || back->isVisible()
        || !facgce || !standard || facgce->findParentComponentOfClass<juce::Viewport>() != setupView
        || findControl<juce::TextButton>(*editor, "Default")) return 1;
    gear->onClick();
    if (playerView->isVisible() || !settings->isVisible() || !back->isVisible() || !keyboard->isVisible()
        || !gear->getToggleState() || settings->findParentComponentOfClass<juce::Viewport>()) return 1;
    back->onClick();
    if (!playerView->isVisible() || settings->isVisible() || back->isVisible() || gear->getToggleState()) return 1;
    gear->onClick();
    gear->onClick();
    if (!playerView->isVisible() || settings->isVisible()) return 1;
    auto& ui = static_cast<guitar_ui::FacetEditor&>(*editor);
    ui.selectPage(1);
    setupView->setViewPosition(0, 60);
    if (setupView->getViewPositionY() != 60 || !setupView->isVisible() || playerView->isVisible()
        || gear->isVisible() || settings->isVisible()) return 1;
    if (!checkKeyswitchSettings(*processor, *setupView->getViewedComponent()))
    {
        std::cerr << "Keyswitch note names, range, swap, reset or MIDI state recall failed\n";
        return 1;
    }
    auto checkTuning = [&](const std::array<float, 6>& expected)
    {
        int checked = 0;
        for (auto* param : processor->getParameters())
            if (auto* id = dynamic_cast<juce::RangedAudioParameter*>(param); id && id->paramID.startsWith("tune"))
            {
                const auto s = static_cast<size_t>(id->paramID.substring(4).getIntValue());
                if (s >= expected.size() || std::abs(id->convertFrom0to1(id->getValue()) - expected[s]) > .001f) return false;
                ++checked;
            }
        return checked == 6;
    };
    standard->onClick();
    if (!checkTuning({-1, 0, 2, 0, -1, 0})) return 1;
    facgce->onClick();
    if (!checkTuning({0, 0, 0, 0, 0, 0})) return 1;
    ui.selectPage(0);
    if (!playerView->isVisible() || setupView->isVisible() || settings->isVisible() || !gear->isVisible()) return 1;
    if (!checkMpePerString(*processor, *mpeMode, *settings))
    {
        std::cerr << "MPE fixed-string routing, editor or state failed\n";
        return 1;
    }
    if (!checkCapo(*processor, *editor))
    {
        std::cerr << "Capo routing, editor or state failed\n";
        return 1;
    }
    if (!checkGuitarOrientation(*processor, *editor))
    {
        std::cerr << "Guitar orientation control, stage or state failed\n";
        return 1;
    }
    auto* range = findControl<juce::ComboBox>(*settings, "All strings");
    auto* strum = findControl<juce::TextButton>(*settings, "Strum mode");
    if (!range || !strum || range->getNumItems() != 8 || range->getBounds().isEmpty()) return 1;
    FretboardSnapshot lockedStringSnapshot;
    lockedStringSnapshot.selectedString = 5;
    settings->syncState(lockedStringSnapshot, 0, 0);
    if (!menu->isVisible() || !menu->isEnabled() || menu->getSelectedId() != 7) return 1;
    strum->setToggleState(true, juce::sendNotificationSync);
    settings->syncState(lockedStringSnapshot, 0, 0);
    if (menu->isVisible() || menu->isEnabled()) return 1;
    const auto mapping = FacetKeyswitchMap::defaults;
    for (int note = 29; note <= 35; ++note)
        if (FacetKeyswitchMap::actionFor(mapping, note, true) != -1
            || FacetKeyswitchMap::actionFor(mapping, note, false) != note) return 1;
    auto* tapping = findControl<juce::TextButton>(*settings, "Tapping");
    auto* natHarm = findControl<juce::TextButton>(*settings, "Nat. Harmonic");
    auto* artHarm = findControl<juce::TextButton>(*settings, "Art. Harmonic");
    auto* slide = findControl<juce::TextButton>(*settings, "Legato slide");
    auto* palm = findControl<juce::TextButton>(*settings, "Palm Mute");
    if (!range->isEnabled() || !tapping || !natHarm || !artHarm || !slide || !palm
        || tapping->isVisible() || natHarm->isVisible() || artHarm->isVisible()
        || slide->isVisible() || !palm->isVisible()) return 1;
    range->setSelectedId(7, juce::sendNotificationSync);
    bool rangeApplied = false;
    for (auto* param : processor->getParameters())
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*>(param); choice && choice->paramID == "strumRange")
            rangeApplied = choice->getIndex() == 6;
    if (!rangeApplied) return 1;
    strum->setToggleState(false, juce::sendNotificationSync);
    settings->syncState(FretboardSnapshot{}, 0, 0);
    if (range->isEnabled() || !tapping->isVisible() || !natHarm->isVisible() || !artHarm->isVisible()
        || !slide->isVisible() || !menu->isVisible()) return 1;
    settings->syncState(lockedStringSnapshot, 0, 0);
    if (!menu->isEnabled() || menu->getSelectedId() != 7) return 1;
    settings->syncState(FretboardSnapshot{}, 0, 0);

    auto* autoStringKey = dynamic_cast<juce::ComboBox*>(findControl<juce::TextButton>(*editor, "Reset Keyswitches")
        ->getParentComponent()->findChildWithID("keyswitchNote_29"));
    if (!autoStringKey) return 1;
    if (autoStringKey->getText() != "F0") return 1;

    // Deliver a stale timer frame between the actual menu edit and its asynchronous callback.
    menu->setSelectedId(7, juce::sendNotificationAsync);
    settings->syncState(FretboardSnapshot{}, 0, 0);
    int result = 1;
    auto runAsyncCheck = [&]
    {
        if (menu->getSelectedId() == 7)
        {
            juce::AudioBuffer<float> audio(2, 64);
            juce::MidiBuffer midi;
            // MIDI 41 is playable automatically, but out of range on the selected high E string.
            midi.addEvent(juce::MidiMessage::noteOn(1, 41, 0.8f), 0);
            processor->processBlock(audio, midi);
            const bool locked = audio.getMagnitude(0, 64) == 0.f;
            midi.addEvent(juce::MidiMessage::noteOn(1, 29, 1.f), 0);
            midi.addEvent(juce::MidiMessage::noteOn(1, 41, .8f), 1);
            processor->processBlock(audio, midi);
            const bool unlocked = audio.getMagnitude(0, 64) > 0.f;
            mode->setToggleState(true, juce::sendNotificationSync);
            settings->syncState(FretboardSnapshot{}, 0, 0);
            result = locked && unlocked && !menu->isEnabled() && mode->getButtonText() == "MIDI Guitar: ON" ? 0 : 1;
        }
    };
   #if JUCE_MAC || JUCE_IOS
    // AppKit does not run a usable message loop in this console harness, so deliver the queued
    // ComboBox change directly and then run the deferred check.
    if (menu->onChange) menu->onChange();
    runAsyncCheck();
   #else
    juce::MessageManager::callAsync([&]
    {
        runAsyncCheck();
        juce::MessageManager::getInstance()->stopDispatchLoop();
    });
    juce::MessageManager::getInstance()->runDispatchLoop();
   #endif
    if (result) std::cerr << "String selection or MIDI Guitar control failed\n";
    return result;
}
