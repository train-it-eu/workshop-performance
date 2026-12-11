// What forced inlining costs: one field parser called from 240 places.
// Compiled three times (see CMakeLists.txt); compare the code size with
//   size inline_size_*.o        (the text column)

#include <cstdint>
#include <string_view>

INLINING std::uint64_t parse_field(std::string_view& text)
{
  std::uint64_t value = 0;
  bool negative = false;
  while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
  if (!text.empty() && text.front() == '-') {
    negative = true;
    text.remove_prefix(1);
  }
  while (!text.empty() && text.front() >= '0' && text.front() <= '9') {
    value = value * 10 + static_cast<std::uint64_t>(text.front() - '0');
    text.remove_prefix(1);
  }
  if (!text.empty() && text.front() == ',') text.remove_prefix(1);
  return negative ? -value : value;
}

// A decoder for one message type: six fields, each with its own weight.
#define MESSAGE_DECODER(k)                                      \
  std::uint64_t decode_message_##k(std::string_view text)       \
  {                                                             \
    std::uint64_t sum = 0;                                      \
    sum += parse_field(text) * (k + 1u);                        \
    sum += parse_field(text) * (k + 2u);                        \
    sum += parse_field(text) * (k + 3u);                        \
    sum += parse_field(text) * (k + 4u);                        \
    sum += parse_field(text) * (k + 5u);                        \
    sum += parse_field(text) * (k + 6u);                        \
    return sum;                                                 \
  }

MESSAGE_DECODER(0)
MESSAGE_DECODER(1)
MESSAGE_DECODER(2)
MESSAGE_DECODER(3)
MESSAGE_DECODER(4)
MESSAGE_DECODER(5)
MESSAGE_DECODER(6)
MESSAGE_DECODER(7)
MESSAGE_DECODER(8)
MESSAGE_DECODER(9)
MESSAGE_DECODER(10)
MESSAGE_DECODER(11)
MESSAGE_DECODER(12)
MESSAGE_DECODER(13)
MESSAGE_DECODER(14)
MESSAGE_DECODER(15)
MESSAGE_DECODER(16)
MESSAGE_DECODER(17)
MESSAGE_DECODER(18)
MESSAGE_DECODER(19)
MESSAGE_DECODER(20)
MESSAGE_DECODER(21)
MESSAGE_DECODER(22)
MESSAGE_DECODER(23)
MESSAGE_DECODER(24)
MESSAGE_DECODER(25)
MESSAGE_DECODER(26)
MESSAGE_DECODER(27)
MESSAGE_DECODER(28)
MESSAGE_DECODER(29)
MESSAGE_DECODER(30)
MESSAGE_DECODER(31)
MESSAGE_DECODER(32)
MESSAGE_DECODER(33)
MESSAGE_DECODER(34)
MESSAGE_DECODER(35)
MESSAGE_DECODER(36)
MESSAGE_DECODER(37)
MESSAGE_DECODER(38)
MESSAGE_DECODER(39)
