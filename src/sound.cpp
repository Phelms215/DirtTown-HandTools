#include "sound.h"
#include "hand/saw.h"
#include <atomic>
#include <windows.h>
#include <mmsystem.h>

namespace sound {
static std::atomic<bool> on;
static std::atomic<float> rev, load, volume;
static std::atomic<ULONGLONG> told;

static DWORD WINAPI Play(LPVOID) {
    constexpr int BUFFERS = 6, SAMPLES = 512;                      // 70 ms ahead
    static int16_t data[BUFFERS][SAMPLES];
    static WAVEHDR head[BUFFERS];
    static hand::Engine engine;
    WAVEFORMATEX f{ WAVE_FORMAT_PCM, 1, hand::Engine::RATE, hand::Engine::RATE * 2, 2, 16, 0 };
    const HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    for (;;) {
        while (!on) Sleep(30);
        HWAVEOUT out = nullptr;
        if (!done || waveOutOpen(&out, WAVE_MAPPER, &f, (DWORD_PTR)done, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) { Sleep(3000); continue; }      // no speakers just now
        for (int i = 0; i < BUFFERS; i++) {
            head[i] = {}; head[i].lpData = (LPSTR)data[i]; head[i].dwBufferLength = sizeof data[i];
            waveOutPrepareHeader(out, &head[i], sizeof head[i]);
            head[i].dwFlags |= WHDR_DONE;
        }
        for (float now = 0; ; ) {
            engine.Run(on);
            engine.Give(rev, load);
            bool failed = false;
            for (int i = 0; i < BUFFERS && !failed; i++) {
                if (!(head[i].dwFlags & WHDR_DONE)) continue;
                now += ((GetTickCount64() - told < 200 ? (float)volume : 0) - now) * .4f;
                engine.Make(data[i], SAMPLES, now);
                head[i].dwFlags &= ~WHDR_DONE;
                failed = waveOutWrite(out, &head[i], sizeof head[i]) != MMSYSERR_NOERROR;
            }
            if (failed || (!on && engine.Silent())) break;
            WaitForSingleObject(done, 100);
        }
        waveOutReset(out);
        for (WAVEHDR& h : head) waveOutUnprepareHeader(out, &h, sizeof h);
        waveOutClose(out);
        if (on) Sleep(500);                                        // the speakers went away: it opens them anew
    }
}
void Saw(bool runs, float r, float l, float v) {
    static bool playing = false;
    on = runs; rev = r; load = l; volume = v; told = GetTickCount64();
    if (!runs || playing) return;
    playing = true;
    if (const HANDLE t = CreateThread(nullptr, 0, Play, nullptr, 0, nullptr)) CloseHandle(t);
}
}
