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

/*
* A base class for all pattern searchers. For each subclass, create a single instance of it. That
* instance will each function called in it in order.
*/
class PatternSearcher {

protected:
    PatternSearcher()
    {
        registeredSearchers.push_back(this);
    }

public:
    inline static std::vector<PatternSearcher*> registeredSearchers;

    // the name of this searcher
    virtual std::string Name() = 0;

    /*
    * When parsing many patterns, we may do a pass over the haystack to collect info that may
    * speed up the processing of future patterns. This should not use the pattern in any way.
    */
    virtual void PreProcessHaystack([[maybe_unused]] std::span<const uint8_t> haystack) {};

    // do any other preparations for FindPattern
    virtual void PreProcessPattern([[maybe_unused]] const Pattern& pattern) {};

    // searches for the pattern in the haystack, returning the found offset or nullopt if the pattern was not found
    virtual std::optional<size_t> FindPattern(const Pattern& pattern, std::span<const uint8_t> haystack) = 0;

    // resets the state of this searcher to before PreProcessHaystack was called
    virtual void Reset() {}

    virtual ~PatternSearcher() {}
};

// any searcher (e.g. a naive one) that doesn't rely on pre-processing, we need this to build a random haystack
extern PatternSearcher* BasicPatternSearcher;

// tests for a match at a specific location with no other state
struct NaivePatternMatcher {

    // process 16 byte chunks if SSE2 is enabled, then use ints for 4 byte chunks if level is Words, then process individual bytes
    enum class Level {
        Bytes,
        Words,
        SSE2,
    };

    static bool Matches(const Pattern& pattern, std::span<const uint8_t> haystack, Level level);

    static std::string LevelToString(Level level);
};
