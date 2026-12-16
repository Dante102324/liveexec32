#include "LC32FrameDiagnostics.h"

#include <stdint.h>

int main(void) {
    const uint64_t started = LC32FrameDiagnosticsNow();
    if(!started) return 1;
    LC32FrameDiagnosticsDraw();
    LC32FrameDiagnosticsCallback(started);
    LC32FrameDiagnosticsBridge(started, started + 1000);
    LC32FrameDiagnosticsPresent(true, true, started, started + 1000);
    LC32FrameDiagnosticsPresent(false, false, started, started + 1000);

    // The bridge timing is sampled every 64th dispatch, starting with the first.
    if(!LC32FrameDiagnosticsSampleBridge()) return 1;
    for(unsigned i = 0; i < 63; ++i) {
        if(LC32FrameDiagnosticsSampleBridge()) return 1;
    }
    if(!LC32FrameDiagnosticsSampleBridge()) return 1;
    return 0;
}
