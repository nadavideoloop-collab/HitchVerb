# HitchVerb — Vintage Reverb Processor (Model 332-R)

원본 패널 이미지를 그대로 GUI로 사용하는 빈티지 리버브 플러그인입니다 (JUCE 8, VST3 / AU / Standalone).
노브 지시선, 회전형 노브 몸체, 토글 레버, VU 바늘만 실제로 움직이고 나머지는 원본 그림 그대로입니다.

## 컨트롤

| 패널 | 기능 |
|---|---|
| POWER (LINE / ON) | 아래 = ON. 위로 올리면 완전 바이패스, 파일럿 램프 꺼짐 |
| INPUT (NORM / DRY) | DRY = 리버브 입력만 끊음 (잔향 꼬리는 자연스럽게 사라짐) |
| FUNCTION | BYPASS / REVERB (클릭으로 전환) |
| PRE-DELAY | 0 – 150 ms |
| SIZE | Tiny · Room · Chamber · Hall · Cathedral · Ambient |
| EARLY / LATE | 초기 반사음 레벨 / 후기 잔향 레벨 |
| DIFFUSION / DAMPING | 확산도 / 고역 감쇠 |
| LOW CUT / HIGH CUT | 잔향 필터 20 Hz–1 kHz / 1–20 kHz |
| MIX | 0 % – 100 % WET (equal-power) |
| **H DRIVE** | 리버브 입력단 진공관식 비대칭 새츄레이션 (2배 오버샘플링, 최대 +30 dB) |
| **H DOUBLER** | 잔향에 걸리는 ADT식 더블링 — 흔들리는 4보이스 지연, 스테레오 교차 |
| DECAY (큰 다이얼) | 0.2 s – MAX(30 s), 다이얼 눈금에 맞춘 매핑 |
| 작은 널링 노브 | OUTPUT 레벨 −12 – +12 dB |
| METER | 출력 레벨 VU (기계식 바늘 관성) |

조작: 드래그(상하/좌우), 마우스 휠, 더블클릭 = 기본값. 드래그 중 값이 말풍선으로 표시됩니다.
창 크기는 우하단 모서리로 조절 (비율 고정, 765 px ~ 3061 px 원본 해상도).

## 사운드 엔진
프리딜레이 → 12탭 초기반사 + 4단 올패스 확산 → 8라인 FDN(Householder, 느린 wow 모듈레이션,
루프 내 댐핑·소프트 새츄레이션) → H Doubler → Low/High Cut → Mix.

## 빌드
필요: CMake 3.22+, C++17 컴파일러. JUCE 8.0.4는 자동 다운로드됩니다.

- **Windows**: Visual Studio 2022 설치 후 `build_windows.bat` 실행 →
  `build\HitchVerb_artefacts\Release\VST3\HitchVerb.vst3` 를 `C:\Program Files\Common Files\VST3\` 로 복사
- **macOS**: Xcode 설치 후 `./build_mac.sh` (VST3 + AU 빌드 후 자동 설치)
- **GitHub Actions**: 이 폴더를 GitHub 저장소에 올리면 `.github/workflows/build.yml` 이
  Windows / macOS / Linux 빌드를 만들어 Artifacts 로 올려줍니다.
- Linux: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target HitchVerb_VST3`

## 아트워크
`Assets/` 의 이미지는 원본 패널에서 만들었습니다 (`Tools/artwork/build_assets.py`):
지시선·VU 바늘·워터마크 제거, 타이틀 `HITCHVERB`, 라벨 `H DRIVE` / `H DOUBLER` 교체,
노브 지시선과 회전 몸체를 별도 스프라이트로 분리.
