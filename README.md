# 박자기 · 음표 카드로 만드는 16칸 리듬

음표와 쉼표 카드를 꽂고 초록 버튼을 누르면 카드 길이만큼 부저가 울리거나 쉰다. 카드 아래 LED는 지금까지 연주한 음표를 한 칸씩 쌓아 보여 준다.

[제작기 읽기](docs/blog-post.md) · [실물 사진과 연주 장면](docs/photos/README.md) · [시뮬레이터](docs/index.html) · [펌웨어](main_v1.cpp)

[![카드로 만든 리듬 · 분홍, 빨강, 노랑 두 장을 꽂은 박자기 소개 영상](docs/showcase/rhythm-cards.jpg)](https://youtu.be/0i5G0vA2rps)

**[▶ 박자기 소개 영상 · 1분 4초](https://youtu.be/0i5G0vA2rps)** · [00:13 센서 배선](https://youtu.be/0i5G0vA2rps?t=13) · [00:38 리듬 비교](https://youtu.be/0i5G0vA2rps?t=38) · [00:56 완성판 연주](https://youtu.be/0i5G0vA2rps?t=56)

| [회로·배선과 연주 과정 보기](https://youtu.be/bqHFL-Dfu_s) | [작동만 보기 · 9초](https://youtu.be/mOq2_5vbh_k) |
| :---: | :---: |
| [![박자기 내부 회로와 카드 배치별 연주 영상](https://i.ytimg.com/vi/bqHFL-Dfu_s/mqdefault.jpg)](https://youtu.be/bqHFL-Dfu_s) | [![완성한 박자기의 LED와 부저 작동 영상](https://i.ytimg.com/vi/mOq2_5vbh_k/mqdefault.jpg)](https://youtu.be/mOq2_5vbh_k) |

## 직접 들어 보기

1. [시뮬레이터 HTML](docs/index.html)을 내려받아 브라우저에서 연다. 연주에는 이 파일 하나면 된다.
2. **12월 16일** 배치에서 **재생**을 누른다. 마지막 두 음이 짧게 나뉘어 들린다.
3. **파랑 한 장으로 교체**를 골라 다시 재생한다. 마지막 두 칸이 한 음으로 이어지고 연주 시간은 1.8초가 된다.

[![박자기 시뮬레이터에서 6칸, 8칸, 1칸, 1칸 음표와 세 번의 간격을 표시한 화면](docs/simulator.png)](docs/index.html)

시뮬레이터는 **음표 한 칸, 쉼표 한 칸, 카드 사이 간격을 각각 0.1초**로 고정한다. 소리는 브라우저에서 합성하며, 센서 판독과 통신에 걸리는 시간은 포함하지 않는다. [작동 영상](https://youtu.be/mOq2_5vbh_k)에서 실제 부저 소리와 비교해 볼 수 있다.

## 회로와 연주 장면 찾아보기

[![초록 버튼과 4·6·3·2칸 음표 카드 아래로 네 가지 색의 LED가 켜진 박자기](docs/showcase/sequence.jpg)](https://youtu.be/bqHFL-Dfu_s?t=138)

*10월 4일 연주 장면. 4 + 6 + 3 + 2로 열다섯 칸을 채웠다. 마지막 한 칸은 비어 있어 LED도 거기서 멈춘다. 사진을 누르면 이 장면을 볼 수 있다.*

[회로·배선과 연주 과정](https://youtu.be/bqHFL-Dfu_s)은 2026년 촬영본 여섯 편을 시간순으로 이은 영상이다. 아래에서 시작 시각을 누르면 해당 장면이 열린다.

| 시작 | 촬영일 | 장면 |
| ---: | --- | --- |
| [00:00](https://youtu.be/bqHFL-Dfu_s) | 9월 29일 | 케이스 안쪽에서 앞면으로 돌아와 카드 꽂기 |
| [01:07](https://youtu.be/bqHFL-Dfu_s?t=67) | 10월 4일 | 센서 뒷면과 제어 보드를 잇는 배선 |
| [01:20](https://youtu.be/bqHFL-Dfu_s?t=80) | 10월 4일 | 카드 길이와 위치를 바꿔 가며 연주 |
| [02:49](https://youtu.be/bqHFL-Dfu_s?t=169) | 10월 29일 | 분홍 6칸, 초록 4칸, 파랑 2칸, 초록 4칸 |
| [03:00](https://youtu.be/bqHFL-Dfu_s?t=180) | 10월 29일 | 노란 한 칸 음표 11장 반복 |
| [03:12](https://youtu.be/bqHFL-Dfu_s?t=192) | 12월 16일 | 분홍 6칸, 빨강 8칸, 노랑 1칸 두 장 |

10월과 12월에 같은 길이의 카드를 연주하는 속도가 달라진 과정은 [제작기](docs/blog-post.md)에 정리했다.

## 카드와 센서

| 카드를 빼면 보이는 센서 | 두 번째 음표를 꽂는 순간 |
| :---: | :---: |
| [![흰 테두리 안의 센서 열과 왼쪽 초록 버튼](docs/showcase/sensor-bed.jpg)](docs/showcase/sensor-bed.jpg) | [![네 칸 음표 바로 옆에 분홍 여섯 칸 음표를 꽂는 손](docs/showcase/insertion.jpg)](docs/showcase/insertion.jpg) |

왼쪽 첫 칸부터 빈틈없이 채운다. 버튼을 한 번 더 누르면 읽기나 연주를 중단한다. 시리얼 모니터의 **9600 baud, 소문자 `a`**도 같은 기능을 한다.

| 길이 | 음표 감지값 | 쉼표 감지값 | 음표 LED |
| ---: | --- | --- | --- |
| 1칸 | `11` | `10` | 노랑 |
| 2칸 | `01 11` | `00 10` | 파랑 |
| 3칸 | `01 00 11` | `10 00 10` | 주황 |
| 4칸 | `01 00 00 11` | `10 00 00 10` | 초록 |
| 6칸 | `01 00 00 00 00 11` | `10 00 00 00 00 10` | 분홍 |
| 8칸 | `01 00 00 00 00 00 00 11` | `10 00 00 00 00 00 00 10` | 빨강 |

두 숫자는 왼쪽·오른쪽 순서다. 시뮬레이터에 입력할 때는 **`Sensors (L/R)`의 감지값**을 쓴다. LOW를 1로 변환한 값이다. 0.5초마다 찍히는 `RAW`는 전기 신호 그대로 LOW가 0이므로 숫자가 반대로 보인다.

전체 32개 센서를 10ms 간격으로 읽고 네 번 연속 일치하면 배치를 확정한다. 1.5초 안에 안정되지 않거나 중간에 해석할 수 없는 구간이 있으면 재생하지 않는다. 마지막 카드 뒤의 빈칸은 버린다. 쉼표를 여러 방식으로 나눌 수 있으면 남은 카드까지 유효한 가장 긴 쉼표를 먼저 고른다.

## 배선

| 장치 | Arduino Mega 2560 연결 | 동작 |
| --- | --- | --- |
| 첫 번째 칸 | 왼쪽 D34 · 오른쪽 D3 | IR 센서 두 개, LOW 감지 |
| 두 번째 칸 | D4 · D5 | 센서 32개 모두 내부 풀업 |
| 세 번째 칸 | **D39 · D38** | 왼쪽이 39, 오른쪽이 38 |
| 네 번째~열여섯 번째 칸 | D8 · D9부터 D32 · D33까지 두 개씩 | D2·D6·D7은 비워 둔다 |
| WS2812B 16개 | D35 → DIN | GRB 순서, 밝기 50/255 |
| 시작·중단 버튼 | D36 ↔ 버튼 ↔ GND | 내부 풀업, 30ms 디바운스 |
| 능동 부저 제어 | D37 → 구동 입력 | HIGH일 때 소리 켜짐 |

표는 [현재 소스](main_v1.cpp)의 신호선 기준이다. 센서와 부저의 전원 사양은 사용 모듈에 맞춘다. 칸 번호는 왼쪽부터 1~16으로 표시했다. 펌웨어의 `start`는 0부터 센다.

## 빌드와 시험

Arduino AVR Boards와 FastLED를 설치한다. `setup()`과 `loop()`는 [main_v1.cpp](main_v1.cpp)에 있다. 루트의 `test_v*.cpp`와 `0.1 초.cpp`는 제작 과정에서 남긴 별도 버전이라 함께 컴파일하면 함수가 중복된다. PowerShell에서 현재 파일만 복사해 빌드한다.

```powershell
New-Item -ItemType Directory -Force .build/main_v1 | Out-Null
Set-Content -Encoding ascii .build/main_v1/main_v1.ino '// Entry points are in main_v1.cpp.'
Copy-Item main_v1.cpp .build/main_v1/main_v1.cpp
arduino-cli compile --fqbn arduino:avr:mega .build/main_v1
```

2026년 12월 17일에 Arduino CLI 1.2.0, Arduino AVR Boards 1.8.6, FastLED 3.9.20으로 컴파일했다. 플래시 9,078바이트, 전역 RAM 481바이트를 사용했다. 이번 확인 범위는 빌드와 모의 시험이다.

| 시험 | 확인한 내용 |
| --- | --- |
| [C++ 모의 시험](tests/main_v1_test.cpp) | 앞 8칸의 65,536가지 입력, 센서 안정화, 시리얼·버튼, 12월 연주의 부저·LED 시점 |
| [시뮬레이터 시험](tests/docs_test.js) | 앞 8칸의 65,536가지 입력, 정상 배치 여섯 가지, 100ms 간격, 재생·중단·편집 |

호스트에 C++ 컴파일러와 Node.js가 있으면 아래 명령으로 시험한다. Visual Studio용 명령은 [결선·동작 안내](docs/index.html#build)에 있다.

```sh
mkdir -p .build
g++ -std=c++11 -Wall -Wextra -Werror -I tests/stubs tests/main_v1_test.cpp -o .build/main_v1_test
.build/main_v1_test
node tests/docs_test.js
```

[초기 코드 분석과 개발 기록](docs/engineering-notes.html) · [9월 28일 실기 로그](docs/debug-2026-09-28.md) · [제작 사진](docs/photos/README.md)
