// the core and the use cases must build without windows; an adapter that leaks in stops here
#include "../../src/application/audio_protection.h"
#include "../../src/application/engine_outputs.h"
#include "../../src/application/install_result.h"
#include "../../src/application/other_equalizer.h"
#include "../../src/core/preferences.h"
#include "../../src/core/presets.h"
#ifdef _WINDOWS_
#error "src/core and src/application must not include windows.h"
#endif
