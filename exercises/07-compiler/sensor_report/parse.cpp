#include "record.h"

namespace {

bool read_kind(std::string_view& text, kind& out)
{
  if (text.empty()) return false;
  switch (text.front()) {
    case 'E': out = kind::error; break;
    case 'H': out = kind::humidity; break;
    case 'P': out = kind::pressure; break;
    case 'T': out = kind::temperature; break;
    default: return false;
  }
  text.remove_prefix(1);
  return true;
}

}  // namespace

bool parse_line(std::string_view line, record& out)
{
  std::uint64_t number = 0;
  if (!read_number(line, out.timestamp)) return false;
  if (!skip(line, ',')) return false;
  if (!read_kind(line, out.what)) return false;
  if (!read_number(line, number)) return false;
  out.channel = static_cast<std::uint32_t>(number);
  if (!skip(line, ',')) return false;
  const bool negative = skip(line, '-');
  if (!read_number(line, number)) return false;
  out.value = negative ? -static_cast<std::int32_t>(number) : static_cast<std::int32_t>(number);
  return line.empty();
}
