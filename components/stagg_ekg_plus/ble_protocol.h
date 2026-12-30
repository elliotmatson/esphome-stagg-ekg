#pragma once
// The EKG+'s Bluetooth protocol, as documented by
//   https://github.com/tlyakhov/fellow-stagg-ekg-plus
//   https://github.com/levi/stagg-ekg-plus-ha
// It carries the same messages as the kettle's serial connector, in a different wrapper:
//
//   EF DD <type> | <payload> <even sum> <odd sum>     sums over the payload only
//
// No ESPHome dependencies, so tests/ can run it on a PC.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace esphome::stagg_ekg_plus {

static constexpr uint16_t SERVICE_UUID = 0x1820;
static constexpr uint16_t CHARACTERISTIC_UUID = 0x2A80;

static constexpr uint8_t FRAME_COMMAND = 0x0A;
static constexpr uint8_t FRAME_HELLO = 0x0B;

struct Command {
  enum Type : uint8_t { NONE, HELLO, POWER, TARGET } type{NONE};
  uint8_t value{0};
};

inline bool checksum_ok(const uint8_t *data, size_t length, size_t from) {
  if (length < from + 3)
    return false;
  uint8_t even = 0, odd = 0;
  for (size_t i = from; i < length - 2; i++)
    ((i - from) & 1 ? odd : even) += data[i];
  return even == data[length - 2] && odd == data[length - 1];
}

// Clients send each command in one write. Anything that isn't exactly right is ignored.
inline Command parse_command(const uint8_t *data, size_t length) {
  if (length < 6 || data[0] != 0xEF || data[1] != 0xDD || !checksum_ok(data, length, 3))
    return {};
  if (data[2] == FRAME_HELLO && length == 20)
    return {Command::HELLO, 0};
  if (data[2] != FRAME_COMMAND || length != 8)
    return {};
  // EF DD 0A <sequence> <type> <value> <sequence + value> <type>
  if (data[4] == 0x00 && data[5] <= 1)
    return {Command::POWER, data[5]};
  if (data[4] == 0x01)
    return {Command::TARGET, data[5]};
  return {};
}

// The real kettle sends the header and the payload as two notifications, and at least one
// client depends on that.
inline std::vector<uint8_t> state_header(uint8_t type) { return {0xEF, 0xDD, type}; }
inline std::vector<uint8_t> state_payload(const uint8_t *payload, size_t length) {
  std::vector<uint8_t> out(payload, payload + length);
  uint8_t even = 0, odd = 0;
  for (size_t i = 0; i < length; i++)
    (i & 1 ? odd : even) += payload[i];
  out.push_back(even);
  out.push_back(odd);
  return out;
}

}  // namespace esphome::stagg_ekg_plus
