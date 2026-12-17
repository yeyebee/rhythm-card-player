#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "../main_v1.cpp"

uint32_t fakeNow = 0;
uint8_t fakePins[70] = {};
FakeSerial Serial;
FakeFastLED FastLED;
using namespace rhythm;

#define CHECK(condition) do { if (!(condition)) { \
  std::cerr << "FAIL line " << __LINE__ << ": " << #condition << '\n'; std::exit(1); \
} } while (false)

Snapshot board(const std::string& text) {
  Snapshot result;
  std::istringstream stream(text);
  std::string token;
  uint8_t slot = 0;
  while (stream >> token) {
    CHECK(slot < config::kSlots);
    CHECK(token == "00" || token == "01" || token == "10" || token == "11");
    result.slots[slot++] = static_cast<Symbol>((token[0] - '0') * 2 + token[1] - '0');
  }
  return result;
}

void setSensors(const Snapshot& snapshot) {
  for (uint8_t i = 0; i < config::kSlots; ++i) {
    const uint8_t bits = static_cast<uint8_t>(snapshot.slots[i]);
    fakePins[i == 0 ? 34 : (i == 2 ? 39 : 2 + 2 * i)] = bits & 2 ? LOW : HIGH;
    fakePins[i == 2 ? 38 : 3 + 2 * i] = bits & 1 ? LOW : HIGH;
  }
}

// Independent reference: enumerate literal card words and recursively tile the board.
const std::vector<std::string> words = {
  "3", "13", "103", "1003", "100003", "10000003",
  "2", "02", "202", "2002", "200002", "20000002"
};
int referenceWays(const std::string& input, size_t pos = 0) {
  if (pos == input.size()) return 1;
  int ways = 0;
  for (const auto& word : words) {
    if (input.compare(pos, word.size(), word) == 0) ways += referenceWays(input, pos + word.size());
  }
  return ways;
}

void parserTests() {
  Score score;
  CHECK(CardParser::parse(board(""), score) == ParseError::EmptyBoard);
  for (const auto& word : words) {
    Snapshot input;
    for (size_t i = 0; i < word.size(); ++i) input.slots[i] = static_cast<Symbol>(word[i] - '0');
    CHECK(CardParser::parse(input, score) == ParseError::None);
    CHECK(score.count == 1 && score.cards[0].length == word.size());
  }
  CHECK(CardParser::parse(board("10"), score) == ParseError::None);
  CHECK(score.count == 1 && score.cards[0].length == 1); // Must not eat trailing zeros.
  CHECK(CardParser::parse(board("10 10"), score) == ParseError::None);
  CHECK(score.count == 2); // Distinct from the 00 10 two-slot rest.
  CHECK(CardParser::parse(board("10 00 10"), score) == ParseError::None);
  CHECK(score.ambiguous && score.count == 1 && score.cards[0].length == 3);
  CHECK(CardParser::parse(board("10 00 10"), score, true) == ParseError::Ambiguous);
  CHECK(score.count == 0);
  const char* invalid[] = {
    "01", "00 11", "11 00 11", "01 00 10", "01 01 11",
    "01 00 00 00 11", "01 00 00 00 00 00 11", "11 01 00 00 00 11",
    "10 00 00 11", "10 00 00 00 10"
  };
  for (const char* input : invalid) {
    CHECK(CardParser::parse(board(input), score) == ParseError::InvalidPattern);
    CHECK(score.count == 0 && score.usedSlots == 0);
  }
  CHECK(CardParser::parse(board("11 11 11 11 11 11 11 11 11 11 11 11 11 11 11 11"), score) == ParseError::None);
  CHECK(score.count == 16 && score.cards[15].start == 15);
  CHECK(CardParser::parse(board("01 00 00 00 00 00 00 11 01 00 00 00 00 00 00 11"), score) == ParseError::None);
  CHECK(score.count == 2 && score.usedSlots == 16);
  CHECK(CardParser::parse(board("01 00 00 11 01 00 00 00 00 11 01 11 01 00 00 11"), score) == ParseError::None);
  CHECK(score.count == 4 && score.cards[0].length == 4 && score.cards[1].length == 6 &&
        score.cards[2].length == 2 && score.cards[3].length == 4);
  // September 28: an unexpected detection at D4 invalidated the whole score.
  CHECK(CardParser::parse(board("01 10 00 11 01 00 00 00 00 11 01 11 01 00 00 11"), score) == ParseError::InvalidPattern);
  CHECK(score.count == 0);
  CHECK(CardParser::parse(board("01 00 00 11 00 00 00 00 00 00 00 00 00 10 00 00"), score) == ParseError::InvalidPattern);
  CHECK(score.count == 0); // Reported extra detection after the first four-slot card.

  // Exhaust all 4^8 prefixes, with the other eight slots empty.
  for (uint32_t code = 0; code < 65536; ++code) {
    Snapshot input;
    std::string symbols;
    for (uint8_t i = 0; i < 8; ++i) {
      const uint8_t value = (code >> (2 * i)) & 3;
      input.slots[i] = static_cast<Symbol>(value);
      symbols += static_cast<char>('0' + value);
    }
    while (!symbols.empty() && symbols.back() == '0') symbols.pop_back();
    const int count = symbols.empty() ? 0 : referenceWays(symbols);
    const ParseError error = CardParser::parse(input, score);
    CHECK((error == ParseError::None) == (count > 0));
    if (count == 0) { CHECK(score.count == 0); continue; }
    CHECK(score.ambiguous == (count > 1));
    uint8_t end = 0;
    for (uint8_t i = 0; i < score.count; ++i) {
      const Card& card = score.cards[i];
      CHECK(card.start == end && card.length > 0);
      // No longer matching word may have a valid suffix under the priority rule.
      for (const auto& word : words) {
        if (word.size() > card.length && symbols.compare(end, word.size(), word) == 0) {
          CHECK(referenceWays(symbols, end + word.size()) == 0);
        }
      }
      end += card.length;
    }
    CHECK(end == symbols.size());
  }
}

void samplerAndButtonTests() {
  CHECK(config::sensorPin(0) == 34 && config::sensorPin(1) == 3);
  for (uint8_t i = 1; i < 32; ++i) CHECK(config::sensorPin(i) == (i == 4 ? 39 : (i == 5 ? 38 : i + 2)));
  SensorSampler remapped;
  remapped.begin();
  setSensors(board(""));
  fakePins[2] = LOW; // The abandoned D2 pin must not create a detection.
  fakePins[6] = LOW; // D6 must also be ignored after moving its sensor to D39.
  fakePins[7] = LOW; // D7 must be ignored after moving its sensor to D38.
  remapped.start(0);
  remapped.update(0); remapped.update(10); remapped.update(20);
  CHECK(remapped.update(30) == SampleStatus::Ready);
  CHECK(remapped.snapshot().slots[0] == Symbol::Empty);
  CHECK(remapped.snapshot().slots[2] == Symbol::Empty);
  fakePins[2] = HIGH;
  fakePins[34] = LOW; // D34 now supplies slot 0's LEFT bit; D3 stays RIGHT.
  remapped.start(40);
  remapped.update(40); remapped.update(50); remapped.update(60);
  CHECK(remapped.update(70) == SampleStatus::Ready);
  CHECK(remapped.snapshot().slots[0] == Symbol::Rest);
  fakePins[6] = HIGH;
  fakePins[39] = LOW;
  remapped.start(80);
  remapped.update(80); remapped.update(90); remapped.update(100);
  CHECK(remapped.update(110) == SampleStatus::Ready);
  CHECK(remapped.snapshot().slots[2] == Symbol::Rest); // Third slot LEFT=D39, RIGHT=D38.
  fakePins[7] = HIGH;
  fakePins[39] = HIGH;
  fakePins[38] = LOW;
  remapped.start(120);
  remapped.update(120); remapped.update(130); remapped.update(140);
  CHECK(remapped.update(150) == SampleStatus::Ready);
  CHECK(remapped.snapshot().slots[2] == Symbol::NoteStart); // D38 supplies the RIGHT bit only.
  SensorSampler sampler;
  sampler.begin();
  setSensors(board("11"));
  sampler.start(0);
  CHECK(sampler.update(0) == SampleStatus::Pending);
  CHECK(sampler.update(9) == SampleStatus::Pending);
  CHECK(sampler.update(10) == SampleStatus::Pending);
  setSensors(board("10")); // Change resets the entire snapshot's stability counter.
  CHECK(sampler.update(20) == SampleStatus::Pending);
  CHECK(sampler.update(30) == SampleStatus::Pending);
  CHECK(sampler.update(40) == SampleStatus::Pending);
  CHECK(sampler.update(50) == SampleStatus::Ready);
  CHECK(sampler.snapshot().slots[0] == Symbol::Rest);
  sampler.start(100);
  CHECK(sampler.update(1600) == SampleStatus::TimedOut);
  sampler.start(UINT32_MAX - 15);
  CHECK(sampler.update(UINT32_MAX - 15) == SampleStatus::Pending);
  CHECK(sampler.update(UINT32_MAX - 5) == SampleStatus::Pending);
  CHECK(sampler.update(4) == SampleStatus::Pending);
  CHECK(sampler.update(14) == SampleStatus::Ready);

  Button button;
  fakePins[config::kButtonPin] = HIGH;
  button.begin(0);
  fakePins[config::kButtonPin] = LOW; CHECK(!button.pressed(1));
  fakePins[config::kButtonPin] = HIGH; CHECK(!button.pressed(5));
  fakePins[config::kButtonPin] = LOW; CHECK(!button.pressed(8));
  CHECK(!button.pressed(37)); CHECK(button.pressed(38)); CHECK(!button.pressed(100));
  fakePins[config::kButtonPin] = HIGH; CHECK(!button.pressed(101)); CHECK(!button.pressed(131));
  fakePins[config::kButtonPin] = LOW; CHECK(!button.pressed(132)); CHECK(button.pressed(162));
}

void playerTests() {
  Player player;
  player.begin();
  Score score;
  CHECK(CardParser::parse(board("11 00 10 01 11"), score) == ParseError::None);
  fakeNow = 0;
  player.start(score);
  CHECK(fakePins[37] == HIGH && FastLED.pixels[0].value == CRGB::Yellow);
  fakeNow = 99; CHECK(!player.update(fakeNow)); CHECK(fakePins[37] == HIGH);
  fakeNow = 100; CHECK(!player.update(fakeNow)); CHECK(fakePins[37] == LOW);
  fakeNow = 199; CHECK(!player.update(fakeNow));
  fakeNow = 200; CHECK(!player.update(fakeNow)); // Rest starts after 100 ms gap.
  fakeNow = 300; CHECK(!player.update(fakeNow)); // Second 100 ms rest slot.
  fakeNow = 400; CHECK(!player.update(fakeNow)); // Rest ends, next 100 ms gap starts.
  CHECK(FastLED.pixels[1].value == CRGB::Black && FastLED.pixels[2].value == CRGB::Black);
  CHECK(FastLED.pixels[0].value == CRGB::Yellow); // Earlier LEDs stay on during rest.
  fakeNow = 499; CHECK(!player.update(fakeNow)); CHECK(fakePins[37] == LOW);
  fakeNow = 500; CHECK(!player.update(fakeNow)); CHECK(fakePins[37] == HIGH);
  CHECK(FastLED.pixels[3].value == CRGB::Blue);
  fakeNow = 600; CHECK(!player.update(fakeNow)); CHECK(FastLED.pixels[4].value == CRGB::Blue);
  fakeNow = 699; CHECK(!player.update(fakeNow)); CHECK(fakePins[37] == HIGH);
  fakeNow = 700; CHECK(player.update(fakeNow)); CHECK(fakePins[37] == LOW);
  for (int i = 0; i < 16; ++i) CHECK(FastLED.pixels[i].value == CRGB::Black);

  // December 16: nominal note onsets at 0, 700, 1600 and 1800 ms.
  CHECK(CardParser::parse(board("01 00 00 00 00 11 01 00 00 00 00 00 00 11 11 11"), score) == ParseError::None);
  fakeNow = 0;
  player.start(score);
  for (uint32_t tick = 1; tick <= 19; ++tick) {
    fakeNow = tick * 100;
    CHECK(player.update(fakeNow) == (tick == 19));
    const bool silent = tick == 6 || tick == 15 || tick == 17 || tick == 19;
    CHECK(fakePins[37] == (silent ? LOW : HIGH));
    if (tick == 18) {
      CHECK(FastLED.pixels[5].value == CRGB::Pink);
      CHECK(FastLED.pixels[13].value == CRGB::Red);
      CHECK(FastLED.pixels[14].value == CRGB::Yellow && FastLED.pixels[15].value == CRGB::Yellow);
    }
  }

  CHECK(CardParser::parse(board("11"), score) == ParseError::None);
  fakeNow = UINT32_MAX - 49; player.start(score);
  fakeNow = 49; CHECK(!player.update(fakeNow));
  fakeNow = 50; CHECK(player.update(fakeNow));
  fakeNow = 0; player.start(score); player.stop();
  CHECK(fakePins[37] == LOW && player.update(0));
}

void applicationTests() {
  Application application;
  fakeNow = 0; fakePins[config::kButtonPin] = HIGH; setSensors(board("11")); application.begin();
  auto step = [&](uint32_t now) { fakeNow = now; application.update(); };
  fakePins[config::kButtonPin] = LOW; step(1); step(31); // Start sampling.
  step(32); step(42); step(52); step(62);
  CHECK(fakePins[37] == HIGH);
  fakePins[config::kButtonPin] = HIGH; step(63); step(93);
  fakePins[config::kButtonPin] = LOW; step(94); step(124); // Cancel while sounding.
  CHECK(fakePins[37] == LOW && FastLED.pixels[0].value == CRGB::Black);
  step(500); CHECK(fakePins[37] == LOW); // Held button does not restart.
  fakePins[config::kButtonPin] = HIGH; step(501); step(531);
  setSensors(board("01"));
  fakePins[config::kButtonPin] = LOW; step(532); step(562);
  step(563); step(573); step(583); step(593); // Invalid board enters error.
  CHECK(fakePins[37] == LOW);
  fakePins[config::kButtonPin] = HIGH; step(594); step(624);
  setSensors(board("11"));
  fakePins[config::kButtonPin] = LOW; step(625); step(655); // Retry before 3-second timeout.
  step(656); step(666); step(676); step(686);
  CHECK(fakePins[37] == HIGH);
}

void serialTriggerTests() {
  Application application;
  Serial.input.clear();
  fakeNow = 0; fakePins[config::kButtonPin] = HIGH; setSensors(board("11")); application.begin();
  auto step = [&](uint32_t now) { fakeNow = now; application.update(); };
  Serial.receive("xA\r\n");
  step(1); step(2); step(3); step(4); step(50);
  CHECK(fakePins[37] == LOW); // Only lowercase 'a' triggers.
  Serial.receive("a\r\n");
  step(51); step(52); step(62); step(72); step(82);
  CHECK(fakePins[37] == HIGH && Serial.available() == 0);
  Serial.receive("a"); step(83);
  CHECK(fakePins[37] == LOW && FastLED.pixels[0].value == CRGB::Black);
  Serial.receive("a"); step(84); // Begin sampling, then cancel before ready.
  Serial.receive("a"); step(85); step(150);
  CHECK(fakePins[37] == LOW);
  setSensors(board("01"));
  Serial.receive("a"); step(151); step(152); step(162); step(172); step(182);
  CHECK(fakePins[37] == LOW); // Invalid pattern enters Error.
  setSensors(board("11"));
  Serial.receive("a"); step(183); step(184); step(194); step(204); step(214);
  CHECK(fakePins[37] == HIGH); // Serial retries immediately from Error.
  Serial.receive("a"); step(215);
  fakePins[config::kButtonPin] = LOW; step(216);
  Serial.receive("a"); step(246); // Simultaneous button/serial is one event.
  step(247); step(257); step(267); step(277);
  CHECK(fakePins[37] == HIGH);
  step(478); CHECK(fakePins[37] == LOW);
  Serial.receive("a\n"); step(479); step(480); step(490); step(500); step(510);
  CHECK(fakePins[37] == HIGH); // Restart after completion even with held button.
  Serial.receive("a"); step(511);
}

int main() {
  std::fill(fakePins, fakePins + 70, HIGH);
  parserTests();
  samplerAndButtonTests();
  playerTests();
  applicationTests();
  serialTriggerTests();
  std::cout << "PASS: 65,536 exhaustive parser inputs, regression cases, sampling, debounce, playback, rollover, cancel/retry, serial trigger\n";
}
