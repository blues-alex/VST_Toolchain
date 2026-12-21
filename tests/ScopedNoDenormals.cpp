#include "dsp/ScopedNoDenormals.hpp"

#if defined(__x86_64__) || defined(__SSE2_MATH__)
#include <xmmintrin.h>
#include <cstdio>

int main()
{
    constexpr unsigned daz = 1u << 6, ftz = 1u << 15;
    const unsigned original = _mm_getcsr();
    const unsigned modes[] = {0, daz, ftz, daz | ftz};
    for (unsigned mode : modes) {
        const unsigned host = (original & ~(daz | ftz)) | mode;
        _mm_setcsr(host);
        unsigned inside;
        {
            const dsp::ScopedNoDenormals guard;
            inside = _mm_getcsr();
        }
        const unsigned restored = _mm_getcsr();
        _mm_setcsr(original);
        if (inside != (host | daz | ftz) || restored != host) {
            std::fprintf(stderr, "MXCSR: host=%#x, inside=%#x, restored=%#x\n", host, inside, restored);
            return 1;
        }
    }
    return 0;
}
#else
int main() { return 77; } // MXCSR is specific to x86.
#endif
