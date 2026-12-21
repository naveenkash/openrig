#pragma once

// Environment variables for tests, on every platform: Windows has no
// setenv/unsetenv.
#include <cstdlib>

namespace openrig::test {

inline void setEnv(const char* name, const char* value)
{
#if defined(_WIN32)
    _putenv_s(name, value);
#else
    setenv(name, value, 1);
#endif
}

inline void unsetEnv(const char* name)
{
#if defined(_WIN32)
    _putenv_s(name, ""); // an empty value removes it
#else
    unsetenv(name);
#endif
}

} // namespace openrig::test
