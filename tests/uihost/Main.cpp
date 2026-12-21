// UI smoke test: opens the real editor (web view + React UI + bridge) in a
// window without any audio device, waits for the page to connect, prints
// what it rendered and exits. Exit code 0 means the UI loaded and talked to
// the C++ side. Run: openrig_uihost [--keep-open]
#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

juce::AudioProcessorEditor* openrig::OpenRigProcessor::createEditor() { return new OpenRigEditor(*this); }

namespace {

class HostWindow final : public juce::DocumentWindow
{
public:
    explicit HostWindow(juce::AudioProcessor& p)
        : DocumentWindow("OpenRig UI host", juce::Colours::black, DocumentWindow::closeButton), processor(p)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(processor.createEditorAndMakeActive(), true);
        setResizable(true, false);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    ~HostWindow() override
    {
        // Plugin wrappers tell the processor before deleting its editor.
        if (auto* editor = dynamic_cast<juce::AudioProcessorEditor*>(getContentComponent()))
            processor.editorBeingDeleted(editor);
        clearContentComponent();
    }

    void closeButtonPressed() override { juce::JUCEApplication::quit(); }

private:
    juce::AudioProcessor& processor;
};

class UiHostApp final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "OpenRig UI host"; }
    const juce::String getApplicationVersion() override { return "1.0"; }

    void initialise(const juce::String& args) override
    {
        openrig::OpenRigEditor::selfTest = !args.contains("--keep-open");
        // It stands in for the standalone app (mode buttons, the looper).
        juce::PluginHostType::jucePlugInClientCurrentWrapperType = juce::AudioProcessor::wrapperType_Standalone;
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Standalone);
        processor = std::make_unique<openrig::OpenRigProcessor>();
        juce::AudioProcessor::setTypeOfNextNewPlugin(juce::AudioProcessor::wrapperType_Undefined);
        processor->setRateAndBufferSizeDetails(48000.0, 256);
        processor->prepareToPlay(48000.0, 256);
        window = std::make_unique<HostWindow>(*processor);
    }

    void shutdown() override
    {
        window.reset();
        processor.reset();
    }

    void systemRequestedQuit() override { quit(); }

private:
    std::unique_ptr<openrig::OpenRigProcessor> processor;
    std::unique_ptr<HostWindow> window;
};

} // namespace

START_JUCE_APPLICATION(UiHostApp)
