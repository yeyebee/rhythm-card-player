#include <Arduino.h>
#include <FastLED.h>

// Arduino Mega 2560 + active-LOW IR sensors + active-HIGH active buzzer.
// See docs/index.html for the encoding contract and build instructions.
namespace rhythm {
namespace config {
constexpr uint8_t kSlots = 16;
constexpr uint8_t kRemappedSensorPin = 34;
constexpr uint8_t kRemappedD6Pin = 39;
constexpr uint8_t kRemappedD7Pin = 38;
constexpr uint8_t kSensorCount = kSlots * 2;
// Slot L/R order: D34, D3, D4, D5, D39, D38, D8, ... D33. D2/D6/D7 are unused.
constexpr uint8_t sensorPin(uint8_t index) {
  return index == 0 ? kRemappedSensorPin :
         (index == 4 ? kRemappedD6Pin : (index == 5 ? kRemappedD7Pin : 2 + index));
}
constexpr uint8_t kLedPin = 35;
constexpr uint8_t kButtonPin = 36;  // Keep the original start button wiring.
constexpr uint8_t kBuzzerPin = 37;
constexpr uint8_t kBrightness = 50;
constexpr uint32_t kDebounceMs = 30;
constexpr uint32_t kSampleIntervalMs = 10;
constexpr uint8_t kStableSamples = 4;
constexpr uint32_t kSensorTimeoutMs = 1500;
constexpr uint32_t kErrorHoldMs = 3000;
// 2026-12-11 17:37 KST 수정 — 음표·쉼표 칸당 0.1초, 카드 사이 0.1초.
constexpr uint32_t kNoteSlotMs = 100;
constexpr uint32_t kRestSlotMs = 100;
constexpr uint32_t kCardGapMs = 100;
constexpr bool kRejectAmbiguous = false;  // User policy: prefer longer rests.
constexpr bool kDebug = true;
constexpr uint32_t kRawSensorLogIntervalMs = 500;
static_assert(kStableSamples > 0 && kSampleIntervalMs > 0, "Invalid sampling settings");
static_assert(kNoteSlotMs > 0 && kRestSlotMs > 0, "Slot durations must be positive");
static_assert(kSlots == 16, "Update the pin mapping when changing the slot count");
static_assert(kRemappedSensorPin > 33 && kLedPin > 33 && kButtonPin > 33 && kBuzzerPin > 33 &&
              kRemappedSensorPin != kLedPin && kRemappedSensorPin != kButtonPin &&
              kRemappedSensorPin != kBuzzerPin && kLedPin != kButtonPin &&
              kLedPin != kBuzzerPin && kButtonPin != kBuzzerPin, "Pins overlap");
static_assert(kRemappedD6Pin > 33 && kRemappedD6Pin != kRemappedSensorPin &&
              kRemappedD6Pin != kLedPin && kRemappedD6Pin != kButtonPin &&
              kRemappedD6Pin != kBuzzerPin, "D6 replacement pin overlaps");
static_assert(kRemappedD7Pin > 33 && kRemappedD7Pin != kRemappedSensorPin &&
              kRemappedD7Pin != kRemappedD6Pin && kRemappedD7Pin != kLedPin &&
              kRemappedD7Pin != kButtonPin && kRemappedD7Pin != kBuzzerPin,
              "D7 replacement pin overlaps");
#ifdef NUM_DIGITAL_PINS
static_assert(kRemappedSensorPin < NUM_DIGITAL_PINS && kRemappedD6Pin < NUM_DIGITAL_PINS &&
              kRemappedD7Pin < NUM_DIGITAL_PINS && kLedPin < NUM_DIGITAL_PINS &&
              kButtonPin < NUM_DIGITAL_PINS && kBuzzerPin < NUM_DIGITAL_PINS,
              "Board does not provide the configured pins");
#endif
}  // namespace config

bool elapsed(uint32_t now, uint32_t since, uint32_t duration) {
  return static_cast<uint32_t>(now - since) >= duration;
}

// Bits are LEFT, RIGHT after converting LOW to detected (1).
enum class Symbol : uint8_t { Empty = 0, NoteStart = 1, Rest = 2, Note = 3 };
enum class CardKind : uint8_t { Note, Rest };
enum class ParseError : uint8_t { None, EmptyBoard, InvalidPattern, Ambiguous };

struct Snapshot {
  Symbol slots[config::kSlots] = {};
};

struct Card {
  uint8_t start = 0;
  uint8_t length = 0;
  CardKind kind = CardKind::Note;
};

struct Score {
  Card cards[config::kSlots] = {};
  uint8_t count = 0;
  uint8_t usedSlots = 0;
  bool ambiguous = false;
};

class CardParser {
 public:
  // No I/O or allocation. Publish the score only after the whole board is valid.
  static ParseError parse(const Snapshot& input, Score& output,
                          bool rejectAmbiguous = config::kRejectAmbiguous) {
    output = Score{};
    uint8_t used = config::kSlots;
    while (used > 0 && input.slots[used - 1] == Symbol::Empty) --used;
    if (used == 0) return ParseError::EmptyBoard;

    // ways[i]: valid parses of the suffix starting at i, capped at two.
    // choice[i]: longest card that still permits a complete valid suffix.
    uint8_t ways[config::kSlots + 1] = {};
    uint8_t choice[config::kSlots] = {};
    ways[used] = 1;
    const uint8_t lengths[] = {8, 6, 4, 3, 2, 1};
    for (int i = used - 1; i >= 0; --i) {
      for (uint8_t length : lengths) {
        if (i + length > used || !matches(input, static_cast<uint8_t>(i), length)) continue;
        const uint8_t suffixWays = ways[i + length];
        if (suffixWays == 0) continue;
        if (choice[i] == 0) choice[i] = length;
        const uint8_t total = ways[i] + suffixWays;
        ways[i] = total > 1 ? 2 : total;
      }
    }
    if (ways[0] == 0) return ParseError::InvalidPattern;
    if (ways[0] > 1 && rejectAmbiguous) return ParseError::Ambiguous;

    Score candidate;
    candidate.usedSlots = used;
    candidate.ambiguous = ways[0] > 1;
    for (uint8_t slot = 0; slot < used;) {
      Card& card = candidate.cards[candidate.count++];
      card.start = slot;
      card.length = choice[slot];
      card.kind = (input.slots[slot] == Symbol::Note ||
                   input.slots[slot] == Symbol::NoteStart) ? CardKind::Note : CardKind::Rest;
      slot += card.length;
    }
    output = candidate;
    return ParseError::None;
  }

 private:
  static bool matches(const Snapshot& input, uint8_t start, uint8_t length) {
    const Symbol first = input.slots[start];
    if (length == 1) return first == Symbol::Note || first == Symbol::Rest;
    const Symbol last = input.slots[start + length - 1];
    if (first == Symbol::NoteStart) {
      if (last != Symbol::Note) return false;
    } else if (length == 2) {
      // The two-slot rest has its own encoding: 00 10, never 10 10.
      return first == Symbol::Empty && last == Symbol::Rest;
    } else if (first != Symbol::Rest || last != Symbol::Rest) {
      return false;
    }
    for (uint8_t offset = 1; offset + 1 < length; ++offset) {
      if (input.slots[start + offset] != Symbol::Empty) return false;
    }
    return true;
  }
};

class Button {
 public:
  void begin(uint32_t now) {
    pinMode(config::kButtonPin, INPUT_PULLUP);
    raw_ = stable_ = digitalRead(config::kButtonPin) == HIGH;
    changedAt_ = now;
  }
  bool pressed(uint32_t now) {
    const bool reading = digitalRead(config::kButtonPin) == HIGH;
    if (reading != raw_) {
      raw_ = reading;
      changedAt_ = now;
    }
    if (raw_ == stable_ || !elapsed(now, changedAt_, config::kDebounceMs)) return false;
    stable_ = raw_;
    return stable_ == LOW;
  }
 private:
  bool raw_ = true;
  bool stable_ = true;
  uint32_t changedAt_ = 0;
};

enum class SampleStatus : uint8_t { Pending, Ready, TimedOut };
class SensorSampler {
 public:
  void begin() {
    for (uint8_t i = 0; i < config::kSensorCount; ++i) {
      // Bias undriven sensor outputs HIGH; active-LOW detection is unchanged.
      pinMode(config::sensorPin(i), INPUT_PULLUP);
    }
  }
  void start(uint32_t now) {
    candidate_ = Snapshot{};
    consecutive_ = 0;
    startedAt_ = now;
    sampledAt_ = now - config::kSampleIntervalMs;
  }
  SampleStatus update(uint32_t now) {
    if (elapsed(now, startedAt_, config::kSensorTimeoutMs)) return SampleStatus::TimedOut;
    if (!elapsed(now, sampledAt_, config::kSampleIntervalMs)) return SampleStatus::Pending;
    sampledAt_ = now;
    Snapshot sample;
    bool same = consecutive_ > 0;
    for (uint8_t slot = 0; slot < config::kSlots; ++slot) {
      const uint8_t left = digitalRead(config::sensorPin(slot * 2)) == LOW ? 1 : 0;
      const uint8_t right = digitalRead(config::sensorPin(slot * 2 + 1)) == LOW ? 1 : 0;
      sample.slots[slot] = static_cast<Symbol>((left << 1) | right);
      if (sample.slots[slot] != candidate_.slots[slot]) same = false;
    }
    candidate_ = sample;
    consecutive_ = same ? consecutive_ + 1 : 1;
    return consecutive_ >= config::kStableSamples ? SampleStatus::Ready : SampleStatus::Pending;
  }
  const Snapshot& snapshot() const { return candidate_; }
 private:
  Snapshot candidate_;
  uint8_t consecutive_ = 0;
  uint32_t sampledAt_ = 0;
  uint32_t startedAt_ = 0;
};

CRGB noteColor(uint8_t length) {
  switch (length) {
    case 1: return CRGB::Yellow;
    case 2: return CRGB::Blue;
    case 3: return CRGB(255, 80, 0);  // Deeper orange: reduce green from the default 165.
    case 4: return CRGB::Green;
    case 6: return CRGB::Pink;
    case 8: return CRGB::Red;
    default: return CRGB::Black;
  }
}

class Player {
 public:
  void begin() {
    pinMode(config::kBuzzerPin, OUTPUT);
    digitalWrite(config::kBuzzerPin, LOW);
    FastLED.addLeds<WS2812B, config::kLedPin, GRB>(leds_, config::kSlots);
    FastLED.setBrightness(config::kBrightness);
    stop();
  }
  // score must outlive playback; Application owns it and never mutates it while playing.
  void start(const Score& score) {
    stop();
    if (score.count == 0) return;
    score_ = &score;
    cardIndex_ = slotOffset_ = 0;
    enterSlot();
  }
  void stop() {
    digitalWrite(config::kBuzzerPin, LOW);
    score_ = nullptr;
    phase_ = Phase::Stopped;
    for (CRGB& led : leds_) led = CRGB::Black;
    FastLED.show();
  }
  // True means playback completed. At most one visible step per loop iteration.
  bool update(uint32_t now) {
    if (phase_ == Phase::Stopped) return true;
    if (phase_ == Phase::Gap) {
      if (elapsed(now, phaseStartedAt_, config::kCardGapMs)) enterSlot();
      return false;
    }
    const Card& card = score_->cards[cardIndex_];
    const uint32_t duration = card.kind == CardKind::Note ? config::kNoteSlotMs : config::kRestSlotMs;
    if (!elapsed(now, phaseStartedAt_, duration)) return false;
    if (++slotOffset_ < card.length) {
      enterSlot();
      return false;
    }
    digitalWrite(config::kBuzzerPin, LOW);
    if (++cardIndex_ == score_->count) {
      stop();
      return true;
    }
    slotOffset_ = 0;
    if (config::kCardGapMs == 0) {
      enterSlot();
    } else {
      phase_ = Phase::Gap;
      phaseStartedAt_ = millis();
    }
    return false;
  }
 private:
  enum class Phase : uint8_t { Stopped, Slot, Gap };
  void enterSlot() {
    const Card& card = score_->cards[cardIndex_];
    const bool isNote = card.kind == CardKind::Note;
    if (isNote) {
      leds_[card.start + slotOffset_] = noteColor(card.length);
      FastLED.show();
    }
    digitalWrite(config::kBuzzerPin, isNote ? HIGH : LOW);
    phase_ = Phase::Slot;
    phaseStartedAt_ = millis();
  }
  CRGB leds_[config::kSlots];
  const Score* score_ = nullptr;
  Phase phase_ = Phase::Stopped;
  uint8_t cardIndex_ = 0;
  uint8_t slotOffset_ = 0;
  uint32_t phaseStartedAt_ = 0;
};

class Application {
 public:
  void begin() {
    Serial.begin(9600);
    button_.begin(millis());
    sampler_.begin();
    player_.begin();
    log(F("IR D34,D3-D5,D39,D38,D8-D33: INPUT_PULLUP enabled."));
    log(F("Start button: D36."));
    log(F("Ready. Press button or send 'a' to scan/play; repeat to cancel."));
    log(F("RAW: slots 1-16, each pair LEFT/RIGHT, HIGH=1, LOW=0."));
    lastRawSensorLogAt_ = millis();
  }
  void update() {
    printRawSensors(millis());
    const uint32_t now = millis();
    // Read at most one byte per loop: CR/LF and other characters are ignored.
    // Always poll both sources so serial input cannot skip button debouncing.
    const bool buttonPressed = button_.pressed(now);
    const bool serialPressed = Serial.available() > 0 && Serial.read() == 'a';
    if (buttonPressed || serialPressed) {
      if (state_ == State::Sampling || state_ == State::Playing) {
        player_.stop();
        state_ = State::Idle;
        log(F("Cancelled. Ready."));
      } else {
        sampler_.start(now);
        state_ = State::Sampling;
        log(F("Sampling..."));
      }
      return;
    }
    switch (state_) {
      case State::Idle: break;
      case State::Sampling: updateSampling(now); break;
      case State::Playing:
        if (player_.update(now)) {
          state_ = State::Idle;
          log(F("Playback complete. Ready."));
        }
        break;
      case State::Error:
        if (elapsed(now, errorStartedAt_, config::kErrorHoldMs)) {
          state_ = State::Idle;
          log(F("Ready."));
        }
        break;
    }
  }
 private:
  enum class State : uint8_t { Idle, Sampling, Playing, Error };
  static void log(const __FlashStringHelper* message) {
    if (config::kDebug) Serial.println(message);
  }
  void printRawSensors(uint32_t now) {
    if (!config::kDebug ||
        !elapsed(now, lastRawSensorLogAt_, config::kRawSensorLogIntervalMs)) return;
    lastRawSensorLogAt_ = now;
    // Capture all pins before printing; raw electrical levels, without inversion.
    char levels[config::kSensorCount];
    for (uint8_t i = 0; i < config::kSensorCount; ++i) {
      levels[i] = digitalRead(config::sensorPin(i)) == HIGH ? '1' : '0';
    }
    Serial.print(F("RAW: "));
    for (uint8_t slot = 0; slot < config::kSlots; ++slot) {
      if (slot > 0) Serial.print(' ');
      Serial.print(slot + 1);  // Human-readable slot numbers: 1 to 16.
      Serial.print(':');
      Serial.print(levels[slot * 2]);
      Serial.print(levels[slot * 2 + 1]);
    }
    Serial.println();
  }
  void fail(const __FlashStringHelper* message) {
    player_.stop();
    score_ = Score{};
    log(message);
    state_ = State::Error;
    errorStartedAt_ = millis();
  }
  void updateSampling(uint32_t now) {
    const SampleStatus status = sampler_.update(now);
    if (status == SampleStatus::Pending) return;
    if (status == SampleStatus::TimedOut) {
      fail(F("Error: sensors did not stabilize before timeout."));
      return;
    }
    // The printed data and parsed data are the exact same accepted snapshot.
    if (config::kDebug) {
      Serial.print(F("Sensors (L/R): "));
      for (Symbol symbol : sampler_.snapshot().slots) {
        const uint8_t bits = static_cast<uint8_t>(symbol);
        Serial.print((bits >> 1) & 1);
        Serial.print(bits & 1);
        Serial.print(' ');
      }
      Serial.println();
    }
    const ParseError error = CardParser::parse(sampler_.snapshot(), score_);
    switch (error) {
      case ParseError::EmptyBoard: fail(F("Error: no cards.")); return;
      case ParseError::InvalidPattern: fail(F("Error: invalid pattern, length, or internal gap.")); return;
      case ParseError::Ambiguous: fail(F("Error: ambiguous rest encoding.")); return;
      case ParseError::None: break;
    }
    if (score_.ambiguous) log(F("Ambiguous encoding: longer valid rests take priority."));
    if (config::kDebug) {
      for (uint8_t i = 0; i < score_.count; ++i) {
        const Card& card = score_.cards[i];
        Serial.print(card.kind == CardKind::Note ? F("Note") : F("Rest"));
        Serial.print(F(" start=")); Serial.print(card.start);
        Serial.print(F(" length=")); Serial.println(card.length);
      }
    }
    player_.start(score_);
    state_ = State::Playing;
  }
  Button button_;
  SensorSampler sampler_;
  Player player_;
  Score score_;
  State state_ = State::Idle;
  uint32_t errorStartedAt_ = 0;
  uint32_t lastRawSensorLogAt_ = 0;
};

Application app;
}  // namespace rhythm

void setup() { rhythm::app.begin(); }
void loop() { rhythm::app.update(); }
