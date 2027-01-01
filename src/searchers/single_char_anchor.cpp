#include "interface.hpp"

#include <assert.h>
#include <format>

// this matcher finds a non-wildcard byte and repeatedly runs std::memchr on it, then runs a naive match
class SingleCharAnchorMatcherMemChr : public PatternSearcher {

protected:
    NaivePatternMatcher::Level naiveMatchLevel;
    size_t anchorIdx = 0;

public:
    SingleCharAnchorMatcherMemChr(NaivePatternMatcher::Level naiveMatchLevel)
        : PatternSearcher{}, naiveMatchLevel{naiveMatchLevel}
    {}

    virtual std::string Name() override
    {
        return std::format("Single char anchor (std::memchr) with '{}' matcher ",
                           NaivePatternMatcher::LevelToString(naiveMatchLevel));
    }

    virtual void PreProcessPattern(const Pattern& pattern) override
    {
        auto it = std::ranges::find(pattern.mask, 0xff);
        assert(it != pattern.mask.end());
        anchorIdx = std::distance(pattern.mask.begin(), it);
    }

    virtual std::optional<size_t> FindPattern(const Pattern& pattern, std::span<const uint8_t> origHaystack) override
    {
        assert(pattern.mask[anchorIdx] == 0xff);

        NaivePatternMatcher::Level matchLvl = naiveMatchLevel;
        uint8_t anchorVal = pattern.bytes[anchorIdx];

        // new haystack span that we'll shrink as we iterate
        auto hs = std::span{
            origHaystack.begin() + anchorIdx,
            origHaystack.end() - pattern.size + anchorIdx + 1,
        };

        for (;;) {
            const uint8_t* candidate = static_cast<const uint8_t*>(std::memchr(hs.data(), anchorVal, hs.size()));
            if (!candidate) [[unlikely]]
                return std::nullopt;
            size_t curOff = std::distance(origHaystack.data(), candidate) - anchorIdx;
            if (NaivePatternMatcher::Matches(pattern, origHaystack.subspan(curOff), matchLvl)) [[unlikely]]
                return curOff;
            hs = origHaystack.subspan(curOff + anchorIdx + 1);
        }
    }
};

static SingleCharAnchorMatcherMemChr g_singleCharAnchorMemchr{NaivePatternMatcher::Level::Bytes};

// same as above, but uses a naive implementation instead of std::memchr
class SingleCharAnchorMatcherNaive : public SingleCharAnchorMatcherMemChr {
    using SingleCharAnchorMatcherMemChr::SingleCharAnchorMatcherMemChr;

public:
    virtual std::string Name() override
    {
        return std::format("Single char anchor (naive) with '{}' matcher ",
                           NaivePatternMatcher::LevelToString(naiveMatchLevel));
    }

    virtual std::optional<size_t> FindPattern(const Pattern& pattern, std::span<const uint8_t> haystack) override
    {
        assert(pattern.mask[anchorIdx] == 0xff);

        NaivePatternMatcher::Level matchLvl = naiveMatchLevel;
        uint8_t anchorVal = pattern.bytes[anchorIdx];

        size_t offEnd = haystack.size() - pattern.size + 1;
        for (size_t anchorOff = anchorIdx; anchorOff < offEnd; anchorOff++) {
            while (anchorOff < offEnd && haystack[anchorOff] != anchorVal)
                anchorOff++;
            if (anchorOff >= offEnd) [[unlikely]]
                return std::nullopt;
            if (NaivePatternMatcher::Matches(pattern, haystack.subspan(anchorOff - anchorIdx), matchLvl)) [[unlikely]]
                return anchorOff - anchorIdx;
        }
        return std::nullopt;
    }
};

static SingleCharAnchorMatcherNaive g_singleCharAnchorNaive{NaivePatternMatcher::Level::Bytes};
