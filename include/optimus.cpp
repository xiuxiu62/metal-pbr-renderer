#include "defines.hpp"

#if _WIN32
#define EXPORT_SYMBOL __declspec(dllexport)
#else
#define EXPORT_SYMBOL
#endif

extern "C" {
EXPORT_SYMBOL s32 NvOptimusEnablement = 1;
EXPORT_SYMBOL s32 AmdPowerXpressRequestHighPerformance = 1;
}
