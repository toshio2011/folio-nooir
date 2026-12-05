#pragma once

#include <cstdio>

#define LOG_INF(...) ((void)0)
#define LOG_ERR(...) do { std::fprintf(stderr, __VA_ARGS__); std::fprintf(stderr, "\n"); } while (0)
