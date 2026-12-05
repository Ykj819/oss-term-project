<p align="center">
  <img src="Export/Textures/Title/T_Title_Logo.png" alt="CUTEY SOUL" width="600">
</p>

<p align="center">
  <b>CUTEY SOUL</b> — 귀엽지만 만만하지 않은 소울라이크 액션 게임<br>
  Unreal Engine 5.8 · C++ · Ver 1.0.1
</p>

---

## 소개

**CUTEY SOUL**은 부드럽고 귀여운 스타일라이즈드 세계에서 펼쳐지는 소울라이크 액션 게임입니다.
플레이어는 나무 검을 든 기사가 되어 인형 같은 적들과 네 명의 보스를 쓰러뜨리고, 마지막 보스인
**화가(The Painter)** 를 물리쳐 "현실 세계"로 돌아가야 합니다.

- 화톳불(Bonfire)에서 휴식하면 저장되고, 대신 적이 되살아납니다.
- 죽으면 소울을 그 자리에 떨어뜨리고, 다시 가서 주워야 합니다.
- 모든 UI(타이틀, HUD, 메뉴, 숫자)는 **직접 손으로 그린 그림**으로 만들었습니다.

> 스크린샷 자리: 아래 이미지 경로에 캡처를 넣어 주세요 (`Docs/Screenshots/`).

<p align="center">
  <img src="Docs/Screenshots/title.png" alt="타이틀 화면" width="80%">
</p>

---

## 주요 기능

### 전투
- 약공격 / 강공격(Shift + 좌클릭), 스태미나 소모
- 막기(우클릭)와 **퍼펙트 가드**, 가드 브레이크
- 구르기 회피(무적 시간), 락온(Q)
- 물약 4개, 1개당 최대 체력의 60% 회복 (화톳불에서 충전)
- 타격 이펙트, 히트스톱, 카메라 흔들림, 무기 궤적

### 성장과 저장
- 적을 쓰러뜨려 얻은 소울로 **불 소녀(FireGirl)** 에게서 레벨업 (Vigor / Endurance / Strength)
- 화톳불 휴식 시 자동 저장, 메인 화톳불로 빠른 이동
- 죽으면 마지막 화톳불에서 부활, 떨어뜨린 소울 회수

### 적과 보스
| 보스 | 특징 |
|---|---|
| **Fishman** | 내려찍기, 점프 강타, 짓밟기. 2페이즈에 비가 내림 |
| **Great Grey Wolf** | 빠른 할퀴기 연속 공격, 눈보라 |
| **Crimson Grove** (7m 나무) | 제자리에서 뿌리 가시와 낙엽 폭풍 |
| **The Painter** (최종 보스) | 거대한 무기를 소환(검 휩쓸기·검의 비·창·도끼·화살), 가까이 가면 뒤로 크게 도약 |

일반 적: 곰·토끼 인형 근접병, 원거리병, 방패병, 늑대, 플레이어에게 달라붙는 거머리 등

<p align="center">
  <img src="Docs/Screenshots/combat.png" alt="전투" width="49%">
  <img src="Docs/Screenshots/boss.png" alt="보스전" width="49%">
</p>

### 손그림 UI
- 체력 / 스태미나 바, 데미지 지연바, 물약 슬롯, 소울, 상호작용 프롬프트
- 적 머리 위 체력바, 보스 이름과 체력바
- YOU DIED / GREAT ENEMY FELLED / PAINTER IS SLAYED 배너
- 일시정지 메뉴, 설정(UI 크기·볼륨·마우스 감도), 레벨업 메뉴
- 손으로 그린 숫자 글리프(0–9, `.` `%` `+` `x` `/`)로 모든 수치 표시

<p align="center">
  <img src="Docs/Screenshots/hud.png" alt="HUD" width="49%">
  <img src="Docs/Screenshots/menu.png" alt="메뉴" width="49%">
</p>

### 월드와 사운드
- 스타일라이즈드 숲, 동굴 터널, 화톳불, 보스 안개문
- 지형별 발소리(풀·흙·돌·눈·낙엽), 동굴 잔향, 앰비언스, 보스 음악

<p align="center">
  <img src="Docs/Screenshots/world.png" alt="월드" width="80%">
</p>

---

## 조작법

| 키 | 동작 |
|---|---|
| W A S D | 이동 |
| 마우스 | 카메라 |
| Shift (누르고 있기) | 달리기 |
| 좌클릭 | 약공격 |
| Shift + 좌클릭 | 강공격 |
| 우클릭 (누르고 있기) | 막기 |
| Space | 구르기 |
| Q | 락온 |
| E | 상호작용 (화톳불, NPC) / 거머리 떼어내기(연타) |
| R | 물약 마시기 |
| Esc / P | 일시정지 메뉴 |

---

## 실행 방법

1. **Unreal Engine 5.8** 과 **Visual Studio 2022**(C++ 게임 개발 워크로드)를 설치합니다.
2. `Oss_TermProject.uproject` 를 우클릭 → **Generate Visual Studio project files**.
3. `Oss_TermProject.uproject` 를 더블클릭해 에디터를 엽니다 (처음엔 C++ 모듈 빌드를 묻습니다 → **Yes**).
4. 메인 맵 `/Game/ThirdPerson/Lvl_ThirdPerson` 에서 **▶ Play**.

명령줄 빌드:
```
"<UE_5.8>\Engine\Build\BatchFiles\Build.bat" Oss_TermProjectEditor Win64 Development -Project="<경로>\Oss_TermProject.uproject" -WaitMutex
```

---

## 기술 구성

- **게임플레이**: 전부 C++ (`Source/Oss_TermProject`)
  - 플레이어: 전투·스태미나·락온·구르기·물약·저장/부활 (`Oss_TermProjectCharacter`)
  - 적 AI와 보스 4종 (`EnemyCharacter`, `FishmanBoss`, `WolfBoss`, `TreeBoss`, `LastBoss`)
  - 저장: `USoulsSaveGame`, 보스 진행: `UBossProgressSubsystem`
- **UI**: Slate를 코드로 구성, 손그림 텍스처는 `HandDrawnUI` 로 이미지·숫자·바·버튼으로 사용
- **애니메이션**: Blender에서 Python으로 생성한 절차적 마네킹 애니메이션
  (해석적 2본 IK, Viterbi로 손목 비틀림 최소화) → FBX → UE 임포트
- **에셋 파이프라인**: Blender 스크립트(나무·바위·소품·캐릭터 메시·텍스처) + UE Python 임포트 스크립트(`Tools/`)
- **사운드**: numpy로 합성한 발소리·전투음·앰비언스(`Export/Sounds/`), 스펙트로그램으로 검수

### 폴더 구조
```
Source/Oss_TermProject/   C++ 게임 코드
Content/                  UE 에셋
Tools/                    UE 에디터용 Python (임포트, 머티리얼 생성 등)
Export/Blender/           .blend 원본과 생성 스크립트 (scripts/)
Export/Textures/          생성/손그림 텍스처 원본
Export/Sounds/            사운드 생성 스크립트와 wav
```

---

## 제작

**SEOULTECH 23101197 유경준** — 오픈소스소프트웨어 텀 프로젝트

- 게임 디자인, 손그림 UI, 캐릭터 디자인: 유경준
- 타이틀 / 최종 보스 음악: Suno AI로 생성 (Made with Suno)
- 사용 엔진·도구: Unreal Engine 5.8, Blender 5.2, Tripo AI, Suno AI

---

## 참고 자료 / Reference

이 프로젝트에는 직접 작성하지 않은 코드·에셋과 AI 도구의 도움을 받은 부분이 포함되어 있습니다.

### 코드
- **Unreal Engine 5 Third Person C++ 템플릿** (Epic Games) — 프로젝트의 시작점.
  `Oss_TermProject.*`, `Oss_TermProjectCharacter.*`, `Oss_TermProjectGameMode.*`, `Oss_TermProjectPlayerController.*`
  는 템플릿 코드(이동·카메라·Enhanced Input 기본 구조)에서 출발해 전투, 저장, UI 등을 추가로 구현했습니다.
  `Source/Oss_TermProject/Variant_Combat`, `Variant_Platforming`, `Variant_SideScrolling` 은 템플릿에 포함된
  Epic Games의 예제 코드로, 직접 작성한 코드가 아닙니다.
- **Unreal Engine 5.8 API 및 엔진 소스** — https://dev.epicgames.com/documentation/en-us/unreal-engine
- **Blender Python API** — https://docs.blender.org/api/current/
- **AI 코딩 도구: Claude Code (Anthropic)** — C++ 게임플레이 코드, UE/Blender Python 스크립트(애니메이션·메시·
  텍스처·사운드 생성 파이프라인)를 Claude Code와 함께 작성했습니다. 게임 기획, 기능 요구사항, 테스트와 수정 방향은
  제작자가 결정했습니다.

### 에셋
- **Epic Games**: UE5 마네킹(SK_Mannequin, SKM_Manny/Quinn), 템플릿 기본 애니메이션, MoverExamples 플러그인의
  걷기/달리기 애니메이션, 엔진 기본 메시·머티리얼, 템플릿 레벨 구성 요소
- **Tripo AI**: 기사(HQ Knight), 최종 보스(화가) 원본 3D 모델 생성 — 이후 Blender에서 리깅·수정
- **Suno AI**: 타이틀 / 최종 보스 음악 생성
- **직접 제작**: 손그림 UI 전체, 캐릭터·보스 디자인, Blender 스크립트로 생성한 환경·캐릭터 메시, 텍스처,
  절차적 애니메이션, numpy로 합성한 효과음

---

## 라이선스

| 대상 | 라이선스 |
|---|---|
| 소스 코드 (`Source/`, `Tools/`, `Export/**/scripts/`) — 아래 Epic 템플릿 코드 제외 | MIT License ([LICENSE](LICENSE)) |
| Epic Games 템플릿 코드 (`Variant_*` 폴더, 템플릿에서 유래한 부분) | Unreal Engine EULA |
| 직접 제작한 아트 · 손그림 UI · 효과음 | CC BY-NC 4.0 © 유경준 |
| Unreal Engine 및 Epic Games 템플릿 애셋 (마네킹, 기본 애니메이션 등) | Unreal Engine EULA |
| 기사 / 최종 보스 원본 모델 | Tripo AI로 생성 (Tripo 이용약관) |
| 타이틀 / 최종 보스 음악 | Suno AI로 생성 (Suno 이용약관) |

---

## 스크린샷 목록 (TODO)

`Docs/Screenshots/` 폴더를 만들고 아래 이름으로 저장하면 위 이미지가 표시됩니다.

| 파일 | 찍을 장면 |
|---|---|
| `title.png` | 타이틀 화면 |
| `combat.png` | 일반 적과의 전투 (적 머리 위 체력바가 보이게) |
| `boss.png` | 보스전 (보스 이름·체력바, 소환 무기) |
| `hud.png` | 화톳불 앞 (REST 프롬프트, 물약, 소울) |
| `menu.png` | 일시정지 메뉴 또는 레벨업 메뉴 |
| `world.png` | 풍경 (숲, 동굴 터널 등) |

> 캡처 방법: Play 중 `~` 키로 콘솔을 열고 `HighResShot 1` 입력 → `Saved/Screenshots/WindowsEditor/` 에 PNG로 저장됩니다.
> UI까지 함께 찍으려면 Windows 캡처(Win + Shift + S)를 쓰세요 (HighResShot은 Slate UI가 빠질 수 있음).
