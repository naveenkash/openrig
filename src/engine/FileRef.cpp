#include "engine/FileRef.h"

#include <juce_cryptography/juce_cryptography.h>

#include <mutex>

namespace openrig::engine {

namespace {
std::mutex rootsMutex;

std::vector<juce::File>& roots()
{
    static std::vector<juce::File> r = [] {
        const auto docs = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("OpenRig");
        const auto data =
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("OpenRig");
        return std::vector<juce::File>{docs, data};
    }();
    return r;
}

// Files under a root with the given extension, capped so a huge folder
// can't stall the UI.
std::vector<juce::File> candidates(const juce::File& root, const juce::String& pattern)
{
    std::vector<juce::File> out;
    if (!root.isDirectory())
        return out;
    for (const auto& entry : juce::RangedDirectoryIterator(root, true, pattern, juce::File::findFiles))
    {
        out.push_back(entry.getFile());
        if (out.size() >= 4000)
            break;
    }
    return out;
}
} // namespace

std::string sha256Of(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};
    juce::FileInputStream in(file);
    if (!in.openedOk())
        return {};
    return juce::SHA256(in).toHexString().toLowerCase().toStdString();
}

void setFileSearchRoots(std::vector<juce::File> r)
{
    std::lock_guard lock(rootsMutex);
    roots() = std::move(r);
}

std::vector<juce::File> fileSearchRoots()
{
    std::lock_guard lock(rootsMutex);
    return roots();
}

juce::File resolveFile(const std::string& path, const std::string& sha256)
{
    if (path.empty())
        return {};
    // Hand-edited presets may hold a bare file name; juce::File needs an
    // absolute path, so those are only looked up by name.
    const auto text = juce::String(path);
    const bool absolute = juce::File::isAbsolutePath(text);
    const juce::File saved = absolute ? juce::File(text) : juce::File();
    if (absolute && saved.existsAsFile())
        return saved;

    const auto name = absolute ? saved.getFileName() : text.fromLastOccurrenceOf("/", false, false);
    const auto extension = name.contains(".") ? name.fromLastOccurrenceOf(".", true, false) : juce::String();
    juce::File sameName;
    for (const auto& root : fileSearchRoots())
    {
        for (const auto& f : candidates(root, name))
        {
            if (sha256.empty() || sha256Of(f) == sha256)
                return f;
            if (sameName == juce::File())
                sameName = f;
        }
    }
    if (sameName != juce::File())
        return sameName; // same name, different contents: better than nothing

    if (!sha256.empty() && extension.isNotEmpty())
        for (const auto& root : fileSearchRoots())
            for (const auto& f : candidates(root, "*" + extension))
                if (sha256Of(f) == sha256)
                    return f; // renamed

    return saved;
}

} // namespace openrig::engine
