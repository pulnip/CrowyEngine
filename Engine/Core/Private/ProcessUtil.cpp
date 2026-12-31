#include "ProcessUtil.hpp"

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace Crowy
{
    u32 currentProcessId() {
#ifdef _WIN32
        return static_cast<u32>(_getpid());
#else
        return static_cast<u32>(getpid());
#endif
    }
}
