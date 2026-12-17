#pragma once
namespace language_cache {
enum class Result : unsigned char { Ok, Unchanged, InvalidSource };
struct Installed {
  unsigned long long generation = 0;
};
}  // namespace language_cache
