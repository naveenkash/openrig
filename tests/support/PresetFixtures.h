#pragma once

// Rigs to save, load and compare.

#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "plugin/PluginProcessor.h"
#include "presets/PresetLibrary.h"
#include "support/Env.h"
#include "support/TestHost.h"

#include <cstdlib>

namespace openrig::test {

// Points an environment variable at a fresh folder for one test.
struct ScopedDir
{
    const char* variable;
    juce::File dir = juce::File::createTempFile("openrig-presets");

    explicit ScopedDir(const char* var) : variable(var)
    {
        dir.createDirectory();
        set(dir.getFullPathName());
    }

    ~ScopedDir()
    {
        set({});
        dir.deleteRecursively();
    }

    void set(const juce::String& value)
    {
#if JUCE_WINDOWS
        _putenv_s(variable, value.toRawUTF8());
#else
        if (value.isEmpty())
            test::unsetEnv(variable);
        else
            test::setEnv(variable, value.toRawUTF8());
#endif
    }
};

inline void prepare(OpenRigProcessor& proc)
{
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    proc.core().session().waitForLoads();
    proc.core().service();
}

inline int firstNode(OpenRigProcessor& proc, const std::string& zone)
{
    const auto& blocks = proc.core().session().rig().zone(zone);
    return blocks.empty() ? 0 : blocks.front()->nodeId;
}

} // namespace openrig::test
