/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "stallmonitor.h"

#include <QCoreApplication>
#include <QTimer>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include <execinfo.h>
#include <pthread.h>
#include <signal.h>
#include <unistd.h>

namespace Gwenview
{
namespace
{
using Clock = std::chrono::steady_clock;
std::atomic<qint64> sLastBeat{0};
std::atomic<int> sSamples{0};
Clock::time_point sStart;

qint64 nowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - sStart).count();
}

void sampleStack(int)
{
    // Runs on the stuck main thread. backtrace_symbols_fd does not allocate.
    void *frames[64];
    const int count = backtrace(frames, 64);
    static const char header[] = "[stall] stack of the main thread:\n";
    (void)!write(STDERR_FILENO, header, sizeof(header) - 1);
    backtrace_symbols_fd(frames, count, STDERR_FILENO);
    ++sSamples;
}
}

void startStallMonitor()
{
    if (!qEnvironmentVariableIsSet("GHAWREN_STALL_LOG"))
        return;
    bool ok = false;
    const int threshold = qMax(20, qEnvironmentVariableIntValue("GHAWREN_STALL_LOG", &ok));
    sStart = Clock::now();
    sLastBeat = 0;
    struct sigaction action {
    };
    action.sa_handler = sampleStack;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    sigaction(SIGUSR2, &action, nullptr);

    auto beat = new QTimer(qApp);
    beat->setInterval(5);
    beat->setTimerType(Qt::PreciseTimer);
    QObject::connect(beat, &QTimer::timeout, qApp, [] {
        sLastBeat = nowMs();
    });
    beat->start();

    const pthread_t mainThread = pthread_self();
    std::thread([mainThread, threshold] {
        qint64 stalledSince = -1;
        qint64 lastSample = 0;
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            const qint64 now = nowMs();
            const qint64 beatAt = sLastBeat.load();
            if (now - beatAt >= threshold) {
                // Sample at the threshold, then twice a second while it lasts.
                if (stalledSince != beatAt) {
                    stalledSince = beatAt;
                    lastSample = 0;
                }
                if (lastSample == 0 || now - lastSample >= 500) {
                    lastSample = now;
                    pthread_kill(mainThread, SIGUSR2);
                }
            } else if (stalledSince >= 0) {
                std::fprintf(stderr, "[stall] %lld ms without events, from t=%lld ms\n", static_cast<long long>(beatAt - stalledSince), static_cast<long long>(stalledSince));
                stalledSince = -1;
            }
        }
    }).detach();
    std::fprintf(stderr, "[stall] monitor on, threshold %d ms\n", threshold);
}
}
