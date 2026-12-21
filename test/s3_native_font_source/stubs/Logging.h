#pragma once

#include <cstdarg>
#include <cstdio>
#include <cstring>

inline void s3NativeFontTestLogError(const char* tag, const char* format, ...) {
  if (!tag || std::strcmp(tag, "NATFONT") != 0) return;
  std::fprintf(stderr, "[%s] ", tag);
  va_list args;
  va_start(args, format);
  std::vfprintf(stderr, format, args);
  va_end(args);
  std::fputc('\n', stderr);
}

#define LOG_ERR(tag, ...)                                 \
  do {                                                    \
    s3NativeFontTestLogError(tag, __VA_ARGS__);           \
  } while (0)
#define LOG_INF(tag, format, ...) \
  do {                            \
    (void)(tag);                  \
  } while (0)
