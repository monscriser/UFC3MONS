#pragma once

#include <string>
#include <string_view>

namespace ufc {

inline std::string ReplacePrimaryBinding(std::string_view binding, std::string_view primary) {
  std::string result(primary);
  auto comma = binding.find(',');
  while (comma != std::string_view::npos) {
    binding.remove_prefix(comma + 1);
    comma = binding.find(',');
    auto alternative = binding.substr(0, comma);
    const auto first = alternative.find_first_not_of(" \t");
    if (first == std::string_view::npos) continue;
    alternative = alternative.substr(first, alternative.find_last_not_of(" \t") - first + 1);
    if (alternative == primary) continue;
    result += ',';
    result += alternative;
  }
  return result;
}

}  // namespace ufc
