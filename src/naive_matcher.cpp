#include "interface.hpp"

#include <assert.h>

bool NaivePatternMatcher::Matches(const Pattern& pattern, std::span<const uint8_t> haystack, Level level)
{
    if (haystack.size() < pattern.size) [[unlikely]]
        return false;

    size_t off = 0;

    switch (level) {
        case Level::SSE2:
            while (pattern.size - off >= sizeof(__m128i)) {
                __m128i m = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pattern.mask.data() + off));
                __m128i t = _mm_loadu_si128(reinterpret_cast<const __m128i*>(haystack.data() + off));
                __m128i a = _mm_and_si128(m, t);
                __m128i p = _mm_loadu_si128(reinterpret_cast<const __m128i*>(pattern.bytes.data() + off));
                __m128i c = _mm_cmpeq_epi8(a, p);
                if (_mm_movemask_epi8(c) != 0xffff) [[unlikely]]
                    return false;
                off += sizeof(__m128i);
            }
            [[fallthrough]];
        case Level::Words:
            while (pattern.size - off >= sizeof(uint32_t)) {
                uint32_t m = *reinterpret_cast<const uint32_t*>(pattern.mask.data() + off);
                uint32_t t = *reinterpret_cast<const uint32_t*>(haystack.data() + off);
                uint32_t a = m & t;
                uint32_t p = *reinterpret_cast<const uint32_t*>(pattern.bytes.data() + off);
                if (a != p) [[unlikely]]
                    return false;
                off += sizeof(uint32_t);
            }
            [[fallthrough]];
        case Level::Bytes:
            while (pattern.size - off >= sizeof(uint8_t)) {
                if ((pattern.mask[off] & haystack[off]) != pattern.bytes[off]) [[unlikely]]
                    return false;
                off++;
            }
            break;
        default:
            assert(0);
            __assume(0);
            break;
    }

    return true;
}

std::string NaivePatternMatcher::LevelToString(Level level)
{
    switch (level) {
        case Level::Bytes:
            return "bytes";
        case Level::Words:
            return "words+bytes";
        case Level::SSE2:
            return "SSE2+words+bytes";
        default:
            assert(0);
            __assume(0);
    }
}
