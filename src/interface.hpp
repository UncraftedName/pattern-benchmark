#pragma once

#include <cstdint>
#include <vector>
#include <string>
#include <string_view>
#include <span>
#include <optional>

struct Pattern {
    std::vector<uint8_t> bytes;
    std::vector<uint8_t> mask;
    size_t size = 0;

    /*
    * - pattern string: "AA ?? BB ?? ?? CC"
    * -> size = 6
    * -> bytes    = [0xAA, 0, 0xBB, 0, 0, 0xCC]
    * -> mask     = [0xFF, 0, 0XFF, 0, 0, 0xFF]
    */
    static std::optional<Pattern> FromString(std::string_view sv);
};

class PatternMatcher {
    Pattern pattern;

    PatternMatcher(Pattern pattern) : pattern{std::move(pattern)} {}

    // the name of this matcher
    virtual std::string Name() = 0;

    /*
    * When parsing many patterns, we may do a pass over the haystack to collect info that may
    * speed up the processing of future patterns. This should not use the pattern in any way.
    */
    virtual void PreProcessHaystack(std::span<const uint8_t> haystack) = 0;

    // do any other preparations for FindPattern
    virtual void PreProcessPattern() = 0;

    // searches for the pattern in the haystack, returning the found offset or nullopt if the pattern was not found
    virtual std::optional<size_t> FindPattern(std::span<const uint8_t> haystack) = 0;
};
