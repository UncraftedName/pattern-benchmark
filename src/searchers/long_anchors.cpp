#include "interface.hpp"

#include <format>
#include <functional>
#include <algorithm>
#include <memory>
#include <assert.h>
#include <array>

// finds the longest anchor during pre-processing
class LongestAnchorSearcher : public PatternSearcher {

protected:
    size_t longestAnchorStart = 0;
    size_t longestAnchorLen = 0;

public:
    using PatternSearcher::PatternSearcher;

    virtual void Reset() override
    {
        longestAnchorStart = 0;
        longestAnchorLen = 0;
    }

    virtual void PreProcessPattern(const Pattern& pattern) override
    {
        size_t curAnchorStart = 0;
        bool inAnchor = false;
        for (size_t i = 0; i < pattern.size + 1; i++) {
            if (i < pattern.size && pattern.mask[i] == 0xff) {
                if (!inAnchor) {
                    curAnchorStart = i;
                    inAnchor = true;
                }
            } else if (inAnchor) {
                size_t curAnchorLen = i - curAnchorStart;
                if (curAnchorLen > longestAnchorLen) {
                    longestAnchorStart = curAnchorStart;
                    longestAnchorLen = curAnchorLen;
                }
                inAnchor = false;
            }
        }

        assert(longestAnchorLen > 0);
    }
};

// another base class which allows a template for a searching alg (.e.g. std::boyer_moore_horspool_searcher)
template <template <typename...> class SEARCH_ALG>
class StdLibLongestAnchorSearcher : public LongestAnchorSearcher {
protected:
    using StdLibLongestSearcherType = StdLibLongestAnchorSearcher<SEARCH_ALG>;
    using Lvl = NaivePatternMatcher::Level;

    Lvl level;

    // we love C++ around here
    using searcher_type = SEARCH_ALG<decltype(Pattern::bytes)::const_iterator>;
    std::unique_ptr<searcher_type> searcher;

public:
    StdLibLongestAnchorSearcher(Lvl level) : LongestAnchorSearcher{}, level{level} {}

    virtual void Reset() override
    {
        searcher.reset();
        LongestAnchorSearcher::Reset();
    }

    virtual void PreProcessPattern(const Pattern& pattern) override
    {
        searcher = std::make_unique<searcher_type>(pattern.bytes.begin() + longestAnchorStart,
                                                   pattern.bytes.begin() + longestAnchorStart + longestAnchorLen);
    }

    virtual std::optional<size_t> FindPattern(const Pattern& pattern, std::span<const uint8_t> origHaystack) override
    {
        Lvl matcherLevel = level;

        // subspan of the haystack that we can search the anchor for
        auto hs = std::span{
            origHaystack.begin() + longestAnchorStart,
            origHaystack.end() - pattern.size + longestAnchorStart + 1,
        };

        for (;;) {
            auto it = std::search(hs.begin(), hs.end(), *searcher);
            if (it == hs.end()) [[unlikely]]
                return std::nullopt;
            size_t candidateOff = std::distance(origHaystack.data(), std::to_address(it)) - longestAnchorStart;
            if (NaivePatternMatcher::Matches(pattern, origHaystack.subspan(candidateOff), matcherLevel)) [[unlikely]]
                return candidateOff;
            hs = hs.subspan(std::distance(hs.begin(), it) + 1);
        }
    }
};

class DefaultSearchLongestAnchorSearcher : public StdLibLongestAnchorSearcher<std::default_searcher> {
public:
    using StdLibLongestSearcherType::StdLibLongestSearcherType;

    virtual std::string Name() override
    {
        return std::format("std::default_searcher (longest anchor) with '{}' matcher",
                           NaivePatternMatcher::LevelToString(level));
    }
};

static DefaultSearchLongestAnchorSearcher g_defaultLongestAnchorSearcher{NaivePatternMatcher::Level::Bytes};

class BmsLongestAnchorSearcher : public StdLibLongestAnchorSearcher<std::boyer_moore_searcher> {
public:
    using StdLibLongestSearcherType::StdLibLongestSearcherType;

    virtual std::string Name() override
    {
        return std::format("std::boyer_moore_searcher (longest anchor) with '{}' matcher",
                           NaivePatternMatcher::LevelToString(level));
    }
};

static BmsLongestAnchorSearcher g_BmsLongestAnchorSearcher{NaivePatternMatcher::Level::Bytes};

class BmhsLongestAnchorSearcher : public StdLibLongestAnchorSearcher<std::boyer_moore_horspool_searcher> {
public:
    using StdLibLongestSearcherType::StdLibLongestSearcherType;

    virtual std::string Name() override
    {
        return std::format("std::boyer_moore_horspool_searcher (longest anchor) with '{}' matcher",
                           NaivePatternMatcher::LevelToString(level));
    }
};

static BmhsLongestAnchorSearcher g_BmhsLongestAnchorSearcher{NaivePatternMatcher::Level::Bytes};

// hand-written implementation of Boyer Moore Horspool on the longest anchor
class BhmsLongestAnchorCustom : public LongestAnchorSearcher {
protected:
    using Lvl = NaivePatternMatcher::Level;

    Lvl level;
    std::array<size_t, 256> skipTable{};

public:
    BhmsLongestAnchorCustom(Lvl level) : LongestAnchorSearcher{}, level{level} {}

    virtual std::string Name() override
    {
        return std::format("Boyer Moore Horspool (longest anchor) written by hand with '{}' matcher",
                           NaivePatternMatcher::LevelToString(level));
    }

    virtual void Reset() override
    {
        std::ranges::fill(skipTable, 0);
        LongestAnchorSearcher::Reset();
    }

    virtual void PreProcessPattern(const Pattern& pattern) override
    {
        LongestAnchorSearcher::PreProcessPattern(pattern);

        // the skip table tells us how many bytes we can skip after we see that a candidate doesn't match our pattern
        std::ranges::fill(skipTable, longestAnchorLen);
        for (size_t i = 0; i < longestAnchorLen - 1; i++)
            skipTable[pattern.bytes[longestAnchorStart + i]] = longestAnchorLen - i - 1;
    }

    virtual std::optional<size_t> FindPattern(const Pattern& pattern, std::span<const uint8_t> haystack) override
    {
        Lvl matchLevel = level;

        size_t lastAnchorIdx = longestAnchorStart + longestAnchorLen - 1;
        size_t off = lastAnchorIdx;
        size_t offEnd = haystack.size() - pattern.size - lastAnchorIdx + 1;

        while (off < offEnd) {

            bool anchorMatches = true;
            for (size_t i = 0; i < longestAnchorLen && anchorMatches; i++)
                if (haystack[off - i] != pattern.bytes[lastAnchorIdx - i]) [[likely]]
                    anchorMatches = false;

            if (anchorMatches) [[unlikely]] {
                if (NaivePatternMatcher::Matches(pattern, haystack.subspan(off - lastAnchorIdx), matchLevel))
                    [[unlikely]] {
                    return off - lastAnchorIdx;
                }
            }

            off += skipTable[haystack[off]];
        }
        return std::nullopt;
    }
};

static BhmsLongestAnchorCustom g_BmhsLongestAnchorCustomSearcher{NaivePatternMatcher::Level::Bytes};

class StringViewLongestAnchorSearcher : public LongestAnchorSearcher {
protected:
    NaivePatternMatcher::Level level;

public:
    StringViewLongestAnchorSearcher(NaivePatternMatcher::Level level) : LongestAnchorSearcher{}, level{level} {}

    virtual std::string Name() override
    {
        return std::format("Longest anchor (std::string_view::find) with '{}' matcher",
                           NaivePatternMatcher::LevelToString(level));
    }

    virtual std::optional<size_t> FindPattern(const Pattern& pattern, std::span<const uint8_t> origHaystack) override
    {
        NaivePatternMatcher::Level matchLevel = level;

        std::string_view needle{(const char*)pattern.bytes.data() + longestAnchorStart, longestAnchorLen};

        std::string_view haystackSv{
            (const char*)origHaystack.data() + longestAnchorStart,
            (const char*)origHaystack.data() + origHaystack.size() - pattern.size - longestAnchorStart + 1,
        };

        size_t off = 0;
        for (;;) {
            size_t f = haystackSv.find(needle, off);
            if (f == std::string_view::npos) [[unlikely]]
                return std::nullopt;
            size_t candOff = f - off - longestAnchorStart;
            if (NaivePatternMatcher::Matches(pattern, origHaystack.subspan(candOff), matchLevel)) [[unlikely]]
                return candOff;
            off = candOff + longestAnchorStart + 1;
        }
    }
};

StringViewLongestAnchorSearcher g_stringViewLongestAnchorSearcher{NaivePatternMatcher::Level::Bytes};
