cmake_minimum_required(VERSION 4.2)

project(patterns_bench
	LANGUAGES CXX
)

enable_testing()

set(CMAKE_CXX_STANDARD 23)

set(BENCH_OUTPUT_BIN_DIR "${CMAKE_CURRENT_SOURCE_DIR}/bin/${BENCH_CONFIG_PRESET} $<CONFIG>")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${BENCH_OUTPUT_BIN_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${BENCH_OUTPUT_BIN_DIR})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${BENCH_OUTPUT_BIN_DIR})

set(SRC_FILES
	"src/main.cpp"
	"src/pattern_parse.cpp"
	"src/naive_matcher.cpp"
	"src/naive_searcher.cpp"
)

add_executable(benchmark ${SRC_FILES})
