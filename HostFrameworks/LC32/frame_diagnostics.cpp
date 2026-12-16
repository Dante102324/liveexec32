#include "LC32FrameDiagnostics.h"

#if LC32_FRAME_DIAGNOSTICS

#include <algorithm>
#include <atomic>
#include <mutex>
#include <stddef.h>
#include <stdio.h>
#include <time.h>

namespace {

constexpr size_t kSampleCapacity = 1024;
constexpr uint64_t kReportIntervalNs = UINT64_C(2000000000);
constexpr uint64_t kBridgeSamplingMask = 63;

std::atomic<uint64_t> drawCalls{0};
std::atomic<uint64_t> bridgeCalls{0};

std::mutex summaryMutex;
uint64_t callbackCount;
uint64_t callbackDurationNs;
uint64_t callbackDurationMaxNs;
uint64_t callbackIntervals[kSampleCapacity];
size_t callbackIntervalCount;
size_t callbackIntervalNext;
uint64_t lastCallbackStart;

uint64_t presentCount;
uint64_t drawablePresentCount;
uint64_t successfulDrawablePresentCount;
uint64_t freshDrawablePresentCount;
uint64_t presentFailureCount;
uint64_t presentDurationNs;
uint64_t presentDurationMaxNs;
uint64_t freshIntervals[kSampleCapacity];
size_t freshIntervalCount;
size_t freshIntervalNext;
uint64_t lastPresentedDrawCount;
uint64_t lastFreshPresentation;

uint64_t bridgeSampleCount;
uint64_t bridgeDurationNs;
uint64_t bridgeDurationMaxNs;

uint64_t windowStart;
uint64_t nextSummary;
uint64_t summaryDrawCount;
bool announced;

void AddSample(uint64_t *samples, size_t &count, size_t &next,
               uint64_t value) {
    if(count < kSampleCapacity) samples[count++] = value;
    else {
        samples[next] = value;
        next = (next + 1) % kSampleCapacity;
    }
}

uint64_t Percentile(uint64_t *samples, size_t count, unsigned percent) {
    if(!count) return 0;
    std::sort(samples, samples + count);
    const size_t index = (count * percent - 1) / 100;
    return samples[index];
}

double Milliseconds(uint64_t nanoseconds) {
    return static_cast<double>(nanoseconds) / 1000000.0;
}

double Average(uint64_t total, uint64_t count) {
    return count ? static_cast<double>(total) / static_cast<double>(count)
                 : 0.0;
}

void ResetWindow(uint64_t now) {
    callbackCount = callbackDurationNs = callbackDurationMaxNs = 0;
    callbackIntervalCount = callbackIntervalNext = 0;
    lastCallbackStart = 0;
    presentCount = drawablePresentCount =
        successfulDrawablePresentCount = freshDrawablePresentCount = 0;
    presentFailureCount = presentDurationNs = presentDurationMaxNs = 0;
    freshIntervalCount = freshIntervalNext = 0;
    lastFreshPresentation = 0;
    bridgeSampleCount = bridgeDurationNs = bridgeDurationMaxNs = 0;
    lastPresentedDrawCount = drawCalls.load(std::memory_order_relaxed);
    summaryDrawCount = lastPresentedDrawCount;
    windowStart = now;
    nextSummary = now + kReportIntervalNs;
}

void MaybeSummary(uint64_t now) {
    if(!windowStart) ResetWindow(now);
    if(now < nextSummary) return;

    const uint64_t draws = drawCalls.load(std::memory_order_relaxed);
    const uint64_t windowDraws = draws - summaryDrawCount;
    const uint64_t elapsed = now - windowStart;
    const double seconds = elapsed ? static_cast<double>(elapsed) / 1e9 : 0.0;
    const double callbackHz = seconds
        ? static_cast<double>(callbackCount) / seconds : 0.0;
    const double freshFps = seconds
        ? static_cast<double>(freshDrawablePresentCount) / seconds : 0.0;

    const uint64_t callbackAverage = callbackIntervalCount
        ? Percentile(callbackIntervals, callbackIntervalCount, 50) : 0;
    const uint64_t callbackP95 = callbackIntervalCount
        ? Percentile(callbackIntervals, callbackIntervalCount, 95) : 0;
    const uint64_t callbackMaximum = callbackIntervalCount
        ? callbackIntervals[callbackIntervalCount - 1] : 0;
    const uint64_t freshAverage = freshIntervalCount
        ? Percentile(freshIntervals, freshIntervalCount, 50) : 0;
    const uint64_t freshP95 = freshIntervalCount
        ? Percentile(freshIntervals, freshIntervalCount, 95) : 0;
    const uint64_t freshMaximum = freshIntervalCount
        ? freshIntervals[freshIntervalCount - 1] : 0;

    fprintf(stderr,
        "LC32 frame diagnostics: window=%.2fs display-callbacks=%llu "
        "display-hz=%.1f display-interval-median=%.2fms p95=%.2fms "
        "max=%.2fms callback-invoke-avg=%.3fms max=%.3fms draws=%llu "
        "drawable-presents=%llu successful-drawable-presents=%llu "
        "fresh-drawable-presents=%llu fresh-fps=%.1f "
        "fresh-interval-median=%.2fms p95=%.2fms max=%.2fms "
        "present-call-avg=%.3fms max=%.3fms present-failures=%llu "
        "es-bridge-samples=%llu es-bridge-avg=%.3fms max=%.3fms "
        "sampling=every-%llu-es-dispatches\n",
        Milliseconds(elapsed), (unsigned long long)callbackCount, callbackHz,
        Milliseconds(callbackAverage), Milliseconds(callbackP95),
        Milliseconds(callbackMaximum),
        Average(callbackDurationNs, callbackCount),
        Milliseconds(callbackDurationMaxNs), (unsigned long long)windowDraws,
        (unsigned long long)drawablePresentCount,
        (unsigned long long)successfulDrawablePresentCount,
        (unsigned long long)freshDrawablePresentCount, freshFps,
        Milliseconds(freshAverage), Milliseconds(freshP95),
        Milliseconds(freshMaximum),
        Average(presentDurationNs, presentCount),
        Milliseconds(presentDurationMaxNs),
        (unsigned long long)presentFailureCount,
        (unsigned long long)bridgeSampleCount,
        Average(bridgeDurationNs, bridgeSampleCount),
        Milliseconds(bridgeDurationMaxNs),
        (unsigned long long)(kBridgeSamplingMask + 1));
    fflush(stderr);

    ResetWindow(now);
}

} // namespace

uint64_t LC32FrameDiagnosticsNow(void) {
    struct timespec time = {};
    clock_gettime(CLOCK_MONOTONIC, &time);
    return static_cast<uint64_t>(time.tv_sec) * UINT64_C(1000000000) +
        static_cast<uint64_t>(time.tv_nsec);
}

void LC32FrameDiagnosticsCallback(uint64_t started) {
    const uint64_t now = LC32FrameDiagnosticsNow();
    std::lock_guard<std::mutex> lock(summaryMutex);
    if(!windowStart) ResetWindow(started);
    ++callbackCount;
    const uint64_t duration = now - started;
    callbackDurationNs += duration;
    callbackDurationMaxNs = std::max(callbackDurationMaxNs, duration);
    if(lastCallbackStart)
        AddSample(callbackIntervals, callbackIntervalCount,
            callbackIntervalNext, started - lastCallbackStart);
    lastCallbackStart = started;
    if(!announced) {
        fprintf(stderr, "LC32 frame diagnostics enabled: 2.00s summaries\n");
        announced = true;
    }
    MaybeSummary(now);
}

void LC32FrameDiagnosticsDraw(void) {
    drawCalls.fetch_add(1, std::memory_order_relaxed);
}

bool LC32FrameDiagnosticsSampleBridge(void) {
    return (bridgeCalls.fetch_add(1, std::memory_order_relaxed) &
        kBridgeSamplingMask) == 0;
}

void LC32FrameDiagnosticsBridge(uint64_t started, uint64_t finished) {
    const uint64_t duration = finished - started;
    std::lock_guard<std::mutex> lock(summaryMutex);
    if(!windowStart) ResetWindow(finished);
    ++bridgeSampleCount;
    bridgeDurationNs += duration;
    bridgeDurationMaxNs = std::max(bridgeDurationMaxNs, duration);
    MaybeSummary(finished);
}

void LC32FrameDiagnosticsPresent(bool drawable, bool success,
        uint64_t started, uint64_t finished) {
    std::lock_guard<std::mutex> lock(summaryMutex);
    if(!windowStart) ResetWindow(finished);
    ++presentCount;
    const uint64_t duration = finished - started;
    presentDurationNs += duration;
    presentDurationMaxNs = std::max(presentDurationMaxNs, duration);
    if(!success) ++presentFailureCount;
    if(drawable) {
        ++drawablePresentCount;
        if(success) {
            ++successfulDrawablePresentCount;
            const uint64_t draws = drawCalls.load(std::memory_order_relaxed);
            if(draws != lastPresentedDrawCount) {
                ++freshDrawablePresentCount;
                lastPresentedDrawCount = draws;
                if(lastFreshPresentation)
                    AddSample(freshIntervals, freshIntervalCount,
                        freshIntervalNext, finished - lastFreshPresentation);
                lastFreshPresentation = finished;
            }
        }
    }
    MaybeSummary(finished);
}

#else

extern "C" void LC32FrameDiagnosticsNotBuilt(void) {}

#endif
