#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace motown;

juce::AudioProcessorValueTreeState::ParameterLayout MoTownProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& d : paramTable())
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { d.id, 1 }, d.name, juce::NormalisableRange<float> (d.mn, d.mx), d.df));
    l.add (std::make_unique<juce::AudioParameterInt>  (juce::ParameterID { "model", 1 }, "GS1 Voicing", 0, 2, 0));
    l.add (std::make_unique<juce::AudioParameterInt>  (juce::ParameterID { "feel", 1 }, "Feeling", 0, 2, 0));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "tape", 1 }, "Tape Pass", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "ips30", 1 }, "Tape 30 IPS", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "mlb", 1 }, "Mute Bell Layer", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "mlw", 1 }, "Mute Body Layer", false));
    return l;
}

MoTownProcessor::MoTownProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MOTOWN", layout())
{
    for (auto& d : paramTable()) raw.push_back (apvts.getRawParameterValue (d.id));
    pModel = apvts.getRawParameterValue ("model"); pFeel = apvts.getRawParameterValue ("feel"); pTape = apvts.getRawParameterValue ("tape");
    pIps = apvts.getRawParameterValue ("ips30"); pMlb = apvts.getRawParameterValue ("mlb"); pMlw = apvts.getRawParameterValue ("mlw");
}

EP MoTownProcessor::readParams() const
{
    EP p; size_t i = 0; auto g = [&] { return raw[i++]->load(); };
    p.bell=g(); p.bite=g(); p.warm=g(); p.chor=g(); p.space=g(); p.glue=g(); p.vol=g(); p.lb=g(); p.lw=g(); p.r1=g(); p.r2=g(); p.rb=g(); p.td=g(); p.bd=g(); p.ad=g(); p.vc=g();
    p.vfm=g(); p.ks=g(); p.det=g(); p.th=g(); p.att=g(); p.wow=g(); p.hiss=g(); p.bias=g(); p.comp=g(); p.eql=g(); p.eqa=g(); p.cr=g(); p.cd=g(); p.sus=g(); p.dmp=g();
    p.model = juce::jlimit (0, 2, (int) pModel->load()); p.feel = juce::jlimit (0, 2, (int) pFeel->load());
    p.tape = pTape->load() > .5f; p.ips30 = pIps->load() > .5f; p.mlb = pMlb->load() > .5f; p.mlw = pMlw->load() > .5f;
    return p;
}

void MoTownProcessor::prepareToPlay (double sr, int block) { eng.prepare (sr, block); eng.setParams (readParams()); sustain = false; std::fill (std::begin (sustained), std::end (sustained), false); }

void MoTownProcessor::uiNote (int n, float v, bool on)
{
    int s1, n1, s2, n2; uiFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) { uiBuf[s1] = { n, v, on }; uiFifo.finishedWrite (1); }
}
bool MoTownProcessor::popHostEv (Ev& e)
{
    if (hostFifo.getNumReady() < 1) return false;
    int s1, n1, s2, n2; hostFifo.prepareToRead (1, s1, n1, s2, n2); e = hostBuf[s1]; hostFifo.finishedRead (1); return true;
}
void MoTownProcessor::hostNote (int n, float v, bool on)
{
    int s1, n1, s2, n2; hostFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) { hostBuf[s1] = { n, v, on }; hostFifo.finishedWrite (1); }
}

void MoTownProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int num = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2) { buffer.clear(); return; }
    eng.setParams (readParams());
    if (zipReq.exchange (false)) eng.triggerZip();
    for (int k = uiFifo.getNumReady(); k > 0; --k)
    {
        int s1, n1, s2, n2; uiFifo.prepareToRead (1, s1, n1, s2, n2); const Ev e = uiBuf[s1]; uiFifo.finishedRead (1);
        if (e.on) eng.noteOn (e.n, e.v); else eng.noteOff (e.n);
    }
    float* L = buffer.getWritePointer (0); float* R = buffer.getWritePointer (1);
    int pos = 0;
    auto renderTo = [&] (int end) { end = juce::jlimit (pos, num, end); if (end > pos) { eng.render (L + pos, R + pos, end - pos); pos = end; } };
    for (const auto meta : midi)
    {
        renderTo (meta.samplePosition);
        const auto m = meta.getMessage();
        if (m.isNoteOn())  { eng.noteOn (m.getNoteNumber(), m.getFloatVelocity()); hostNote (m.getNoteNumber(), m.getFloatVelocity(), true); }
        else if (m.isNoteOff()) { const int n = m.getNoteNumber(); if (sustain) sustained[n] = true; else eng.noteOff (n); hostNote (n, 0, false); }
        else if (m.isSustainPedalOn()) sustain = true;
        else if (m.isSustainPedalOff()) { sustain = false; for (int n = 0; n < 128; ++n) if (sustained[n]) { sustained[n] = false; eng.noteOff (n); } }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { eng.allNotesOff(); std::fill (std::begin (sustained), std::end (sustained), false); }
    }
    renderTo (num);
    lvlL.store (eng.rmsL); lvlR.store (eng.rmsR); lvlB.store (eng.bass);
}

juce::AudioProcessorEditor* MoTownProcessor::createEditor() { return new MoTownEditor (*this); }
void MoTownProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d); }
void MoTownProcessor::setStateInformation (const void* data, int size)
{ if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MoTownProcessor(); }
