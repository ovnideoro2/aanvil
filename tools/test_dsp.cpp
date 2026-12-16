// Prueba offline del motor: los 49 programas, con el reloj del host y con el interno. Falla si algo da NaN,
// se dispara de nivel o si un programa queda mudo.
#include "../Source/Programs.h"

#include <cstdio>
#include <memory>

int main()
{
    using namespace anvil;
    const auto defs = makeParams();
    const int n = (int)factoryPrograms().size();
    if (n != 49) { std::printf("FAIL: %d programas\n", n); return 1; }
    auto eng = std::make_unique<Engine>();
    int fails = 0;
    for (double sr : {44100.0, 48000.0, 96000.0})
        for (int clock : {(int)ClockMpc, (int)ClockInt})
            for (int k = 0; k < n; ++k)
            {
                Values v = programValues(k, defs);
                v[kClock] = (float)clock;
                const Settings st = settingsFrom(v);
                Seq q = seqFrom(v);
                q.playing = q.ppqValid = true;
                q.ppqPerSample = 120.0 / 60.0 / sr;
                eng->prepare(sr);
                float L[256], R[256], peak = 0;
                bool bad = false;
                const int blocks = (int)(2.0 * sr / 256);
                for (int b = 0; b < blocks; ++b)
                {
                    q.ppq = b * 256 * q.ppqPerSample;
                    eng->setupFx(st, 120.0, 256);
                    eng->render(st, q, L, R, 256);
                    for (int i = 0; i < 256; ++i)
                    {
                        if (!std::isfinite(L[i]) || !std::isfinite(R[i])) bad = true;
                        peak = std::max(peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
                    }
                }
                if (bad || peak > 1.01f || peak < 0.005f)
                {
                    std::printf("FAIL: %s sr=%.0f clock=%d pico=%f nan=%d\n", factoryPrograms()[(size_t)k].name, sr, clock, peak, (int)bad);
                    ++fails;
                }
            }
    std::printf("%s: %d programas, %d fallos\n", fails ? "FAIL" : "OK", n, fails);
    return fails ? 1 : 0;
}
