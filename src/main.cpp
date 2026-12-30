#include "interface.hpp"

#include <iostream>
#include <chrono>
#include <array>
#include <assert.h>
#include <random>
#include <algorithm>

struct RandomHaystackBuilder {
    std::vector<uint8_t> haystack;

    RandomHaystackBuilder(size_t size, uint32_t seed) : haystack(size)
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

// each searcher will run against a particular haystack/pattern pair
struct TestScenarioSinglePattern {
    std::string patternString;
    std::string patternDesc;
    Pattern pattern;
    std::vector<uint8_t> haystack;
    std::string haystackDesc;
    size_t expectedMatchIndex;
};

struct ScenarioBuilder {
    static TestScenarioSinglePattern BuildScenarioRandomHaystack(std::string patternString, size_t haystackSize)
    {
        TestScenarioSinglePattern ret{
            .patternString = patternString,
            .pattern = Pattern::FromString(patternString).value(),
        };
        RandomHaystackBuilder hsb{haystackSize, 0};
        hsb.RemoveMatches(ret.pattern);
        ret.expectedMatchIndex = haystackSize - ret.pattern.size * 3;
        hsb.ForceMatchAt(ret.pattern, ret.expectedMatchIndex);
        ret.haystack = std::move(hsb.haystack);
        ret.haystackDesc = "Random";
        return ret;
    }
};

int main(int argc, char** argv)
{
    using duration_type = std::chrono::microseconds;
    using clock = std::chrono::high_resolution_clock;

    size_t haystackSize = 10000000;

    std::vector<TestScenarioSinglePattern> singlePatternScenarios;

    const char* randomHaystackPatterns[] = {
        "56 8B F1 8B 86 ?? ?? ?? ?? 3B 44 24 08 8D",
        "55 8B EC 53 8B 5D ?? 56 57 8B F9 39 9F ?? ?? ?? ?? 74 ?? 8B ?? ?? ?? ?? ?? 8D",
    };

    for (size_t i = 0; i < sizeof(randomHaystackPatterns) / sizeof(randomHaystackPatterns[0]); i++) {
        singlePatternScenarios.push_back(
            ScenarioBuilder::BuildScenarioRandomHaystack(randomHaystackPatterns[i], haystackSize));
    }

    for (auto& scenario : singlePatternScenarios) {

        std::cout << "Pattern: \"" << scenario.patternString << "\"\n\n";

        for (PatternSearcher* searcher : PatternSearcher::registeredSearcher) {

            std::cout << "Running searcher: \"" << searcher->Name() << "\"\n";

            {
                auto pre = clock::now();
                searcher->PreProcessHaystack(scenario.haystack);
                auto post = clock::now();
                std::cout << "Pre-process haystack: " << std::chrono::duration_cast<duration_type>(post - pre) << "\n";
            }

            {
                auto pre = clock::now();
                searcher->PreProcessPattern(scenario.pattern);
                auto post = clock::now();
                std::cout << "Pre-process pattern: " << std::chrono::duration_cast<duration_type>(post - pre) << "\n";
            }

            {
                auto pre = clock::now();
                auto matchIdx = searcher->FindPattern(scenario.pattern, scenario.haystack);
                auto post = clock::now();
                assert(matchIdx == scenario.expectedMatchIndex);
                std::cout << "Find pattern: " << std::chrono::duration_cast<duration_type>(post - pre) << "\n";
            }
        }

        std::cout << "\n";
    }

    return 0;
}
