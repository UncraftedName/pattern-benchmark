cmake_minimum_required(VERSION 4.2)

include(FetchContent)

project(patterns_bench
	LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)

set(BENCH_OUTPUT_BIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bin/${BENCH_CONFIG_PRESET} $<CONFIG>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${BENCH_OUTPUT_BIN_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${BENCH_OUTPUT_BIN_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${BENCH_OUTPUT_BIN_DIR})

set(SRC_FILES
	"src/main.cpp"
	"src/pattern_parse.cpp"
	"src/naive_matcher.cpp"
	"src/searchers/long_anchors.cpp"
	"src/searchers/naive.cpp"
	"src/searchers/single_char_anchor.cpp"
)

add_executable(pattern_benchmark ${SRC_FILES})

target_include_directories(pattern_benchmark PRIVATE "src")

target_compile_options(pattern_benchmark PRIVATE /W4)

target_compile_definitions(pattern_benchmark PRIVATE $<$<CONFIG:Debug>:DEBUG>)

FetchContent_Declare(
	benchmark
	GIT_REPOSITORY https://github.com/google/benchmark
	GIT_TAG a6b4a9f00b36c19af9997d68a1cf6e0b5b3d032c  # v1.10.0
)

set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(benchmark)
  
target_link_libraries(pattern_benchmark PRIVATE benchmark::benchmark)
