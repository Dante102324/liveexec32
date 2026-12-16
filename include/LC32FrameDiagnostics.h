#ifndef LC32_FRAME_DIAGNOSTICS_H
#define LC32_FRAME_DIAGNOSTICS_H

#include <stdint.h>
#include <stdbool.h>

/* Default-off compile-time build option. Enabled summaries go to stderr only. */
#ifndef LC32_FRAME_DIAGNOSTICS
#define LC32_FRAME_DIAGNOSTICS 0
#endif

#ifdef __cplusplus
extern "C" {
#endif

#if LC32_FRAME_DIAGNOSTICS
uint64_t LC32FrameDiagnosticsNow(void);
void LC32FrameDiagnosticsCallback(uint64_t started);
void LC32FrameDiagnosticsDraw(void);
bool LC32FrameDiagnosticsSampleBridge(void);
void LC32FrameDiagnosticsBridge(uint64_t started, uint64_t finished);
void LC32FrameDiagnosticsPresent(bool drawable, bool success,
                                 uint64_t started, uint64_t finished);
#endif

#ifdef __cplusplus
}
#endif

#endif
