#include "interface.hpp"

#include <format>

// a naive searcher does a naive Matches check for each byte until the pattern is found
class NaiveSearcher : public PatternSearcher {

    using Lvl = NaivePatternMatcher::Level;

    Lvl level;

public:
    NaiveSearcher(Lvl level) : PatternSearcher{}, level{level} {}

    virtual std::string Name() override
    {
        return std::format("Naive with '{}' matcher", NaivePatternMatcher::LevelToString(level));
    }

    virtual std::optional<size_t> FindPattern(const Pattern& pattern, std::span<const uint8_t> haystack) override
    {
        auto lvl = level;
        for (size_t off = 0; off < haystack.size() - pattern.size + 1; off++)
            if (NaivePatternMatcher::Matches(pattern, haystack.subspan(off), lvl))
                return off;
        return std::nullopt;
    }
};

static NaiveSearcher g_naive_1{NaivePatternMatcher::Level::Bytes};
static NaiveSearcher g_naive_2{NaivePatternMatcher::Level::Words};
static NaiveSearcher g_naive_3{NaivePatternMatcher::Level::SSE2};

PatternSearcher* BasicPatternSearcher = &g_naive_1;
