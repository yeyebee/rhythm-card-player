#include <FastLED.h>

// 핀 정의
#define NUM_IR_SENSORS 32
#define NEOPIXEL_PIN 35
#define NUM_LEDS 16
#define START_BUTTON_PIN 36
#define BUZZER_PIN 37  // 부저 핀 추가
#define SLIDE_DELAY 200

// 디버그 레벨 설정
#define DEBUG_LEVEL 1  // 0: 없음, 1: 기본, 2: 상세

// IR 센서 핀 배열 (디지털 핀 2~33 사용)
int irPins[NUM_IR_SENSORS];

// 네오픽셀 설정
CRGB leds[NUM_LEDS];

// 각 슬롯의 색상 정보
CRGB slotColors[16];

// 시스템 상태 열거형
enum SystemState {
  WAITING,
  READING_SENSORS,
  PROCESSING_CARDS,
  DISPLAYING_ANIMATION,
  ERROR_STATE
};

SystemState currentState = WAITING;
unsigned long stateStartTime = 0;
bool systemRunning = false;
bool lastStartButtonState = HIGH;

// 카드 정보 구조체
struct Card {
  int startSlot;
  int length;
  int type;  // 1=1칸카드, 2=2칸카드, 3=3칸카드, 4=4칸카드, 6=6칸카드, 8=8칸카드, 9=쉼표카드
  CRGB color;
};

// 카드 배열
Card detectedCards[16];
int cardCount = 0;

// 카드별 색상 정의
CRGB cardColors[] = {
  CRGB::Yellow,  // 1칸 노랑
  CRGB::Blue,    // 2칸 파랑
  CRGB::Orange,  // 3칸 주황
  CRGB::Green,   // 4칸 초록
  CRGB::Pink,    // 6칸 분홍
  CRGB::Red,     // 8칸 빨강
  CRGB::White    // 쉼표
};

void setup() {
  Serial.begin(9600);

  // IR 센서 핀 초기화 (D2부터 D33까지)
  for (int i = 0; i < NUM_IR_SENSORS; i++) {
    irPins[i] = i + 2;  // 디지털 핀 2부터 33까지
    pinMode(irPins[i], INPUT);
  }

  pinMode(START_BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);    // 부저 핀 초기화
  digitalWrite(BUZZER_PIN, LOW);  // 부저 끄기

  // 네오픽셀 초기화 (WS2812B 사용)
  FastLED.addLeds<WS2812B, NEOPIXEL_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(50);
  clearLEDs();

  // 슬롯 색상 초기화
  for (int i = 0; i < 16; i++) {
    slotColors[i] = CRGB::Black;
  }

  Serial.println("시스템 준비 완료. 시작 버튼을 눌러주세요.");
}

void loop() {
  checkButtons();

  switch (currentState) {
    case WAITING:
      if (systemRunning) {
        currentState = READING_SENSORS;
        stateStartTime = millis();
        Serial.println("센서 읽기 시작");
      } else {
        clearLEDs();
        delay(100);
      }
      break;

    case READING_SENSORS:
      {
        bool sensorData[16][2];
        readIRSensors(sensorData);
        printSensorData(sensorData);

        currentState = PROCESSING_CARDS;
        stateStartTime = millis();
      }
      break;

    case PROCESSING_CARDS:
      {
        bool sensorData[16][2];
        readIRSensors(sensorData);  // 다시 읽어서 안정성 확보
        recognizeCards(sensorData);

        if (cardCount > 0) {
          assignSlotColors();
          currentState = DISPLAYING_ANIMATION;
          stateStartTime = millis();
        } else {
          Serial.println("카드가 인식되지 않았습니다.");
          currentState = ERROR_STATE;
          stateStartTime = millis();
        }
      }
      break;

    case DISPLAYING_ANIMATION:
      displaySlideAnimation();
      currentState = WAITING;
      systemRunning = false;
      Serial.println("애니메이션 완료. 다시 시작하려면 버튼을 눌러주세요.");
      break;

    case ERROR_STATE:
      // 3초 후 대기 상태로 복귀
      if (millis() - stateStartTime > 3000) {
        currentState = WAITING;
        systemRunning = false;
        Serial.println("오류 상태 해제. 다시 시작하려면 버튼을 눌러주세요.");
      }
      break;
  }
}

// 버튼 상태 확인
void checkButtons() {
  bool startButtonState = digitalRead(START_BUTTON_PIN);

  // 시작 버튼 눌림 감지 (LOW로 변경될 때)
  if (lastStartButtonState == HIGH && startButtonState == LOW) {
    systemRunning = true;
    Serial.println("시스템 시작!");
  }

  lastStartButtonState = startButtonState;
}
// 쉼표 끝 찾기 함수 (3칸 이상 쉼표용)
int findCommaEnd(bool sensorData[16][2], int startSlot) {
  for (int i = startSlot + 1; i < 16; i++) {
    bool left = sensorData[i][0];
    bool right = sensorData[i][1];

    if (left && !right) {
      // 10 - 쉼표 끝 발견
      return i - startSlot + 1;
    } else if (!left && !right) {
      // 00 - 쉼표 중간 (계속 진행)
      continue;
    } else {
      // 11 또는 01 - 잘못된 패턴
      Serial.print("쉼표 중간에 잘못된 패턴 발견: ");
      Serial.print(left);
      Serial.print(right);
      Serial.print(" at slot ");
      Serial.println(i);
      return -1;
    }
  }

  Serial.println("쉼표 끝(10)을 찾지 못했습니다.");
  return -1;
}


// 쉼표 카드인지 박자 카드인지 판단하는 함수 (새로 추가)
bool isCommaCard(bool sensorData[16][2], int startSlot, int endSlot) {
  bool left = sensorData[endSlot][0];
  bool right = sensorData[endSlot][1];
  
  if (left && !right) {
    // 10으로 끝나면 쉼표 카드
    return true;
  } else if (left && right) {
    // 11로 끝나면 박자 카드
    return false;
  }
  
  // 이 함수가 호출되는 시점에서는 이미 끝 패턴이 확인되었으므로
  // 여기에 도달하면 안 됨
  Serial.println("isCommaCard: 예상치 못한 끝 패턴");
  return false;
}

// 쉼표 길이에 따른 타입 결정 (수정)
int getCommaType(int length) {
  switch (length) {
    case 1: return 9;   // 1칸 쉼표 (10 패턴으로 감지됨)
    case 2: return 10;  // 2칸 쉼표 (01 10)
    case 3: return 11;  // 3칸 쉼표 (01 00 10)
    case 4: return 12;  // 4칸 쉼표 (01 00 00 10)
    case 6: return 13;  // 6칸 쉼표
    case 8: return 14;  // 8칸 쉼표
    default:
      Serial.print("잘못된 쉼표 길이: ");
      Serial.println(length);
      return 0;
  }
}

// 1. 센서 읽기 함수 수정 (논리 반전)
void readIRSensors(bool sensorData[16][2]) {
  static unsigned long lastReadTime = 0;

  if (millis() - lastReadTime < 10) {
    delay(10 - (millis() - lastReadTime));
  }

  for (int slot = 0; slot < 16; slot++) {
    // digitalRead() 결과를 반전 (LOW=감지됨=1, HIGH=감지안됨=0)
    bool left1 = !digitalRead(irPins[slot * 2]);  // 반전!
    delay(1);
    bool left2 = !digitalRead(irPins[slot * 2]);       // 반전!
    bool right1 = !digitalRead(irPins[slot * 2 + 1]);  // 반전!
    delay(1);
    bool right2 = !digitalRead(irPins[slot * 2 + 1]);  // 반전!

    sensorData[slot][0] = (left1 == left2) ? left1 : sensorData[slot][0];
    sensorData[slot][1] = (right1 == right2) ? right1 : sensorData[slot][1];
  }

  lastReadTime = millis();
}

// 센서 데이터 출력 (디버깅용)
void printSensorData(bool sensorData[16][2]) {
#if DEBUG_LEVEL >= 1
  Serial.print("센서: ");
  for (int slot = 0; slot < 16; slot++) {
    Serial.print(sensorData[slot][0]);
    Serial.print(sensorData[slot][1]);
    Serial.print(" ");
  }
  Serial.println();
#endif
}
// 카드 간 공백 검증 함수 (새로 추가)
// 완전히 새로운 방향적 검증 함수

// 특정 슬롯 이후에 카드가 있는지 확인하는 도우미 함수
bool hasCardAfter(bool sensorData[16][2], int fromSlot) {
  for (int slot = fromSlot + 1; slot < 16; slot++) {
    bool left = sensorData[slot][0];
    bool right = sensorData[slot][1];

    if (left || right) {  // 어떤 센서든 감지되면 카드 존재
      return true;
    }
  }
  return false;
}
// 카드 인식 메인 함수 (개선됨)
// 패턴 검증 함수 수정
// 패턴 검증 함수 간소화
bool validateCardPattern(bool sensorData[16][2]) {
  for (int slot = 0; slot < 16; slot++) {
    bool left = sensorData[slot][0];
    bool right = sensorData[slot][1];

    // 01 패턴 검증 (긴 카드 시작)
    if (!left && right) {
      bool foundEnd = false;
      for (int i = slot + 1; i < 16; i++) {
        if (sensorData[i][0] && sensorData[i][1]) {  // 11 = 카드 끝
          foundEnd = true;
          break;
        }
        if (!sensorData[i][0] && sensorData[i][1]) {  // 01 = 잘못된 패턴
          Serial.print("잘못된 패턴: 긴 카드 중간에 새로운 시작(01) 발견 at slot ");
          Serial.println(i);
          return false;
        }
        if (sensorData[i][0] && !sensorData[i][1]) {  // 10 = 잘못된 패턴
          Serial.print("잘못된 패턴: 긴 카드 중간에 쉼표(10) 발견 at slot ");
          Serial.println(i);
          return false;
        }
        // 00은 정상 (카드 중간)
      }
      if (!foundEnd) {
        Serial.print("긴 카드의 끝(11)을 찾을 수 없음. 시작 위치: ");
        Serial.println(slot);
        return false;
      }
    }

    // 10 패턴은 간단하게 처리 (검증 로직 최소화)
    // recognizeCards에서 실제 길이 판단
  }
  return true;
}

// 카드 인식 로직 수정
// 카드 배치 유효성 검사 함수 (새로 추가)
bool validateCardPlacement() {
  if (cardCount == 0) {
    return true;  // 카드가 없으면 유효
  }

  // 첫 번째 카드가 0번 슬롯에서 시작하는지 확인
  if (detectedCards[0].startSlot != 0) {
    Serial.print("오류: 첫 번째 카드가 0번 슬롯에서 시작하지 않음. 시작 슬롯: ");
    Serial.println(detectedCards[0].startSlot);
    return false;
  }

  // 카드들이 연속적으로 배치되어 있는지 확인
  for (int i = 0; i < cardCount - 1; i++) {
    int currentEnd = detectedCards[i].startSlot + detectedCards[i].length - 1;
    int nextStart = detectedCards[i + 1].startSlot;

    if (currentEnd + 1 != nextStart) {
      Serial.print("오류: 카드 ");
      Serial.print(i + 1);
      Serial.print("과 카드 ");
      Serial.print(i + 2);
      Serial.print(" 사이에 공백 존재. 현재 카드 끝: ");
      Serial.print(currentEnd);
      Serial.print(", 다음 카드 시작: ");
      Serial.println(nextStart);
      return false;
    }
  }

  return true;
}

// recognizeCards 함수 수정
// 카드 인식 로직 수정
void recognizeCards(bool sensorData[16][2]) {
  cardCount = 0;

  // 간단한 패턴 검증만 수행
  // if (!validateCardPattern(sensorData)) {
  //   Serial.println("카드 패턴 오류로 인식 중단");
  //   return;
  // }

  int currentSlot = 0;

  while (currentSlot < 16) {
    bool left = sensorData[currentSlot][0];
    bool right = sensorData[currentSlot][1];

    if (left && right) {
      // 11 - 1칸 카드
      addCard(currentSlot, 1, 1);
      currentSlot++;
    } else if (!left && right) {
      // 01 - 쉼표 또는 박자 카드 시작
      int endSlot = findEndPattern(sensorData, currentSlot);
      if (endSlot > 0) {
        int length = endSlot - currentSlot + 1;
        bool isComma = isCommaCard(sensorData, currentSlot, endSlot);
        
        if (isComma) {
          // 쉼표 카드
          int commaType = getCommaType(length);
          if (commaType > 0) {
            addCard(currentSlot, length, commaType);
            currentSlot += length;
          } else {
            currentSlot++;
          }
        } else {
          // 박자 카드
          int cardType = getCardType(length);
          if (cardType > 0) {
            addCard(currentSlot, length, cardType);
            currentSlot += length;
          } else {
            currentSlot++;
          }
        }
      } else {
        currentSlot++;
      }
    } else if (left && !right) {
      // 10 - 1칸 쉼표
      addCard(currentSlot, 1, 9);
      currentSlot++;
    } else if (!left && !right) {
      // 00 - 빈 공간 처리
      if (hasCardAfter(sensorData, currentSlot)) {
        // 뒤에 카드가 있으면 잘못된 공백
        Serial.print("오류: 잘못된 공백 패턴 감지. 슬롯 ");
        Serial.print(currentSlot);
        Serial.println("에서 인식 중단.");
        cardCount = 0;
        return;
      } else {
        // 뒤에 카드가 없으면 우측 빈 공간으로 간주하고 종료
        Serial.print("우측 빈 공간 감지. 슬롯 ");
        Serial.print(currentSlot);
        Serial.println("에서 인식 완료.");
        break;
      }
    }
  }

  // 카드 배치 유효성 검사
  if (!validateCardPlacement()) {
    Serial.println("카드 배치 오류로 인식 중단");
    cardCount = 0;
    return;
  }

  printDetectedCards();
}
// 3. 긴 카드 끝 찾기 함수 수정
int findCardEnd(bool sensorData[16][2], int startSlot) {
  for (int i = startSlot + 1; i < 16; i++) {
    bool left = sensorData[i][0];
    bool right = sensorData[i][1];

    if (left && right) {
      // 11 - 카드 끝 발견
      return i - startSlot + 1;
    } else if (!left && !right) {
      // 00 - 카드 중간 (계속 진행)
      continue;
    } else {
      // 01 또는 10 - 잘못된 패턴
      Serial.print("카드 중간에 잘못된 패턴 발견: ");
      Serial.print(left);
      Serial.print(right);
      Serial.print(" at slot ");
      Serial.println(i);
      return -1;
    }
  }

  Serial.println("카드 끝(11)을 찾지 못했습니다.");
  return -1;
}

// 01로 시작하는 패턴의 끝을 찾는 함수 (새로 추가)
int findEndPattern(bool sensorData[16][2], int startSlot) {
  for (int i = startSlot + 1; i < 16; i++) {
    bool left = sensorData[i][0];
    bool right = sensorData[i][1];

    if (left && right) {
      // 11 - 박자 카드 끝
      return i;
    } else if (left && !right) {
      // 10 - 쉼표 카드 끝
      return i;
    } else if (!left && !right) {
      // 00 - 중간 부분, 계속 진행
      continue;
    } else if (!left && right) {
      // 01 - 새로운 시작 패턴 (오류)
      Serial.print("01로 시작한 카드 중간에 새로운 01 패턴 발견 at slot ");
      Serial.println(i);
      return -1;
    }
  }

  Serial.println("01로 시작한 카드의 끝(11 또는 10)을 찾지 못했습니다.");
  return -1;
}
// 카드 길이에 따른 타입 결정
int getCardType(int length) {
  switch (length) {
    case 2: return 2;
    case 3: return 3;
    case 4: return 4;
    case 6: return 6;
    case 8: return 8;
    default:
      Serial.print("잘못된 카드 길이: ");
      Serial.println(length);
      return 0;  // 잘못된 길이
  }
}

// 카드 정보 추가 (안전성 검사 포함)
void addCard(int startSlot, int length, int type) {
  if (cardCount >= 16) {
    Serial.println("카드 배열 오버플로우!");
    return;
  }

  if (startSlot + length > 16) {
    Serial.print("카드가 슬롯 범위를 초과: 시작=");
    Serial.print(startSlot);
    Serial.print(", 길이=");
    Serial.print(length);
    Serial.print(", 끝=");
    Serial.println(startSlot + length - 1);
    return;
  }

  detectedCards[cardCount].startSlot = startSlot;
  detectedCards[cardCount].length = length;
  detectedCards[cardCount].type = type;

  // 색상 할당
  if (type == 9) {
    detectedCards[cardCount].color = cardColors[6];  // 쉼표 카드는 흰색
  } else if (type >= 1 && type <= 8) {
    int colorIndex = 0;
    switch (type) {
      case 1: colorIndex = 0; break;  // 노랑
      case 2: colorIndex = 1; break;  // 파랑
      case 3: colorIndex = 2; break;  // 주황
      case 4: colorIndex = 3; break;  // 초록
      case 6: colorIndex = 4; break;  // 분홍
      case 8: colorIndex = 5; break;  // 빨강
    }
    detectedCards[cardCount].color = cardColors[colorIndex];
  }

  cardCount++;
}

// 각 슬롯에 색상 할당
void assignSlotColors() {
  // 모든 슬롯을 검은색으로 초기화
  for (int i = 0; i < 16; i++) {
    slotColors[i] = CRGB::Black;
  }

  // 인식된 각 카드의 색상을 해당 슬롯들에 할당
  for (int i = 0; i < cardCount; i++) {
    Card card = detectedCards[i];
    for (int j = 0; j < card.length; j++) {
      int slotIndex = card.startSlot + j;
      if (slotIndex < 16) {
        slotColors[slotIndex] = card.color;
      }
    }
  }
}

// 16박자 슬라이드 애니메이션
// 새로운 애니메이션 함수 (부저 동기화)
void displaySlideAnimation() {
  // 모든 LED 끄기, 부저 끄기
  clearLEDs();
  digitalWrite(BUZZER_PIN, LOW);

  bool buzzerOn = false;  // 부저 상태 추적

  for (int cardIndex = 0; cardIndex < cardCount; cardIndex++) {
    Card currentCard = detectedCards[cardIndex];

    if (currentCard.type >= 9) {
      // 쉼표인 경우: 각 슬롯마다 0.5초씩 쉬기 (LED 안 켜짐, 부저 끄기)
      if (buzzerOn) {
        digitalWrite(BUZZER_PIN, LOW);
        buzzerOn = false;
      }

      for (int slot = 0; slot < currentCard.length; slot++) {
        delay(100);  // 0.5초 쉼
      }
    } else {
      // 카드인 경우: 각 슬롯마다 0.2초씩 LED 켜기 (누적)
      if (!buzzerOn) {
        digitalWrite(BUZZER_PIN, HIGH);  // 카드 시작할 때 부저 켜기
        buzzerOn = true;
      }

      for (int slot = 0; slot < currentCard.length; slot++) {
        int ledIndex = currentCard.startSlot + slot;
        if (ledIndex < NUM_LEDS) {
          // 현재 LED를 켜기 (이전 LED들은 그대로 유지)
          leds[ledIndex] = currentCard.color;
          FastLED.show();
          delay(100);  // 0.2초
        }
      }
    }

    // 카드/쉼표가 끝난 후 0.2초 쉼 (마지막 카드가 아닌 경우)
    if (cardIndex < cardCount - 1) {
      // 카드 사이 쉼표 구간에서는 부저 끄기
      if (buzzerOn) {
        digitalWrite(BUZZER_PIN, LOW);
        buzzerOn = false;
      }
      delay(100);  // 0.2초 쉼 (LED는 그대로 유지)
    }
  }

  // 애니메이션 완료 후 부저 끄기
  digitalWrite(BUZZER_PIN, LOW);
  buzzerOn = false;

  // LED는 켜진 상태로 유지
  clearLEDs();
}

// 인식된 카드 출력 (개선됨)
void printDetectedCards() {
  Serial.print("총 ");
  Serial.print(cardCount);
  Serial.println("개 카드/쉼표 인식됨");

  for (int i = 0; i < cardCount; i++) {
    Serial.print("아이템 ");
    Serial.print(i + 1);
    Serial.print(": ");
    Serial.print(detectedCards[i].startSlot);
    Serial.print("번 슬롯부터 ");
    Serial.print(detectedCards[i].length);
    Serial.print("칸, 타입: ");

    // 타입별 명확한 분류
    switch (detectedCards[i].type) {
      case 1:
      case 2:
      case 3:
      case 4:
      case 6:
      case 8:
        Serial.print(detectedCards[i].type);
        Serial.println("칸 카드");
        break;
      case 9:
        Serial.println("1칸 쉼표");
        break;
      case 10:
        Serial.println("2칸 쉼표");
        break;
      case 11:
        Serial.println("3칸 쉼표");
        break;
      case 12:
        Serial.println("4칸 쉼표");
        break;
      case 13:
        Serial.println("6칸 쉼표");
        break;
      case 14:
        Serial.println("8칸 쉼표");
        break;
      default:
        Serial.print("알 수 없는 타입 ");
        Serial.println(detectedCards[i].type);
    }
  }
  Serial.println();
}

// LED 초기화
void clearLEDs() {
  for (int i = 0; i < NUM_LEDS; i++) {
    leds[i] = CRGB::Black;
  }
  FastLED.show();
}