#include "PluginProcessor.h"
#include "PluginEditor.h"

SwarmulatorAudioProcessor::SwarmulatorAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "Parameters", SwParams::createLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    namespace id = SwParams;
    coarse = p (id::coarse); fine = p (id::fine); subMode = p (id::subMode);
    for (int i = 0; i < 3; ++i) detune[i] = p (id::detune[i]);
    profile = p (id::profile); scan = p (id::scan); offset = p (id::offset); globalDetune = p (id::globalDetune);
    diatonic = p (id::diatonic); chordScale = p (id::chordScale); chordDegree = p (id::chordDegree);
    voicing = p (id::voicing); notes = p (id::notes); pwmRate = p (id::pwmRate); pwmDepth = p (id::pwmDepth);
    fmFrom = p (id::fmFrom); fmDepth = p (id::fmDepth); fmType = p (id::fmType);
    pwmFrom = p (id::pwmFrom); pwmAmount = p (id::pwmAmount);
    ctrlFrom = p (id::ctrlFrom); ctrlAmount = p (id::ctrlAmount); ctrlTo = p (id::ctrlTo);
    srcRatio = p (id::srcRatio); srcFine = p (id::srcFine); srcWave = p (id::srcWave); srcKeys = p (id::srcKeys);
    lfoRate = p (id::lfoRate); lfoWave = p (id::lfoWave); scGain = p (id::scGain);
    spread = p (id::spread); volume = p (id::volume);
    envA = p (id::envAttack); envD = p (id::envDecay); envS = p (id::envSustain); envR = p (id::envRelease);
    velocity = p (id::velocity); ampMode = p (id::ampMode);
    voices = p (id::voices); glide = p (id::glide); snap = p (id::pitchSnap); scale = p (id::pitchScale);
    key = p (id::pitchKey); quality = p (id::quality);
}

swarmulator::Params SwarmulatorAudioProcessor::readParams() const
{
    auto f = [] (const std::atomic<float>* a) { return a->load (std::memory_order_relaxed); };
    auto i = [] (const std::atomic<float>* a) { return juce::roundToInt (a->load (std::memory_order_relaxed)); };
    auto b = [] (const std::atomic<float>* a) { return a->load (std::memory_order_relaxed) > 0.5f; };

    swarmulator::Params P;
    P.coarse = f (coarse); P.fine = f (fine); P.subMode = i (subMode);
    for (int k = 0; k < 3; ++k) P.detune[k] = f (detune[k]);
    P.profile = i (profile); P.scan = f (scan); P.offset = i (offset); P.globalDetune = f (globalDetune);
    P.diatonic = b (diatonic); P.chordScale = i (chordScale); P.chordDegree = i (chordDegree);
    P.voicing = i (voicing); P.notes = i (notes); P.pwmRate = f (pwmRate); P.pwmDepth = f (pwmDepth);
    P.fmFrom = i (fmFrom); P.fmDepth = f (fmDepth); P.fmType = i (fmType);
    P.pwmFrom = i (pwmFrom); P.pwmAmount = f (pwmAmount);
    P.ctrlFrom = i (ctrlFrom); P.ctrlAmount = f (ctrlAmount); P.ctrlTo = i (ctrlTo);
    P.srcRatio = i (srcRatio); P.srcFine = f (srcFine); P.srcWave = i (srcWave); P.srcKeys = b (srcKeys);
    P.lfoRate = f (lfoRate); P.lfoWave = i (lfoWave); P.scGain = f (scGain);
    P.spread = f (spread); P.volume = f (volume);
    P.envAttack = f (envA); P.envDecay = f (envD); P.envSustain = f (envS); P.envRelease = f (envR);
    P.velocity = f (velocity); P.ampMode = i (ampMode);
    P.voices = i (voices); P.glide = f (glide); P.snap = i (snap); P.scale = i (scale); P.key = i (key);
    P.quality = i (quality);
    return P;
}

namespace
{
    // The four controls a preset leaves alone: the player's own pitch and quality set-up.
    bool isPlayersSetting (const juce::String& id)
    {
        return id == SwParams::pitchSnap || id == SwParams::pitchScale || id == SwParams::pitchKey || id == SwParams::quality;
    }
}

void SwarmulatorAudioProcessor::applyParams (const swarmulator::Params& P)
{
    namespace id = SwParams;
    auto set = [this] (const char* name, float value)
    {
        jassert (! isPlayersSetting (name));
        if (auto* p = apvts.getParameter (name))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    };
    auto choice = [&set] (const char* name, int value) { set (name, (float) value); };
    auto flag = [&set] (const char* name, bool value) { set (name, value ? 1.0f : 0.0f); };

    set (id::coarse, P.coarse);            set (id::fine, P.fine);
    choice (id::subMode, P.subMode);
    for (int i = 0; i < 3; ++i) set (id::detune[i], P.detune[i]);
    choice (id::profile, P.profile);       set (id::scan, P.scan);
    choice (id::offset, P.offset);         set (id::globalDetune, P.globalDetune);
    flag (id::diatonic, P.diatonic);       choice (id::chordScale, P.chordScale);
    choice (id::chordDegree, P.chordDegree); choice (id::voicing, P.voicing);
    choice (id::notes, P.notes);
    set (id::pwmRate, P.pwmRate);          set (id::pwmDepth, P.pwmDepth);
    choice (id::fmFrom, P.fmFrom);         set (id::fmDepth, P.fmDepth);
    choice (id::fmType, P.fmType);
    choice (id::pwmFrom, P.pwmFrom);       set (id::pwmAmount, P.pwmAmount);
    choice (id::ctrlFrom, P.ctrlFrom);     set (id::ctrlAmount, P.ctrlAmount);
    choice (id::ctrlTo, P.ctrlTo);
    choice (id::srcRatio, P.srcRatio);     set (id::srcFine, P.srcFine);
    choice (id::srcWave, P.srcWave);       flag (id::srcKeys, P.srcKeys);
    set (id::lfoRate, P.lfoRate);          choice (id::lfoWave, P.lfoWave);
    set (id::scGain, P.scGain);
    set (id::spread, P.spread);            set (id::volume, P.volume);
    set (id::envAttack, P.envAttack);      set (id::envDecay, P.envDecay);
    set (id::envSustain, P.envSustain);    set (id::envRelease, P.envRelease);
    set (id::velocity, P.velocity);        choice (id::ampMode, P.ampMode);
    choice (id::voices, P.voices);         set (id::glide, P.glide);
}

void SwarmulatorAudioProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, getNumPrograms() - 1, index);
    if (index == 0)
    {
        // "Init": every control back to its default, except the player's own pitch and quality set-up.
        for (auto* base : getParameters())
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
                if (! isPlayersSetting (p->paramID))
                    p->setValueNotifyingHost (p->getDefaultValue());
    }
    else
        applyParams (swarmulator::presets::get (index));
    programIndex = index;
    presetShown = index;
}

void SwarmulatorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate, samplesPerBlock);
    for (bool& k : keyDown) k = false;
    setLatencySamples (juce::roundToInt (engine.latencySamples()));
    sidechainCopy.setSize (1, juce::jmax (samplesPerBlock, 8192), false, false, true);
}

bool SwarmulatorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.inputBuses.isEmpty())
        return true;
    const auto in = layouts.getChannelSet (true, 0);
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void SwarmulatorAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())       { keyDown[m.getNoteNumber()] = true;  engine.noteOn (m.getNoteNumber(), m.getFloatVelocity()); }
    else if (m.isNoteOff()) { keyDown[m.getNoteNumber()] = false; engine.noteOff (m.getNoteNumber()); }
    else if (m.isPitchWheel())                 engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
    else if (m.isControllerOfType (1))         engine.modWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isChannelPressure())            engine.aftertouch ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (bool& k : keyDown) k = false;
        engine.allNotesOff();
    }
}

void SwarmulatorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    engine.setParams (readParams());

    auto out = getBusBuffer (buffer, false, 0);
    const int numCh = out.getNumChannels();
    const int n = buffer.getNumSamples();
    if (numCh == 0 || n == 0) { midi.clear(); return; }

    // The side chain shares memory with the output, so it is mixed to mono and put aside first.
    const float* side = nullptr;
    if (getBusCount (true) > 0 && getBus (true, 0)->isEnabled())
    {
        auto in = getBusBuffer (buffer, true, 0);
        const int inCh = in.getNumChannels();
        if (inCh > 0)
        {
            if (sidechainCopy.getNumSamples() < n) sidechainCopy.setSize (1, n, false, false, true);
            float* d = sidechainCopy.getWritePointer (0);
            juce::FloatVectorOperations::copy (d, in.getReadPointer (0), n);
            if (inCh > 1)
            {
                juce::FloatVectorOperations::add (d, in.getReadPointer (1), n);
                juce::FloatVectorOperations::multiply (d, 0.5f, n);
            }
            side = d;
        }
    }

    float* chans[2] = { out.getWritePointer (0), out.getWritePointer (numCh > 1 ? 1 : 0) };
    const int useCh = numCh > 1 ? 2 : 1;

    // Render up to each MIDI event, then apply it, so notes start exactly where they are in the bar.
    auto render = [&] (int from, int to)
    {
        float* seg[2] = { chans[0] + from, chans[1] + from };
        engine.process (seg, useCh, to - from, side != nullptr ? side + from : nullptr);
    };
    // At one and the same moment the endings are applied first, then everything else: when one chord replaces another
    // the new keys must not be shared out among the old ones, and a key that is in both chords must not be switched off
    // by the old chord's ending. (An ending is early if its key was already down, or does not start at this moment.
    // A note that starts and ends at this very moment keeps its order, or it would never end.)
    int pos = 0;
    for (auto it = midi.begin(); it != midi.end();)
    {
        const int when = (*it).samplePosition;
        const int at = juce::jlimit (0, n, when);
        if (at > pos) { render (pos, at); pos = at; }
        bool startsHere[128] = {};
        auto next = it;
        for (; next != midi.end() && (*next).samplePosition == when; ++next)
        {
            const auto m = (*next).getMessage();
            if (m.isNoteOn()) startsHere[m.getNoteNumber()] = true;
        }
        int early[128] = {};                      // endings of each key applied ahead of their place
        for (auto i = it; i != next; ++i)
        {
            const auto m = (*i).getMessage();
            if (m.isNoteOff() && (keyDown[m.getNoteNumber()] || ! startsHere[m.getNoteNumber()]))
            {
                handleMidi (m);
                ++early[m.getNoteNumber()];
            }
        }
        for (; it != next; ++it)
        {
            const auto m = (*it).getMessage();
            if (m.isNoteOff() && early[m.getNoteNumber()] > 0) { --early[m.getNoteNumber()]; continue; }
            handleMidi (m);
        }
    }
    if (pos < n) render (pos, n);
    for (int c = 2; c < numCh; ++c)
        out.clear (c, 0, n);
    midi.clear();
}

juce::AudioProcessorEditor* SwarmulatorAudioProcessor::createEditor()
{
    return new SwarmulatorAudioProcessorEditor (*this);
}

void SwarmulatorAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("zoom", zoom.load(), nullptr);
    if (presetShown.load() >= 0)
        state.setProperty ("preset", presetShown.load(), nullptr);       // which Preset menu entry was chosen last
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("pluginVersion", JucePlugin_VersionString);
        copyXmlToBinary (*xml, destData);
    }
}

void SwarmulatorAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            if (tree.hasProperty ("zoom")) setZoom ((int) tree["zoom"]);
            // A saved state with no "preset" entry: the menu shows "Custom".
            const int shown = tree.hasProperty ("preset") ? juce::jlimit (0, getNumPrograms() - 1, (int) tree["preset"]) : -1;
            presetShown = shown;
            programIndex = juce::jmax (0, shown);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SwarmulatorAudioProcessor();
}
