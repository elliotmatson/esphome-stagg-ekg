// The EKG+ message format, checked against what existing clients send and expect.
//   g++ -std=c++20 -Wall -Wextra -Werror -I components/stagg_ekg_plus tests/test_ble_protocol.cpp -o /tmp/t && /tmp/t
#include "ble_protocol.h"

#include <cstdio>

using namespace esphome::stagg_ekg_plus;
using Bytes = std::vector<uint8_t>;

static int failures = 0;
#define CHECK(condition) \
  do { \
    if (!(condition)) { \
      printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); \
      failures++; \
    } \
  } while (0)

static Command parse(const Bytes &b) { return parse_command(b.data(), b.size()); }

// The same arithmetic both reference clients use
static Bytes client_command(uint8_t sequence, uint8_t type, uint8_t value) {
  return {0xEF, 0xDD, 0x0A, sequence, type, value, (uint8_t) (sequence + value), type};
}

int main() {
  Bytes hello{0xEF, 0xDD, 0x0B, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36,
              0x37, 0x38, 0x39, 0x30, 0x31, 0x32, 0x33, 0x34, 0x9A, 0x6D};
  CHECK(parse(hello).type == Command::HELLO);
  for (int sequence = 0; sequence < 256; sequence++) {
    CHECK(parse(client_command(sequence, 0, 1)).type == Command::POWER);
    CHECK(parse(client_command(sequence, 0, 1)).value == 1);
    CHECK(parse(client_command(sequence, 0, 0)).value == 0);
    CHECK(parse(client_command(sequence, 1, 205)).type == Command::TARGET);
    CHECK(parse(client_command(sequence, 1, 205)).value == 205);
  }
  // Damaged, truncated, unknown or oversized messages do nothing
  for (size_t i = 0; i < 8; i++) {
    Bytes broken = client_command(7, 0, 1);
    broken[i] ^= 0x10;
    CHECK(parse(broken).type == Command::NONE);
  }
  Bytes command = client_command(7, 0, 1);
  for (size_t length = 0; length < command.size(); length++)
    CHECK(parse(Bytes(command.begin(), command.begin() + length)).type == Command::NONE);
  CHECK(parse(client_command(0, 5, 1)).type == Command::NONE);
  CHECK(parse(client_command(0, 0, 2)).type == Command::NONE);
  command.push_back(0);
  CHECK(parse(command).type == Command::NONE);

  uint8_t idle_stopwatch[] = {0xFF, 0xFF};  // clients describe this one as "usually 05 FF FF FF"
  CHECK((state_header(5) == Bytes{0xEF, 0xDD, 0x05}));
  CHECK((state_payload(idle_stopwatch, 2) == Bytes{0xFF, 0xFF, 0xFF, 0xFF}));
  uint8_t on[] = {1};
  CHECK((state_payload(on, 1) == Bytes{0x01, 0x01, 0x00}));

  printf(failures ? "FAIL\n" : "ok   EKG+ Bluetooth messages\n");
  return failures ? 1 : 0;
}
