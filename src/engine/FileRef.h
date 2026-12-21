#pragma once

#include <juce_core/juce_core.h>

#include <string>
#include <vector>

namespace openrig::engine {

// Presets refer to user files (captures, IRs) by path plus a SHA-256 of the
// contents (F11), so a file that was moved or renamed can be found again.

// Lower-case hex SHA-256 of a file's contents, or "" if it can't be read.
// Reads the whole file: call it from the loader thread, not the audio thread.
std::string sha256Of(const juce::File& file);

// Folders searched for files that are no longer at their saved path. The
// defaults are OpenRig's folders in Documents and application data. Message
// thread.
void setFileSearchRoots(std::vector<juce::File> roots);
std::vector<juce::File> fileSearchRoots();

// Finds a referenced file. Returns the saved path if it exists. Otherwise it
// looks under the search roots for a file with the same name, preferring one
// whose hash matches, and then for any file whose hash matches when the name
// changed (only among files of the same extension and size class, to keep
// the scan cheap). If nothing is found it returns the saved path, so loading
// fails with a clear "not found" error. Message thread.
juce::File resolveFile(const std::string& path, const std::string& sha256);

} // namespace openrig::engine
