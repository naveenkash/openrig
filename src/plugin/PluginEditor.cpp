#include "plugin/PluginEditor.h"

#include "recorder/Session.h"

#include "OpenRigArtData.h"
#include "OpenRigUiData.h"

namespace openrig {

namespace {
// Set OPENRIG_UI_DEV_URL=http://localhost:5173 to load the UI from Vite's
// dev server with hot reload instead of the copy built into the plugin.
juce::String devServerUrl() { return juce::SystemStats::getEnvironmentVariable("OPENRIG_UI_DEV_URL", {}); }

std::vector<std::byte> toBytes(const char* data, int size)
{
    const auto* begin = reinterpret_cast<const std::byte*>(data);
    return {begin, begin + size};
}

// Everything sent to the page goes as base64 (read in bridge/decode.ts). JUCE escapes what it sends one quote mark at
// a time, copying the whole text for each: the gear list as plain JSON froze the app for 16 seconds.
juce::var toPage(const nlohmann::json& json)
{
    const auto text = json.dump();
    return juce::Base64::toBase64(text.data(), text.size());
}
} // namespace

OpenRigEditor::OpenRigEditor(OpenRigProcessor& p)
    : AudioProcessorEditor(p), rigProcessor(p), controller(p.core()), browser(browserOptions())
{
    controller.setFileChooser([this](const std::string& title, const std::string& patterns, const std::string& saveAs,
                                     std::function<void(const std::string&)> done) {
        const bool save = !saveAs.empty();
        const auto start = save ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                      .getChildFile(juce::File::createLegalFileName(juce::String(saveAs)))
                                : juce::File();
        chooser = std::make_unique<juce::FileChooser>(juce::String(title), start, juce::String(patterns));
        const int mode = save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        chooser->launchAsync(mode, [done = std::move(done)](const juce::FileChooser& fc) {
            done(fc.getResult().getFullPathName().toStdString());
        });
    });

    // Live Mode's full screen: the size limit is lifted while it's on.
    controller.setFullScreenHandler([this](bool on) {
        setResizeLimits(900, 600, on ? 16384 : 1800, on ? 16384 : 1200);
        if (auto* peer = getTopLevelComponent()->getPeer())
            peer->setFullScreen(on);
    });

    addAndMakeVisible(browser);
    const auto dev = devServerUrl();
    browser.goToURL(dev.isNotEmpty() ? dev : juce::WebBrowserComponent::getResourceProviderRoot());

    // Resizable from 900x600 to 1800x1200 (F17); the size is remembered.
    setResizable(true, true);
    setResizeLimits(900, 600, 1800, 1200);
    const auto size = rigProcessor.editorSize();
    setSize(size.x, size.y);
    if (selfTest || juce::SystemStats::getEnvironmentVariable("OPENRIG_UI_SELFTEST", {}).isNotEmpty())
        selfTestRun = std::make_unique<UiSelfTest>(p, browser, selfTest);
    startTimerHz(30);
}

// The standalone app's window takes the operating system's own title bar
// (on a Mac, the three buttons at the left) in place of JUCE's drawn one.
// A plugin's window belongs to its host and is left alone.
void OpenRigEditor::parentHierarchyChanged()
{
    if (rigProcessor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        return;
    auto* window = dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent());
    if (window == nullptr || window->isUsingNativeTitleBar())
        return;
    // Changing the title bar rebuilds the native window, so not from inside
    // the callback that reports it being built.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<juce::ResizableWindow>(window)] {
        if (safe != nullptr && !safe->isUsingNativeTitleBar())
            safe->setUsingNativeTitleBar(true);
    });
}

OpenRigEditor::~OpenRigEditor() { stopTimer(); }

juce::WebBrowserComponent::Options OpenRigEditor::browserOptions()
{
    using Options = juce::WebBrowserComponent::Options;
    auto options =
        Options{}
            .withBackend(Options::Backend::webview2)
            .withWinWebView2Options(Options::WinWebView2{}.withUserDataFolder(
                juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("OpenRig")))
            .withNativeIntegrationEnabled()
            .withKeepPageLoadedWhenBrowserIsHidden()
            .withNativeFunction("invoke", [this](const juce::Array<juce::var>& args,
                                                 juce::WebBrowserComponent::NativeFunctionCompletion done) {
                const auto command = args.isEmpty() ? std::string() : args[0].toString().toStdString();
                const auto payload = args.size() > 1 ? args[1].toString().toStdString() : std::string("{}");
                auto json = nlohmann::json::parse(payload, nullptr, false);
                if (!json.is_object())
                    json = nlohmann::json::object();
                done(toPage(controller.handle(command, json)));
            });
    const auto dev = devServerUrl();
    return dev.isNotEmpty() ? options.withResourceProvider(resource, juce::URL(dev).getOrigin())
                            : options.withResourceProvider(resource);
}

namespace {
// One of the pictures of the gear, by the file name it was compiled in from.
std::optional<juce::WebBrowserComponent::Resource> picture(const juce::String& name)
{
    for (int i = 0; i < OpenRigArtData::namedResourceListSize; ++i)
        if (name == OpenRigArtData::originalFilenames[i])
        {
            int size = 0;
            const auto* data = OpenRigArtData::getNamedResource(OpenRigArtData::namedResourceList[i], size);
            return juce::WebBrowserComponent::Resource{toBytes(data, size), "image/webp"};
        }
    return std::nullopt;
}
} // namespace

std::optional<juce::WebBrowserComponent::Resource> OpenRigEditor::resource(const juce::String& url)
{
    const auto path = url.upToFirstOccurrenceOf("?", false, false);
    if (path == "/" || path == "/index.html")
        return juce::WebBrowserComponent::Resource{
            toBytes(OpenRigUiData::index_html, OpenRigUiData::index_htmlSize), "text/html"};
    if (path.startsWith("/art/"))
        return picture(path.fromFirstOccurrenceOf("/art/", false, false));
    return std::nullopt;
}

void OpenRigEditor::timerCallback()
{
    if (selfTestRun != nullptr)
        selfTestRun->tick(controller.isConnected());
    if (!controller.isConnected())
        return;
    for (auto& event : controller.poll())
        browser.emitEventIfBrowserIsVisible(juce::Identifier(juce::String(event.name)), toPage(event.payload));
}

void OpenRigEditor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff0f1012)); }

void OpenRigEditor::resized()
{
    browser.setBounds(getLocalBounds());
    rigProcessor.setEditorSize({getWidth(), getHeight()});
}

} // namespace openrig
