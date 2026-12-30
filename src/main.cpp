#include "interface.hpp"

#include <iostream>
#include <chrono>
#include <array>
#include <assert.h>
#include <random>
#include <algorithm>

using duration_type = std::chrono::microseconds;

struct PerfResult {
    std::string searcherName;

    struct {
        duration_type preprocessHaystack;
        duration_type preprocessPattern;
        duration_type findPattern;
    } durations;
};

struct PatternPerfResults {
    std::string_view patternString;
    std::vector<PerfResult> perfs;
};

struct HaystackBuilder {
    std::vector<uint8_t> haystack;

    HaystackBuilder(size_t size, uint32_t seed) : haystack(size)
    {
        std::ranlux24 rng{seed};
        std::ranges::generate(haystack, [&]() { return static_cast<uint8_t>(rng()); });
    }

    void RemoveMatches(const Pattern& pattern)
    {
        assert(!!BasicPatternSearcher);

        // find a non-wildcard value
        auto anchorRange = std::ranges::find_last(pattern.mask, 0xff);
        assert(!anchorRange.empty());
        auto anchorIdx = std::distance(pattern.mask.begin(), anchorRange.begin());

        size_t off = 0;
        for (;;) {
            auto matchIdx = BasicPatternSearcher->FindPattern(pattern, std::span(haystack).subspan(off));
            if (!matchIdx)
                return;
            haystack[off + *matchIdx + anchorIdx]++;
            off += *matchIdx;
        }
    }

    void ForceMatchAt(const Pattern& pattern, size_t off)
    {
        for (size_t i = 0; i < pattern.bytes.size(); i++)
            if ((haystack[i + off] & pattern.mask[i]) != pattern.bytes[i])
                haystack[i + off] = pattern.bytes[i];
    }
};

int main()
{
    size_t haystackSize = 10000000;

    std::array<PatternPerfResults, 1> allPatternResults = {
        "56 8B F1 8B 86 ?? ?? ?? ?? 3B 44 24 08 8D",
    };

    for (auto& patternResults : allPatternResults) {

        std::cout << "Pattern: \"" << patternResults.patternString << "\"\n\n";

        auto parsedPattern = Pattern::FromString(patternResults.patternString);
        assert(parsedPattern.has_value());
        Pattern pattern = *parsedPattern;

        HaystackBuilder hb{haystackSize, 0};
        hb.RemoveMatches(pattern);
        size_t forcedMatchIdx = haystackSize - pattern.size * 3;
        hb.ForceMatchAt(pattern, forcedMatchIdx);

        std::vector<uint8_t> haystack = std::move(hb.haystack);

        for (PatternSearcher* searcher : PatternSearcher::registeredSearcher) {

            PerfResult perf{};
            perf.searcherName = searcher->Name();
            std::cout << "Running searcher: \"" << perf.searcherName << "\"\n";

            {
                auto pre = std::chrono::steady_clock::now();
                searcher->PreProcessHaystack(haystack);
                auto post = std::chrono::steady_clock::now();
                perf.durations.preprocessHaystack = std::chrono::duration_cast<duration_type>(post - pre);
            }

            {
                auto pre = std::chrono::steady_clock::now();
                searcher->PreProcessPattern(pattern);
                auto post = std::chrono::steady_clock::now();
                perf.durations.preprocessPattern = std::chrono::duration_cast<duration_type>(post - pre);
            }

            {
                auto pre = std::chrono::steady_clock::now();
                auto matchIdx = searcher->FindPattern(pattern, haystack);
                auto post = std::chrono::steady_clock::now();
                assert(matchIdx == forcedMatchIdx);
                perf.durations.findPattern = std::chrono::duration_cast<duration_type>(post - pre);
            }

            std::cout << "Pre-process haystack: " << perf.durations.preprocessHaystack << "\n";
            std::cout << "Pre-process pattern: " << perf.durations.preprocessPattern << "\n";
            std::cout << "Find pattern: " << perf.durations.findPattern << "\n";

            patternResults.perfs.push_back(std::move(perf));
        }
    }

    return 0;
}
