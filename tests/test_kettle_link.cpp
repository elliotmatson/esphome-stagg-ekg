// Runs the kettle logic against a simulated kettle. No hardware or ESPHome needed:
//   g++ -std=c++20 -Wall -Wextra -Werror -I components/stagg_ekg tests/test_kettle_link.cpp -o /tmp/t && /tmp/t
#include "kettle_link.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

using namespace esphome::stagg_ekg;
using Event = KettleLink::Event;

static int failures = 0;
#define CHECK(condition) \
  do { \
    if (!(condition)) { \
      printf("  FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); \
      failures++; \
    } \
  } while (0)

// Behaves like the real base did on the bench: silent until woken, reports once a second,
// forgets its target without power, and reads temperatures in the unit of its C/F switch.
struct FakeKettle {
  bool awake = false, on = false, hold = true, on_base = true, fahrenheit = true;
  bool deaf = false;       // ignores commands
  bool ignore_off = false;
  int countdown = 0;
  int target = 212;        // in the switch's unit
  float water = 70;        // F
  float f_per_second = 1.0f;
  bool stays_asleep = false;
  int commands = 0, off_commands = 0;
  uint32_t last_report = 0;
  Parser parser;

  void power_cycle() {
    awake = on = false;
    target = fahrenheit ? 212 : 100;
  }
  void hear(const Frame &frame) {
    if (frame == wake_frame() && !stays_asleep)
      awake = true;
    if (!awake || frame.size() < 5)
      return;
    Frame check(frame.begin(), frame.end() - 2);
    add_checksum(check);
    if (check != frame)
      return;
    if (frame[1] > 1)
      return;
    commands++;
    if (frame[1] == 0 && frame[2] == 0)
      off_commands++;
    if (deaf || (ignore_off && frame[1] == 0 && frame[2] == 0))
      return;
    if (frame[1] == 0)
      on = frame[2] == 1;
    if (frame[1] == 1)
      target = std::max(fahrenheit ? 104 : 40, std::min(fahrenheit ? 212 : 100, (int) frame[2]));
  }
  int shown(float f) const { return fahrenheit ? (int) f : (int) ((f - 32) / 1.8f); }
  Frame report() {
    Frame out;
    auto add = [&](Frame f) { out.insert(out.end(), f.begin(), f.end()); };
    if (!awake)
      return build_frame(MSG_ASLEEP, {0});
    uint8_t unit = fahrenheit;
    add(build_frame(MSG_POWER, {(uint8_t) on}));
    add(build_frame(MSG_HOLD, {(uint8_t) hold}));
    add(build_frame(MSG_TARGET, {(uint8_t) target, unit}));
    add(build_frame(MSG_WATER, {(uint8_t) shown(water), unit}));
    add(build_frame(MSG_HOLD_COUNTDOWN, {(uint8_t) (countdown & 0xFF), (uint8_t) (countdown >> 8)}));
    add(build_frame(MSG_STOPWATCH, {0xFF, 0xFF}));
    add(build_frame(MSG_TARGET_REACHED, {0}));
    add(build_frame(MSG_UNKNOWN_07, {0}));
    add(build_frame(MSG_ON_BASE, {(uint8_t) on_base}));
    return out;
  }
};

struct Bench {
  KettleLink link;
  FakeKettle kettle;
  uint32_t now = 1000;
  bool plugged_in = true;
  std::vector<Event> events;

  Bench() {
    link.on_send = [this](const Frame &f) {
      if (plugged_in)
        kettle.hear(f);
    };
    link.on_event = [this](Event e) { events.push_back(e); };
  }
  void run(float seconds) {
    uint32_t end = now + (uint32_t) (seconds * 1000);
    while (now < end) {
      now += 10;
      if (plugged_in && now - kettle.last_report >= (kettle.awake ? 1000u : 3000u)) {
        if (kettle.awake && kettle.on && kettle.on_base)
          kettle.water += kettle.f_per_second * (now - kettle.last_report) / 1000.0f;
        kettle.last_report = now;
        for (uint8_t b : kettle.report())
          link.receive(b, now);
      }
      link.tick(now);
    }
  }
  int count(Event e) const {
    int n = 0;
    for (auto x : events)
      n += x == e;
    return n;
  }
};

static void test_frames() {
  CHECK((power_frame(true) == Frame{0xEF, 0x00, 0x01, 0xF0, 0x00}));   // captured, turned the kettle on
  CHECK((power_frame(false) == Frame{0xEF, 0x00, 0x00, 0xEF, 0x00}));  // captured, turned it off
  CHECK((target_frame(198, true) == Frame{0xEF, 0x01, 0xC6, 0x01, 0xB5, 0x02}));
  CHECK((build_frame(MSG_ASLEEP, {0}) == Frame{0xEF, 0x0A, 0x00, 0xEF, 0x0A}));  // captured heartbeat
  CHECK((wake_frame() == Frame{0xEF, 0x09, 0x0A, 0xF9, 0x09}));  // found on the bench, wakes the link
}

static void test_parser() {
  Parser parser;
  Message m;
  // Starts mid-message, has junk in between, and arrives one byte at a time
  Frame stream{0x01, 0xB5, 0x02, 0xEF};
  for (auto f : {build_frame(MSG_TARGET, {0xC6, 0x01}), Frame{0x00, 0x99}, build_frame(MSG_STOPWATCH, {0xFF, 0xFF}),
                 build_frame(MSG_WATER, {0xEF, 0x01}), build_frame(MSG_ON_BASE, {1})})
    stream.insert(stream.end(), f.begin(), f.end());
  std::vector<Message> got;
  for (uint8_t b : stream) {
    parser.add(b);
    while (parser.next(m, false))
      got.push_back(m);
  }
  while (parser.next(m, true))
    got.push_back(m);
  CHECK(got.size() == 4);
  if (got.size() == 4) {
    CHECK(got[0].type == MSG_TARGET && got[0].value() == 0x01C6);
    CHECK(got[1].type == MSG_STOPWATCH && got[1].value() == STOPWATCH_OFF);
    CHECK(got[2].type == MSG_WATER && got[2].value() == 0x01EF);
    CHECK(got[3].type == MSG_ON_BASE && got[3].value() == 1);
  }
  // A bad checksum is never accepted
  parser.clear();
  for (uint8_t b : {0xEF, 0x00, 0x01, 0xF0, 0x01})
    parser.add(b);
  CHECK(!parser.next(m, true));
  // Random noise neither crashes nor overruns
  srand(1);
  for (int i = 0; i < 200000; i++) {
    parser.add(rand() & 0xFF);
    while (parser.next(m, rand() % 50 == 0)) {}
  }
}

static void test_units() {
  CHECK(std::fabs(to_fahrenheit(0x01C6) - 198) < 0.01f);
  CHECK(std::fabs(to_fahrenheit(92) - 197.6f) < 0.01f);
}

static void test_wake_and_restore() {
  Bench b;
  b.link.set_saved_target(198);
  CHECK(b.link.request_power(true) == Refusal::LINK_DOWN);
  b.run(10);
  CHECK(b.link.up());
  CHECK(b.kettle.target == 198);
  CHECK(b.link.target_f() == 198);
  CHECK(b.count(Event::TARGET_RESTORED) == 1);
  CHECK(!b.kettle.on);

  // A target set on the dial is remembered through the next power cut
  b.kettle.target = 175;
  b.run(3);
  CHECK(b.link.saved_target() == 175);
  b.kettle.power_cycle();
  b.run(12);
  CHECK(b.kettle.target == 175);
  CHECK(b.link.saved_target() == 175);
}

static void test_restore_can_be_off() {
  Bench b;
  b.link.set_saved_target(198);
  b.link.set_restore_target(false);
  b.run(10);
  CHECK(b.kettle.target == 212);
}

static void test_esp_restart_keeps_dial_target() {
  Bench b;  // the ESP32 restarted but the kettle never lost power
  b.link.set_saved_target(198);
  b.kettle.awake = true;
  b.kettle.target = 160;
  b.run(5);
  CHECK(b.kettle.target == 160);
  CHECK(b.link.saved_target() == 160);
}

static void test_wake_retries() {
  Bench b;
  b.kettle.stays_asleep = true;
  b.run(20);
  CHECK(!b.link.up());
  b.kettle.stays_asleep = false;
  b.run(5);
  CHECK(b.link.up());
}

static void test_commands() {
  Bench b;
  b.run(10);
  CHECK(b.link.request_power(true) == Refusal::NONE);
  CHECK(b.link.on());  // shown right away
  b.run(3);
  CHECK(b.kettle.on && b.link.on());
  CHECK(b.link.request_target_f(180) == Refusal::NONE);
  b.run(3);
  CHECK(b.kettle.target == 180);
  CHECK(b.link.request_target_f(300) == Refusal::OUT_OF_RANGE);
  CHECK(b.link.request_target_f(NAN) == Refusal::OUT_OF_RANGE);
  CHECK(b.link.request_power(false) == Refusal::NONE);
  b.run(3);
  CHECK(!b.kettle.on);
  CHECK(b.count(Event::COMMAND_FAILED) == 0);
}

static void test_celsius() {
  Bench b;
  b.kettle.fahrenheit = false;
  b.kettle.target = 100;
  b.run(10);
  CHECK(b.link.request_target_f(194) == Refusal::NONE);
  b.run(3);
  CHECK(b.kettle.target == 90);
  for (int f = 104; f <= 212; f++) {
    CHECK(b.link.request_target_f(f) == Refusal::NONE);
    b.run(3);
    CHECK(std::fabs(b.link.target_f() - f) < 1.0f);
  }
  CHECK(b.count(Event::COMMAND_FAILED) == 0);
}

static void test_never_starts_off_base() {
  Bench b;
  b.kettle.on_base = false;
  b.run(10);
  CHECK(b.link.request_power(true) == Refusal::OFF_BASE);
  b.run(5);
  CHECK(!b.kettle.on);

  // Lifted between the request and the retry: the request is dropped, not kept for later
  b.kettle.on_base = true;
  b.kettle.deaf = true;
  b.run(3);
  CHECK(b.link.request_power(true) == Refusal::NONE);
  b.run(1);
  b.kettle.on_base = false;
  b.run(4);
  b.kettle.deaf = false;
  b.kettle.on_base = true;
  b.run(10);
  CHECK(!b.kettle.on);
}

static void test_gives_up() {
  Bench b;
  b.run(10);
  b.kettle.deaf = true;
  b.link.request_power(true);
  b.run(10);
  CHECK(!b.link.on());
  CHECK(b.count(Event::COMMAND_FAILED) == 1);
  int sent = b.kettle.commands;
  b.run(20);
  CHECK(b.kettle.commands == sent);  // silent afterwards
}

static void test_low_water() {
  Bench b;
  b.link.set_shutoff(true);
  b.link.set_rise_limit(3.0f);
  b.run(10);
  b.kettle.f_per_second = 1.1f;  // 500 g
  b.link.request_power(true);
  b.run(60);
  CHECK(b.kettle.on);
  CHECK(!b.link.low_water());

  b.kettle.f_per_second = 4.5f;  // about half an inch of water
  b.run(12);
  CHECK(!b.kettle.on);
  CHECK(b.link.low_water());
  CHECK(b.count(Event::LOW_WATER) == 1);
  CHECK(b.link.request_power(true) == Refusal::LOW_WATER);

  b.kettle.on_base = false;
  b.run(3);
  CHECK(!b.link.low_water());
  b.kettle.on_base = true;
  b.run(3);
  CHECK(b.link.request_power(true) == Refusal::NONE);
}

// Heats a given amount of water the way the real kettle does: grams = 470 / rate + 6
static float rate_for(float grams) { return 470.0f / (grams - 6.0f); }
static bool about(const Bench &b, float grams) {
  return b.link.fill().known() && std::fabs(b.link.fill().grams() - grams) <= 0.05f * grams;
}

static void test_fill_level() {
  for (float grams : {200.0f, 300.0f, 500.0f, 900.0f}) {
    Bench b;
    b.run(10);
    CHECK(!b.link.fill().known());
    b.kettle.f_per_second = rate_for(grams);
    b.link.request_power(true);
    b.run(130.0f / b.kettle.f_per_second);
    CHECK(about(b, grams));
    b.link.request_power(false);
    b.run(60);
    CHECK(about(b, grams));  // stays until something changes
    b.kettle.on_base = false;
    b.run(3);
    CHECK(!b.link.fill().known());
    b.kettle.on_base = true;
    b.run(3);
    CHECK(!b.link.fill().known());  // some may have been poured out
  }
}

// Found on the real kettle: left on after reaching the target, it cooled slowly while still on
static void test_fill_level_survives_cooling() {
  Bench b;
  b.run(10);
  b.kettle.f_per_second = rate_for(900);
  b.link.request_power(true);
  b.run(280);
  CHECK(about(b, 900));
  b.kettle.f_per_second = 0;
  for (int i = 0; i < 40; i++) {
    b.kettle.water -= 1;
    b.run(25);
  }
  CHECK(b.kettle.on);
  CHECK(about(b, 900));
}

static void test_fill_level_unknown() {
  Bench b;
  b.run(10);
  b.kettle.f_per_second = rate_for(500);
  b.link.request_power(true);
  b.run(40);
  CHECK(!b.link.fill().known());  // not heated enough yet
  b.run(70);
  CHECK(about(b, 500));
  b.kettle.water -= 20;  // cold water poured in while it sits on the base
  b.run(3);
  CHECK(!b.link.fill().known());

  Bench warm;  // hot water that only needs a little more
  warm.kettle.water = 170;
  warm.run(10);
  warm.link.request_power(true);
  warm.run(40);
  CHECK(!warm.link.fill().known());

  Bench cooled;
  cooled.run(10);
  cooled.kettle.f_per_second = rate_for(500);
  cooled.link.request_power(true);
  cooled.run(120);
  cooled.link.request_power(false);
  cooled.run(3);
  CHECK(cooled.link.fill().known());
  while (cooled.kettle.water > 99) {
    cooled.kettle.water -= 1;
    cooled.run(14);
  }
  CHECK(!cooled.link.fill().known());
}

static void test_hold_timer() {
  CHECK(clock_text(0) == "0:00" && clock_text(344) == "5:44" && clock_text(3599) == "59:59");
  CHECK(clock_text(3600) == "1:00:00" && clock_text(65534) == "18:12:14" && clock_text(-1) == "Off");
  Bench b;
  b.run(10);
  b.link.request_power(true);
  b.kettle.f_per_second = 0;
  b.run(5);
  CHECK(b.link.hold_remaining(b.now) == 0);  // still heating
  b.kettle.countdown = 3600;
  b.run(1);
  b.kettle.countdown = 3000;
  b.run(1.5);
  CHECK(std::abs(b.link.hold_remaining(b.now) - 3000) <= 2);

  b.kettle.on_base = false;  // lifted: the kettle drops its timer, this one goes on
  b.kettle.countdown = 0;
  b.run(60);
  CHECK(std::abs(b.link.hold_remaining(b.now) - 2940) <= 2);
  b.kettle.on_base = true;
  b.kettle.countdown = 3600;
  b.run(1.5);
  b.kettle.countdown = 3590;  // the kettle's new hour is running
  b.run(1.5);
  CHECK(std::abs(b.link.hold_remaining(b.now) - 3590) <= 2);

  b.kettle.hold = false;
  b.kettle.countdown = 2;
  b.run(1.5);
  b.kettle.countdown = 300;  // time is up: it stays at the full time
  b.run(5);
  CHECK(b.link.hold_remaining(b.now) == 0);

  b.kettle.countdown = 200;
  b.run(1.5);
  CHECK(b.link.hold_remaining(b.now) > 0);
  b.kettle.on = false;
  b.run(1.5);
  CHECK(b.link.hold_remaining(b.now) == 0);
}

static void test_low_water_disabled() {
  Bench b;
  b.link.set_rise_limit(3.0f);
  b.run(10);
  b.kettle.f_per_second = 4.5f;
  b.link.request_power(true);
  b.run(20);
  CHECK(b.kettle.on);
}

// Someone presses the kettle's own dial after the shutoff, without lifting it
static void test_shutoff_holds_at_the_kettle() {
  Bench b;
  b.link.set_shutoff(true);
  b.run(10);
  b.kettle.f_per_second = 5.0f;
  b.link.request_power(true);
  b.run(20);
  CHECK(b.link.low_water());
  CHECK(!b.kettle.on);
  b.kettle.on = true;
  b.run(3);
  CHECK(!b.kettle.on);

  b.link.set_shutoff(false);  // switching the protection off lets it heat again
  b.kettle.on = true;
  b.run(5);
  CHECK(b.kettle.on);
}

static void test_shutoff_never_gives_up() {
  Bench b;
  b.link.set_shutoff(true);
  b.run(10);
  b.kettle.f_per_second = 5.0f;
  b.link.request_power(true);
  b.kettle.ignore_off = true;
  b.run(90);  // well past one round of retries
  b.kettle.ignore_off = false;
  b.run(4);
  CHECK(!b.kettle.on);
}

static void test_shutoff_keeps_trying() {
  Bench b;
  b.link.set_shutoff(true);
  b.run(10);
  b.kettle.f_per_second = 5.0f;
  b.link.request_power(true);
  b.kettle.ignore_off = true;
  b.run(20);
  CHECK(b.link.low_water());
  CHECK(b.kettle.off_commands >= 5);
  CHECK(b.link.request_power(true) == Refusal::LOW_WATER);  // can't cancel it
  b.kettle.ignore_off = false;
  b.run(3);
  CHECK(!b.kettle.on);
}

static void test_link_loss() {
  Bench b;
  b.run(10);
  CHECK(b.link.water_known());
  b.plugged_in = false;
  b.run(12);
  CHECK(!b.link.up());
  CHECK(!b.link.known(MSG_POWER) && !b.link.water_known() && !b.link.target_known());
  CHECK(b.link.request_power(true) == Refusal::LINK_DOWN);
  b.plugged_in = true;
  b.run(5);
  CHECK(b.link.up());
}

static void test_pending_on_dies_with_link() {
  Bench b;
  b.run(10);
  b.kettle.deaf = true;
  b.link.request_power(true);
  b.run(0.2f);
  b.kettle.deaf = false;
  b.kettle.power_cycle();
  b.run(20);
  CHECK(b.link.up());
  CHECK(!b.kettle.on);  // a power cut must not turn into a surprise start
}

static void test_clock_wraps() {
  Bench b;
  b.now = 0xFFFFFFFF - 4000;
  b.kettle.last_report = b.now;
  // run() compares absolute times, so step through the wrap by hand
  for (int i = 0; i < 2000; i++) {
    b.now += 10;
    if (b.now - b.kettle.last_report >= (b.kettle.awake ? 1000u : 3000u)) {
      b.kettle.last_report = b.now;
      for (uint8_t x : b.kettle.report())
        b.link.receive(x, b.now);
    }
    b.link.tick(b.now);
  }
  CHECK(b.link.up());
}

int main() {
  struct {
    const char *name;
    void (*run)();
  } tests[] = {
      {"frames", test_frames},
      {"parser", test_parser},
      {"units", test_units},
      {"wake and restore", test_wake_and_restore},
      {"restore can be off", test_restore_can_be_off},
      {"ESP32 restart keeps the dial's target", test_esp_restart_keeps_dial_target},
      {"wake retries", test_wake_retries},
      {"commands", test_commands},
      {"celsius", test_celsius},
      {"never starts off base", test_never_starts_off_base},
      {"gives up", test_gives_up},
      {"low water", test_low_water},
      {"fill level", test_fill_level},
      {"fill level unknown", test_fill_level_unknown},
      {"fill level survives cooling", test_fill_level_survives_cooling},
      {"hold timer", test_hold_timer},
      {"low water disabled", test_low_water_disabled},
      {"shutoff holds at the kettle", test_shutoff_holds_at_the_kettle},
      {"shutoff never gives up", test_shutoff_never_gives_up},
      {"shutoff keeps trying", test_shutoff_keeps_trying},
      {"link loss", test_link_loss},
      {"pending start dies with the link", test_pending_on_dies_with_link},
      {"clock wraps", test_clock_wraps},
  };
  for (auto &test : tests) {
    int before = failures;
    test.run();
    printf("%s %s\n", failures == before ? "ok  " : "FAIL", test.name);
  }
  return failures ? 1 : 0;
}
