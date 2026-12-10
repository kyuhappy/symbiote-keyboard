# 심비오트 키보드 (Symbiote Keyboard, 가제)

Keychron Q6 (ANSI, 노브) 용 커스텀 QMK 펌웨어와 PC 스크립트.
흰 키보드 위를 주황색 젤리 한 덩어리가 살아 있는 것처럼 돌아다니고,
Claude Code 세션의 상태를 키보드 조명으로 보여 줍니다.

> 반투명한 유리 너머로 살아 있는 심비오트를 관찰하는 느낌.

![심비오트 시뮬레이션](docs/symbiote.gif)

*펌웨어 로직을 그대로 옮긴 시뮬레이션입니다 (실제 LED 위치 사용, `tools/render_gif.py`).
자유롭게 돌아다니기 → 키 입력 따라오기 → 노브로 끌기 → 노브로 찌르기 → 탈출 이벤트 순서.
실제 키보드에서는 LED 빛이 번져 더 부드럽게 보입니다.*

## 32번 효과 — 심비오트 (기본 조명)

- 흰 바탕 위 주황색 젤리 한 덩어리(가로 약 9~11키). 작은 덩어리 5개가 서로 붙어
  있는 메타볼이라 모양이 매번 달라지고, 각자 다른 무게의 스프링에 매달려 있어서
  움직이고 멈출 때마다 관성으로 출렁입니다.
- 곡선을 그리는 대각선으로 움직이며, 지나간 자리에 부드러운 잔상이 남습니다.
- 키보드 끝에 닿으면 벽에 눌려 납작하게 퍼졌다가 다시 돌아옵니다.
- 가끔 촉수(위족)를 쭉 뻗었다가 거둡니다.
- 키를 누르면 촉수를 먼저 뻗고 그 키로 달려옵니다. 4초 동안 입력이 없으면 얌전해지고,
  10분 동안 없으면 아주 느리게 움직입니다.
- 숫자패드 위 세션 키가 켜지면 관심을 보이며 다가가 촉수로 건드려 봅니다
  (승인 대기 키를 가장 좋아합니다).
- **탈출 이벤트**: 15~75분마다 아주 가끔, 방이 어두워지고 심비오트가 날뛰며 유리를
  들이받아 금이 가다가, 유리가 산산조각 나고, 번개를 맞고 나서 다시 얌전해집니다.
- **노브**: 돌리면 심비오트를 좌우로 끌어당기고, 누르면 콕 찔러서 가시가 돋습니다
  (가끔 화가 나서 탈출을 시도합니다). 다른 효과일 때는 원래대로 볼륨/음소거입니다.

## 다른 커스텀 효과

Keychron 기본 효과 뒤에 붙어서 번호가 25번부터입니다.

| 번호 | 이름 | 용도 |
|---|---|---|
| 25 | RIPPLE_OUT | 승인 대기 — 가운데서 퍼지는 진한 주황 링 |
| 26 | BLUE_RAIN | 작업 중 — 촘촘한 파란 빗줄기 |
| 27 | GREEN_SWEEP | 완료 — 왼쪽에서 오른쪽으로 흐르는 초록 물결 |
| 28 | WHITE_DIAG_RIPPLE | 알림 — 오른쪽 위에서 퍼지는 흰 물결 |
| 29 | IDLE_RAINDROP | 평상시 — 은은한 흰 일렁임 + 키 입력마다 주황 링 |
| 30 | WINE_GLASS | 사용량 — 사용량만큼 차오르는 붉은 와인 (speed = 높이) |
| 31 | ORANGE_WHITE_SPLIT | 평상시 — 주황/흰 대각선 분할 + 숫자패드를 돌아다니는 주황 키 |
| 32 | ORANGE_BLOB | 평상시 — 심비오트 |

이 밖에 모든 커스텀 효과 위에 덧그려지는 오버레이:
Ctrl+C/V 흰 링, Slack(흰색)/카카오톡(노란색) 알림 물결, 오류 시 빨간 깜박임,
작업 완료 불꽃놀이, 엔터 키 미니 폭죽, 야간 모드(23시~7시 어둡고 따뜻하게).

## 세션 키 (숫자패드 위 4개)

키 하나가 Claude 세션 하나를 보여 줍니다.
파란 숨쉬기 = 작업 중, 주황 깜박임 = 승인 대기, 초록 = 완료.
키를 누르면 Claude 데스크톱 앱에서 그 세션을 엽니다
(`claude://code/continue?session=local_<id>`).

키 1~4는 VIA로 F23 / F24 / F21 / F22 를 할당해 두고 PC 스크립트가 받아 처리합니다.
(VIA 동적 키맵은 EEPROM에 저장되어 keymap.c 보다 우선합니다.)

## 구성

```
firmware/keymap/   keymap.c, rgb_matrix_user.inc, rules.mk  (QMK 키맵)
firmware/bin/      빌드된 펌웨어 (keychron_q6_ansi_encoder_symbiote.bin)
pc/                Windows용 상태등 스크립트 (Python)
scripts/           build.sh, flash.sh
tools/             render_gif.py (README의 시뮬레이션 GIF 생성, Pillow 필요)
docs/              symbiote.gif
```

## 빌드와 플래시

1. [Keychron qmk_firmware](https://github.com/Keychron/qmk_firmware) 의 `2025q3` 브랜치와
   QMK 빌드 환경(Windows는 QMK MSYS)을 준비합니다.
2. `QMK_HOME=<qmk_firmware 경로> bash scripts/build.sh`
3. 키보드를 부트로더로 진입시킵니다: 케이블을 뽑고 Esc를 누른 채 다시 꽂거나,
   이 펌웨어가 이미 올라가 있으면 `py -I pc/enter_bootloader.py`.
4. `bash scripts/flash.sh` (dfu-util 필요, `DFU=` 로 경로 지정 가능)
5. 플래시하면 조명 설정이 초기화되므로 `py -I pc/set_default.py 32 255 144` 로
   심비오트를 기본 조명으로 저장합니다.

빌드된 .bin을 그대로 쓸 경우 3~5단계만 하면 됩니다. 펌웨어는 VID 0x3434 / PID 0x0161
(Q6 ANSI 노브 모델) 전용입니다. 다른 모델에 올리지 마세요.

## PC 상태등 (선택)

`pc/q6_status.py` 가 Claude Code 세션 상태를 읽어 키보드에 보여 줍니다.

- 필요: Windows, Python 3, `pip install hidapi`
- 실행: `pc/start.cmd` (시작 프로그램에 바로가기를 넣으면 로그인 시 자동 실행), 중지: `pc/stop.cmd`
- 세션 상태는 `~/.claude/stream-deck-status/<세션 id>.json` 파일에서 읽습니다.
  이 파일은 이 저장소에 없는 별도의 Claude Code 훅이 씁니다. 형식:
  `{"state": "working" | "waiting" | "done", "at": <epoch ms>, "seen": <bool>}`
- `pc/hook_error.py` 를 Claude Code의 `PostToolUseFailure` / `StopFailure` 훅으로
  등록하면 오류 때 키보드가 빨갛게 한 번 깜박입니다.
- 사용량(와인 잔)은 Elgato Stream Deck의 Agent Vitals 플러그인 캐시를 읽기만 합니다.
- Slack/카카오톡 알림 감지(`pc/notices.py`): 메시지 내용은 읽지 않습니다. Slack은
  윈도우 알림 DB에서 최신 알림의 숫자 id만, 카카오톡은 팝업 창의 클래스와 크기만 봅니다.

### PC → 키보드 명령 (VIA raw HID, `07 00 <cmd>`)

| cmd | 내용 |
|---|---|
| B0 'BOOT' | 부트로더 진입 (플래시용) |
| B1 <0/1> | 알림 물결 (0 Slack 흰색, 1 카카오톡 노란색) |
| B2 a b c d | 세션 키 1~4 상태 (0 없음, 1 작업, 2/4 승인 대기, 3 완료) |
| B5 | 오류 빨간 깜박임 |
| B6 | 불꽃놀이 |
| B7 <0/1> | 야간 모드 |
| B8 | 심비오트 탈출 이벤트 즉시 시작 |

주의: B0 명령은 PC의 어떤 프로그램이든 키보드를 부트로더(플래시 대기) 상태로 만들 수
있게 합니다. VIA 프로토콜 자체가 이미 PC 프로그램에 키보드 설정 변경을 허용하므로
위험이 크게 늘지는 않지만, 원하지 않으면 keymap.c 의 B0 처리를 지우고 빌드하세요.

### 알아 둘 점

- 상태등은 바뀐 값만 보내고 주기적으로 다시 보내지 않습니다. 짧은 간격의 반복 전송이
  일부 노트북의 USB 컨트롤러를 리셋시켜 허브에 연결된 장치가 모두 끊기는 일이 있었습니다.
- 키보드 EEPROM 저장(VIA `09 03`)은 `set_default.py` 처럼 의도적으로 한 번만 합니다.
  반복 저장은 플래시 수명을 줄입니다.
- 조명 계산은 모두 키보드 칩 안에서 하고, 키 스캔과 번갈아 실행되어 입력에 영향을 주지 않습니다.

## 라이선스

GPL-2.0-or-later. QMK / Keychron 펌웨어를 기반으로 합니다 (`LICENSE`).
