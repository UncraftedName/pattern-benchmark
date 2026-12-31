#include "interface.hpp"

#include <benchmark/benchmark.h>

#include <iostream>
#include <chrono>
#include <array>
#include <assert.h>
#include <random>
#include <algorithm>
#include <format>
#include <unordered_map>
#include <functional>
#include <print>

static void FlushCache(size_t n = 1024 * 1024 * 128)
{

#ifndef DEBUG
    std::vector<uint8_t> v(n);
    for (size_t i = 0; i < v.size(); i++)
        v[i]++;
#else
    std::ignore = n;
#endif
}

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
    std::string name;
    std::string patternString;
    Pattern pattern;
    std::vector<uint8_t> haystack;
    size_t expectedMatchIndex;
};

struct ScenarioBuilder {
    static TestScenarioSinglePattern RandomHaystackSinglePattern(std::string patternString,
                                                                 std::string scenarioName,
                                                                 size_t haystackSize)
    {
        TestScenarioSinglePattern ret{
            .name = std::move(scenarioName),
            .patternString = patternString,
            .pattern = Pattern::FromString(patternString).value(),
        };
        RandomHaystackBuilder hsb{haystackSize, 0};
        hsb.RemoveMatches(ret.pattern);
        ret.expectedMatchIndex = haystackSize - ret.pattern.size * 3;
        hsb.ForceMatchAt(ret.pattern, ret.expectedMatchIndex);
        ret.haystack = std::move(hsb.haystack);
        return ret;
    }
};

class BenchMarkFns {

    static void PreProcessHaystack(benchmark::State& state,
                                   PatternSearcher* searcher,
                                   const TestScenarioSinglePattern* scenario)
    {
        for (auto _ : state) {
            state.PauseTiming();
            searcher->Reset();
            FlushCache();
            state.ResumeTiming();

            searcher->PreProcessHaystack(scenario->haystack);
        }
    }

    static void PreProcessPattern(benchmark::State& state,
                                  PatternSearcher* searcher,
                                  const TestScenarioSinglePattern* scenario)
    {
        for (auto _ : state) {
            state.PauseTiming();
            searcher->Reset();
            searcher->PreProcessHaystack(scenario->haystack);
            FlushCache();
            state.ResumeTiming();

            searcher->PreProcessPattern(scenario->pattern);
        }
    }

    static void FindPattern(benchmark::State& state,
                            PatternSearcher* searcher,
                            const TestScenarioSinglePattern* scenario)
    {
        for (auto _ : state) {
            state.PauseTiming();
            searcher->Reset();
            searcher->PreProcessHaystack(scenario->haystack);
            searcher->PreProcessPattern(scenario->pattern);
            FlushCache();
            state.ResumeTiming();

            auto matchIdx = searcher->FindPattern(scenario->pattern, scenario->haystack);
            benchmark::DoNotOptimize(matchIdx);
            assert(matchIdx == scenario->expectedMatchIndex);
        }
        state.SetBytesProcessed(state.iterations() * scenario->expectedMatchIndex);
    }

public:
    enum class Op {
        PreProcessHaystack,
        PreProcessPattern,
        FindPattern,
    };

    static std::string OpToString(Op op)
    {
        switch (op) {
            case Op::PreProcessHaystack:
                return "PreProcessHaystack";
            case Op::PreProcessPattern:
                return "PreProcessPattern";
            case Op::FindPattern:
                return "FindPattern";
            default:
                assert(0);
                __assume(0);
        }
    }

    using Fn = std::function<void(benchmark::State&, PatternSearcher*, const TestScenarioSinglePattern*)>;

    static Fn OpToFn(Op op)
    {
        switch (op) {
            case Op::PreProcessHaystack:
                return PreProcessHaystack;
            case Op::PreProcessPattern:
                return PreProcessPattern;
            case Op::FindPattern:
                return FindPattern;
            default:
                assert(0);
                __assume(0);
        }
    }
};

class PtrnReporter : public benchmark::BenchmarkReporter {

    struct BenchmarkResult {
        const TestScenarioSinglePattern* scenario = nullptr;
        std::string searcherName;
        BenchMarkFns::Op op;

        std::optional<double> mean;
        std::optional<double> stddev;
        std::optional<std::string> skipMsg;
    };

    std::vector<BenchmarkResult> results;
    std::unordered_map<std::string, size_t> nameToResultIdx;

public:
    void RegisterSinglePatternScenarios(const std::vector<TestScenarioSinglePattern>& scenarios)
    {
        for (auto& scenario : scenarios) {
            for (PatternSearcher* searcher : PatternSearcher::registeredSearchers) {

                auto regAndMakeLookup = [&](BenchMarkFns::Op op) {
                    std::string fullName = std::format("scenario: \"{}\" / pattern: \"{}\" / searcher: \"{}\" / {}",
                                                       scenario.name,
                                                       scenario.patternString,
                                                       searcher->Name(),
                                                       BenchMarkFns::OpToString(op));

                    benchmark::RegisterBenchmark(fullName, BenchMarkFns::OpToFn(op), searcher, &scenario)
                        ->Unit(benchmark::kMicrosecond)
                        ->Iterations(3)
                        ->Repetitions(10);

                    nameToResultIdx.emplace(fullName, results.size());
                    results.emplace_back(&scenario, searcher->Name(), op);
                };

                regAndMakeLookup(BenchMarkFns::Op::PreProcessHaystack);
                regAndMakeLookup(BenchMarkFns::Op::PreProcessPattern);
                regAndMakeLookup(BenchMarkFns::Op::FindPattern);
            }
        }
    }

    bool ReportContext(const Context&) override
    {
        return true;
    }

    void ReportRuns(const std::vector<Run>& reports) override
    {
        bool reportedFinish = false;

        for (const Run& run : reports) {
            // only collect aggregate results
            if (run.run_type != Run::RT_Aggregate)
                continue;

            size_t resultIdx = nameToResultIdx.at(run.run_name.function_name);
            BenchmarkResult& result = results[resultIdx];

            if (run.skipped) {
                result.skipMsg = run.skip_message;
                continue;
            }

            if (run.aggregate_name == "mean")
                result.mean = run.GetAdjustedRealTime();
            else if (run.aggregate_name == "stddev")
                result.stddev = run.GetAdjustedRealTime();

            if (!reportedFinish) {
                std::println("Ran \"{}\" with searcher \"{}\" for scenario \"{}\" {} times",
                             BenchMarkFns::OpToString(result.op),
                             result.searcherName,
                             result.scenario->name,
                             run.iterations);
                reportedFinish = true;
            }
        }
    }

    void Finalize() override
    {
        std::println("Done!");

        BenchmarkResult prevResult;

        for (auto& result : results) {
            if (result.scenario != prevResult.scenario) {
                std::println();
                std::println("{:=>100}", '=');
                std::println("Scenario: \"{}\"", result.scenario->name);
                std::println("Haystack size: {} bytes", result.scenario->haystack.size());
                std::println("Pattern size: {} bytes", result.scenario->pattern.size);
                std::println("Pattern: \"{}\"", result.scenario->patternString);
                std::println("{:=>100}", '=');
            }

            if (result.searcherName != prevResult.searcherName) {
                std::println();
                std::println("Search method: {}", result.searcherName);
            }

            if (result.op != prevResult.op) {
                std::println("  {:25s} mean {:10.2f}us, stddev {:8.2f}us",
                             BenchMarkFns::OpToString(result.op),
                             result.mean.value_or(-1),
                             result.stddev.value_or(-1));
            }

            prevResult = result;
        }

        std::println("");
    }
};

int main(int argc, char** argv)
{
#ifdef DEBUG
    size_t randomHaystackSize = 10000;
#else
    size_t randomHaystackSize = 10000000;
#endif

    std::vector<TestScenarioSinglePattern> singlePatternScenarios;

    singlePatternScenarios.push_back(
        ScenarioBuilder::RandomHaystackSinglePattern("56 8B F1 8B 86 ?? ?? ?? ?? 3B 44 24 08 8D",
                                                     "Random haystack, medium sized pattern",
                                                     randomHaystackSize));

    singlePatternScenarios.push_back(ScenarioBuilder::RandomHaystackSinglePattern(
        "55 8B EC 53 8B 5D ?? 56 57 8B F9 39 9F ?? ?? ?? ?? 74 ?? 8B ?? ?? ?? ?? ?? 8D",
        "Random haystack, long pattern",
        randomHaystackSize));

    PtrnReporter reporter;
    reporter.RegisterSinglePatternScenarios(singlePatternScenarios);

    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv))
        return 1;
    benchmark::RunSpecifiedBenchmarks(&reporter);
    benchmark::Shutdown();

    return 0;
}
