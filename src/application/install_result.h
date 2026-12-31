// how an installation ended, and what the program answers to whoever called it
#pragma once

namespace afino {

struct InstallResult {
    bool ok = false;  // the app is in place, even if some output refused the engine
    int failed = 0;   // outputs that refused it
    bool complete() const { return ok && failed == 0; }
};

// in silent mode this number is the only answer, so a refused output cannot look like success
inline int exitCode(const InstallResult& r) { return r.complete() ? 0 : 1; }

}  // namespace afino
