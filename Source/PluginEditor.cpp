#include "PluginEditor.h"
#include "BinaryData.h"
using namespace motown;

#if MOTOWN_WEBVIEW
static std::optional<juce::WebBrowserComponent::Resource> res (const char* d, int n, const char* mime)
{
    std::vector<std::byte> v ((size_t) n); std::memcpy (v.data(), d, (size_t) n); return juce::WebBrowserComponent::Resource { std::move (v), mime };
}
static juce::MemoryBlock decode (const juce::String& b64) { juce::MemoryOutputStream o; juce::Base64::convertFromBase64 (o, b64); return o.getMemoryBlock(); }

MoTownEditor::MoTownEditor (MoTownProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    using O = juce::WebBrowserComponent::Options;
    auto opts = O{};
   #if JUCE_WINDOWS
    opts = opts.withBackend (O::Backend::webview2).withWinWebView2Options (O::WinWebView2{}.withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MoTownWebView")));
   #endif
    opts = opts.withNativeIntegrationEnabled()
        .withResourceProvider ([] (const juce::String& url) -> std::optional<juce::WebBrowserComponent::Resource>
        {
            if (url == "/" || url == "/index.html" || url.isEmpty()) return res (BinaryData::ui_html, BinaryData::ui_htmlSize, "text/html");
            if (url == "/three.min.js") return res (BinaryData::three_min_js, BinaryData::three_min_jsSize, "text/javascript");
            return std::nullopt;
        })
        .withEventListener ("ready", [this] (const juce::var&) { ready = true; sent.assign (paramTable().size() + 6, -9999.f); sendAllParams(); })
        .withEventListener ("note", [this] (const juce::var& o) { proc.uiNote ((int) o["n"], (float) (double) o["v"], (int) o["on"] != 0); })
        .withEventListener ("zip", [this] (const juce::var&) { proc.uiZip(); })
        .withEventListener ("param", [this] (const juce::var& o)
        {
            if (auto* prm = proc.apvts.getParameter (o["id"].toString()))
            { const float v = (float) (double) o["v"]; prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
        })
        .withEventListener ("dragMidi", [this] (const juce::var& o)
        {
            auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MoTown-TapeLoop.mid"); auto mb = decode (o["b64"].toString());
            if (f.replaceWithData (mb.getData(), mb.getSize())) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
        })
        .withEventListener ("saveMidi", [this] (const juce::var& o)
        {
            auto mb = std::make_shared<juce::MemoryBlock> (decode (o["b64"].toString()));
            chooser = std::make_unique<juce::FileChooser> ("Save MIDI", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("MoTown-TapeLoop.mid"), "*.mid");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [mb] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) f.replaceWithData (mb->getData(), mb->getSize()); });
        });
    web = std::make_unique<juce::WebBrowserComponent> (opts);
    addAndMakeVisible (*web);
    web->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
    setResizable (true, true); setResizeLimits (900, 600, 2600, 1600); setSize (1180, 740);
    startTimerHz (30);
}
MoTownEditor::~MoTownEditor() { stopTimer(); }
void MoTownEditor::resized() { if (web) web->setBounds (getLocalBounds()); }

void MoTownEditor::sendAllParams() { std::fill (sent.begin(), sent.end(), -9999.f); timerCallback(); }

void MoTownEditor::timerCallback()
{
    if (! ready || web == nullptr) return;
    juce::String js;
    size_t k = 0;
    auto push = [&] (const juce::String& id, float v) { if (std::abs (sent[k] - v) > 1e-6f) { sent[k] = v; js << "motown.p('" << id << "'," << juce::String (v, 6) << ");"; } ++k; };
    for (auto& d : paramTable()) push (d.id, proc.apvts.getRawParameterValue (d.id)->load());
    for (auto* id : { "model", "feel", "tape", "ips30", "mlb", "mlw" }) push (id, proc.apvts.getRawParameterValue (id)->load());
    juce::String ev; MoTownProcessor::Ev e;
    while (proc.popHostEv (e)) ev << (ev.isEmpty() ? "" : ",") << "[" << e.n << "," << juce::String (e.v, 3) << "," << (e.on ? 1 : 0) << "]";
    js << "motown.tick(" << juce::String (proc.lvlL.load(), 4) << "," << juce::String (proc.lvlR.load(), 4) << "," << juce::String (proc.lvlB.load(), 4) << ",[" << ev << "]);";
    web->evaluateJavascript (js);
}
#else
MoTownEditor::MoTownEditor (MoTownProcessor& p) : AudioProcessorEditor (&p), proc (p) { setSize (480, 160); }
MoTownEditor::~MoTownEditor() {}
void MoTownEditor::resized() {}
void MoTownEditor::timerCallback() {}
void MoTownEditor::sendAllParams() {}
#endif
