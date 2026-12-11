#include "record.h"

bool is_digit(char c) { return c >= '0' && c <= '9'; }

bool skip(std::string_view& text, char expected)
{
  if (text.empty() || text.front() != expected) return false;
  text.remove_prefix(1);
  return true;
}

bool read_number(std::string_view& text, std::uint64_t& out)
{
  if (text.empty() || !is_digit(text.front())) return false;
  std::uint64_t value = 0;
  while (!text.empty() && is_digit(text.front())) {
    value = value * 10 + static_cast<std::uint64_t>(text.front() - '0');
    text.remove_prefix(1);
  }
  out = value;
  return true;
}
