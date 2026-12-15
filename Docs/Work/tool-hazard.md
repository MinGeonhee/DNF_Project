# 작업: tool-hazard

- 브랜치: `bj/feature/tool-simulation` (기존 브랜치 이어서 사용). 작업 폴더: `DNF_Project`
- 목표: 원작 경고 장판 텍스처를 NPK에서 뽑아, Simulation 탭에서 SharedLib 장판 판정 모양 위에 **바닥처럼 눌러(기울여)** 그리고, 그림 테두리와 판정 테두리가 맞는지 확인한다. 결과로 "텍스처 → 프리셋 크기" 대응표를 남긴다.
- 관련 문서: `Docs/Work/tool-npk.md`(NPK 읽기, ooz), `Docs/Tool/Packer/PACKER_TOOL.md`, `Docs/FORMAT.md` 1절(sprite.json), `Docs/Tool/Simulation/SIMULATION_TOOL.md`, `SharedLib/Public/FloorSpace.h`·`HazardShape.h`·`HazardData.h`·`CHazardTable.h`
- 리소스 위치: 사용자 `C:\Users\PC\Desktop\DnFResource\ImagePacks2`. 이름 색인은 같은 폴더의 `_NameIndex/README.md`, `npk_img_index.tsv`
- 선행 조건
  - 1단계: 없음. ooz는 `Library/ooz/`에 배치됨 (2026-12-15 사용자)
  - 2단계부터: SharedLib C1·C2(장판 모양 판정, 프리셋 표, 시간 단계)가 `bj/develop`에 머지된 뒤. 머지는 사용자가 한다. 2단계 시작할 때 `git merge bj/develop`부터 하고, 머지 전이면 멈추고 보고한다

## 진행 상태

| 단계 | 내용 | 상태 |
|---|---|---|
| 1 | 뜯기: Packer 탭으로 장판 IMG를 sprite.json + PNG로 내보내고 Animation 탭에서 확인. Ver5 첫 실전 검증 | 완료 (2026-12-15). 21개 전부 성공, 코드 변경 없음. 아래 "1단계 결과" |
| 2 | 미리보기: Simulation 탭 "장판" 창. 프리셋을 골라 텍스처를 바닥처럼 눌러 그리기 (회전, 세로 k배), 진행도에 따라 프레임 넘김 | 완료 (2026-12-15, Debug·Release 빌드). 판정 외곽선도 같이 넣음. 화면 확인은 사용자 (확인 목록 2·4·5·8) |
| 3 | 판정 겹쳐 보기: 판정 외곽선, 더미 판정 색, 텍스처 크기 대응표 기록 | 외곽선(2단계)·더미 색(4단계) 완료. 대응표만 남음 (사용자가 화면에서 맞춘 값 필요) |
| 4 | 방 연결: 장판 표를 방·보스에 넘기고, 시간표에 장판 생성 액션, 방 이벤트 `HAZARD_SPAWNED`/`HAZARD_CANCELLED`로 그리기·판정 | 완료 (2026-12-15, Debug·Release 빌드). 더미 판정 색 포함. 실행·화면 확인은 사용자 (확인 목록 3·6·7·9~13) |
| 5 | 추적 장판 + 마름모 연출 (SharedLib D1): 추적 원이 대상을 따라가다 고정, 마름모가 충돌 틱에 도착 | 완료 (2026-12-15, Debug·Release 빌드). `bf71f96`(D1~D3)만 작업 브랜치에 머지. 확인 14~17 Claude 확인 |
| 6 | 줍기 물체 + 피우 기믹 (SharedLib D2·D3): 구슬 그리기, 더미 줍기 신청, 게이지·둔화 이벤트 표시 | 완료 (2026-12-15, Debug·Release 빌드). 확인 18~22 Claude 확인 |

단계마다 멈추고 보고한다 (CLAUDE.md 5절).

## 가정·범위

- **작성 권한**: 코드는 DNF_Tool뿐. SharedLib는 리뷰만 한다 (`SHARED.md` 1절). SharedLib에 필요한 것은 아래 "SharedLib 요청"으로 남긴다.
- **계산은 SharedLib만 한다.** 판정(`Is_OverlapHazard`, `Is_HitByHazard`), 시간 단계(`Get_HazardPhase`), 모양 만들기(`Make_LineRect`, `Make_Sector`, 3단계 이후 `Build_HazardGeometry`)는 부르기만 한다. 툴은 그리기 변환(행렬)과 표시만 한다.
- **원작 리소스는 커밋하지 않는다.** 출력 폴더는 `Resource/Effect/Hazard/`. 지금 `.gitignore`는 `Resource/Character/`, `Resource/Avatar/`만 무시한다. `Resource/Effect/` 무시 줄 추가는 **사용자 승인 후** 한다 (승인 전에는 출력만 하고 `git add`하지 않는다).
- **스프라이트 렌더러**: `CToolSpriteRenderer`는 Animation·Character 탭이 각자 소유한다. ~~Simulation 탭도 같은 방식으로 하나 소유한다~~
  - **변경 (2026-12-15, 2단계)**: Simulation 장면은 격자·질의를 ImGui `ImDrawList`로 불투명하게 덮어 그린다. 렌더러(백버퍼)로 그리면 장판이 격자 밑에 깔려 안 보인다. 그래서 장판 텍스처는 같은 층에 `ImDrawList::AddImageQuad`(사각형 네 점 + UV)로 그린다. 변환 행렬은 아래 2단계 그대로이고, 네 모서리만 화면 좌표로 바꿔 넘긴다. 시트 읽기는 `CAnimSpriteSet`을 재사용한다 (새 파일·vcxproj 변경 없음).
- 이번에 빼는 것: 이펙트 합성 방식(dodge 등 `_d` 레이어의 더하기 합성) 재현, 클라이언트 그리기 코드, 장판 프리셋 JSON 파일.

## 확인된 사실 (2026-12-14, Claude가 NPK 헤더를 직접 읽음)

- 대상 장판 IMG는 전부 **Ver5, 압축 방식 2(Oodle), 포맷 0x18(BC7)**: `circle_n`(2048×2048 DDS 1장), `circleattack_n1`, `ring_n_bg`, `box_n1`, `half_n`, `attack_line_n1`, 피우 `bottomboom_n`. `tool-npk.md` 미해결 3번("Ver5는 아직 실제 파일로 풀어 보지 못했다")의 첫 실전이다.
- **텍스처는 납작하지 않다.** `circle_n` 프레임 493×491, `ring_n_bg` 319×319 ~ 513×514로 거의 정사각형. 원작은 바닥에 그릴 때 세로로 누른다. 그래서 툴도 눌러서 그린다 (2단계).
- 피우 `bottomboom_*`는 세로로 긴 폭발 기둥(219×292 ~ 261×494)이라 바닥 장판이 아니라 일반 스프라이트다. 이번 대상에서 뺀다.

## 1단계: 뜯기

- Packer 탭 NPK 입력으로 아래 IMG를 내보낸다. 출력 `Resource/Effect/Hazard/`, 피벗은 **캔버스 가운데**(입력칸 음수), 페이지 2048, 간격 2.

| NPK | IMG | 쓰임 (이름 기준 추정) |
|---|---|---|
| `sprite_contents_2026_labyrinthofparadox_monster_boss_effect.NPK` | `circle_n`, `circleattack_n1`, `circleattack_n2`, `circle_swap_add`, `circle_line_add1` | 원: 바탕, 채움, 테두리 |
| 같은 NPK | `ring_n_bg`, `ring_an`, `ring_wave_a` | 고리 |
| 같은 NPK | `box_n1`, `box_n2`, `box_a1` | 사각형 |
| 같은 NPK | `attack_line_n1`, `attack_line_n2`, `attacklineout_n1` | 직선 |
| 같은 NPK | `half_n`, `half_swap_add`, `half_line_add1` | 반원 (부채꼴) |
| `sprite_common_commoneffect2_warningmark.NPK` | `warningfloor_circle1000`, `warningfloor_rectangle500`, `base_warning_sector`, `warningfloor_thin_line` | 시스템 공용 (비교용) |

- 확인: Animation 탭 [열기...]로 각 sprite.json을 열어 프레임이 깨지지 않고 나오는지 (BC7 해제, BC7Prep 변환이 맞는지). 깨지면 어느 IMG·어느 프레임인지와 DDS 표 값(압축 방식, 포맷, 크기)을 보고한다.
- 보고: IMG별 프레임 수, 프레임 크기(가로×세로), 정사각형 여부, 실패한 IMG와 이유. 결과는 `tool-npk.md` 미해결 3번에도 적는다.
- 2단계를 위해 사용자에게 고르게 할 것: 원·고리·사각형·직선·반원마다 **"바탕(경고 범위) 한 개, 채움(진행도) 한 개"**. 이름만으로는 어느 것이 바탕이고 채움인지 확정할 수 없다.

### 1단계 결과 (2026-12-15, Claude)

- 내보내기: 피벗 −1(캔버스 가운데), 페이지 2048, 간격 2, 여백 제거 "프레임마다". 출력 `Resource/Effect/Hazard/`. `.gitignore`에 `Resource/Effect/` 추가 (사용자 승인).
- 처음 실행 때 Packer가 "ooz 없이 빌드됨"이라고 했다. `Library/ooz/`를 넣은 뒤 `Oodle.cpp`가 다시 컴파일되지 않았기 때문이다 (`__has_include` 결과는 파일이 바뀌어야 다시 계산된다). `Oodle.cpp` 수정 시각만 바꿔 다시 빌드하니 해결. **ooz를 새로 넣은 팀원은 `Oodle.cpp`를 다시 빌드(또는 리빌드)해야 한다.**
- 실패 0. BC7 해제 확인: 시트 PNG를 직접 열어 봄 (`circle_n`, `half_n`, `circle_swap_add`, `warningfloor_circle1000`). 블록 깨짐 없음. Animation 탭 [레이어 추가...]로 `circle_n.sprite.json`이 오류 없이 열림 (클립이 없어 그림은 PNG로 대신 확인).
- `warningfloor_rectangle500`은 NPK 안에 같은 이름 IMG가 두 개 있다 (경로가 다름). 출력 이름이 같아 덮어쓰므로 목록의 첫 번째만 내보냈다.

| IMG | 프레임 | 최대 프레임 (가로×세로) | 캔버스 | 정사각형 | 비고 |
|---|---|---|---|---|---|
| circle_n | 11 | 493×491 | 940×731 | 예 | 고리가 진해지다 마지막 프레임은 꽉 찬 원 |
| circleattack_n1 | 11 | 593×570 | 1090×785 | 거의 | |
| circleattack_n2 | 4 | 597×494 | 1090×785 | 아니오 | |
| circle_swap_add | 9 | 525×505 | 833×710 | 거의 | 주황 소용돌이 (더하기 합성용, 검정 바탕) |
| circle_line_add1 | 10 | 550×550 | 833×710 | 예 | |
| ring_n_bg | 7 | 513×514 | 621×623 | 예 | |
| ring_an | 2 | 447×447 | 621×623 | 예 | |
| ring_wave_a | 13 | 669×645 | 764×773 | 거의 | 시트 2장 |
| box_n1 | 19 | 257×658 | 623×735 | 아니오 (세로로 긺) | 내용 중심이 피벗보다 왼쪽 (x 276 / 311) |
| box_n2 | 1 | 65×488 | 623×627 | 아니오 | |
| box_a1 | 1 | 127×454 | 623×627 | 아니오 | |
| attack_line_n1 | 7 | 325×889 | 870×1500 | 아니오 (세로 띠) | 직선은 세로 방향으로 그려져 있다 |
| attack_line_n2 | 3 | 416×1123 | 870×1500 | 아니오 | |
| attacklineout_n1 | 5 | 544×641 | 699×772 | 거의 | |
| half_n | 10 | 286×491 | 956×776 | 아니오 (반원) | 오른쪽을 향한 반원. 내용 x 443~729, 피벗 x 478 |
| half_swap_add | 5 | 302×550 | 754×672 | 아니오 | |
| half_line_add1 | 8 | 280×545 | 404×672 | 아니오 | |
| warningfloor_circle1000 | 13 | 1146×442 | 2000×800 | **아니오 (이미 눌림)** | 타원 약 1000×290 → 세로 비 약 0.29. `FLOOR_DEPTH_SCALE` 0.3과 거의 같다 |
| warningfloor_rectangle500 | 13 | 783×202 | 800×599 | 아니오 | 같은 이름 2개 중 첫 번째 |
| base_warning_sector | 4 | 953×389 | 1039×409 | 아니오 (이미 눌림) | |
| warningfloor_thin_line | 8 | 480×91 | 600×200 | 아니오 | |

- 보스 장판 텍스처(원·고리)는 정사각형이라 눌러 그려야 하고, 시스템 공용(`warningfloor_*`)은 처음부터 눌린 그림이다. 공용 원의 세로 비 0.29는 k 0.3의 근거로 쓸 수 있다 (확인 필요: 공용 그림이 원작에서 다시 눌리지 않는지).
- **[임시] 바탕·채움 선택** (사용자 지시: 고를 때까지 기다리지 않고 이름 규칙으로 임시 선택, 2026-12-15). 규칙: `_n`(보통) = 바탕, `_swap_add`/`_a`(더하기) = 채움. 해당 이름이 없는 모양은 같은 묶음의 다음 번호.

| 모양 | 바탕 | 채움 |
|---|---|---|
| 원 | circle_n | circle_swap_add |
| 고리 | ring_n_bg | ring_wave_a |
| 사각형 | box_n1 | box_a1 |
| 직선 | attack_line_n1 | attack_line_n2 |
| 반원(부채꼴) | half_n | half_swap_add |

## 2단계: 미리보기 (바닥처럼 눌러 그리기)

- 창 "장판" (Simulation 탭, 보스 창들과 같은 자리에 탭).
- **테스트 프리셋**: 코드 안 기본값으로 `CHazardTable::Create`. 종류마다 하나씩 (Circle R 100, Ring 40~100, Box 반크기 100×50, Line 반폭 20, Sector R 100 반각 90). 경고 1000ms, 활성 0. 창에서 수치 편집 → "표 다시 만들기". 실패하면 오류 문자열 표시.
- **배치**: 장면 클릭 = `vPos`. Line·Sector는 두 번째 점(`vTarget`)을 Shift+클릭으로. 모양은 SharedLib 함수로 만든다 (Circle·Ring·Box는 `HAZARD_GEOMETRY`를 직접 채우고, Line은 `Make_LineRect`, Sector는 `Make_Sector`).
- **그리기 변환** (텍스처 한 프레임):
  1. 프레임을 피벗(캔버스 가운데)이 원점에 오게 놓는다 (엔진 `CSpriteSheet::Get_FrameWorld`와 같은 프레임 배치, FORMAT.md 1절).
  2. 크기 `s = 판정 크기 / 텍스처 크기`. 텍스처 크기는 비주얼마다 "텍스처 반지름(px)" 입력칸 (기본: 프레임 가로 ÷ 2). 원·고리·부채꼴은 반지름, 사각형·직선은 반길이·반폭 기준.
  3. 정규화 공간에서 회전: `vAxis` 각도 (Circle·Ring은 0).
  4. **세로 k배**: k는 창 슬라이더 (기본 `FLOOR_DEPTH_SCALE`).
  5. `vCenter`로 옮긴다.
  - 행렬 = 1 × 2 × 3 × 4 × 5 (DirectX 행 벡터 순서). 회전 뒤에 누르므로 기울어진 직선·부채꼴은 화면에서 평행사변형처럼 보인다. 이것이 원작 모양이다.
- **진행도**: 재생/정지/한 틱(33ms). 경과 틱 → `Get_HazardPhase`. Warning이면 채움 프레임 = `경과 / iWarnTicks × (프레임 수 − 1)` 내림, Active면 마지막 프레임, Finished면 그리지 않는다. 바탕은 Warning·Active 동안 항상.
- **구현 메모 (2026-12-15)**
  - 상태: `CBossSimState`(표·미리보기, 방·보스가 같은 표 포인터를 빌림), 창: `BossSimPanel.cpp` `Draw_HazardWindow`, 그리기: `CSimulationTool::Draw_Hazard*`.
  - 테스트 프리셋 ID = `circle`·`ring`·`box`·`line`·`sector` (종류마다 하나, 종류는 고정).
  - 표를 다시 만들면 **방도 다시 만든다** (방·보스가 표 안의 프리셋을 포인터로 든다). 방 틱 길이를 바꾸면 표도 그 틱으로 다시 만든다.
  - 장면 클릭 배치는 창의 "장면 클릭으로 배치"를 켤 때만 (켜 있으면 질의 입력·Dummy 클릭은 쉰다). 위치·목표는 창 입력칸으로도 바꾼다.
  - 그림 기본값 (처음 읽을 때 한 번): 모든 프레임을 합친 그림 영역의 가운데를 모양 중심으로(중심 보정), 텍스처 반크기 = 영역 반크기. 사각형·직선은 세로가 길면 90도 눕힌다. 반원은 왼쪽 곧은 변을 중심으로, 가로 폭을 반지름으로. 3단계 대응표에서 사용자가 맞춘다.
  - [임시] Line 모양은 `Build_HazardGeometry` 대신 `Make_LineRect`를 직접 부른다 (아래 SharedLib 요청 2).
- k 슬라이더는 **그리기에만** 쓴다. 판정은 SharedLib 상수(`FLOOR_DEPTH_SCALE`)를 쓰므로 슬라이더를 바꾸면 그림과 판정이 일부러 어긋난다. 이 어긋남으로 k를 맞춰 본다 (원작 스크린샷과 비교해 값을 정하면 사용자가 상수를 고친다). 창에 "그리기 k ≠ 판정 k"를 표시한다.

## 3단계: 판정 겹쳐 보기

- **판정 외곽선**: 모양 테두리를 정규화 공간에서 점으로 찍어(원 64점 등) 월드로 되돌려 선으로 그린다. 정규화 → 월드 변환은 SharedLib 함수를 쓴다 (아래 요청 1. 생기기 전에는 툴 파일 안에 `[임시]` 주석으로 한 줄 두고, 생기면 바꾼다).
- **더미**: 기존 Simulation 더미 위치(또는 장면 끌기)를 `HAZARD_TARGET{바닥 위치, 반지름(입력, 기본 10), 높이(입력, 기본 0)}`으로.
  - 겹침(`Is_OverlapHazard`)은 항상 표시 (더미 원 테두리 색: 겹침 빨강 / 아님 초록).
  - 때림(`Is_HitByHazard`)은 그 틱에만 "HIT" 표시와 로그.
- **대응표**: 비주얼마다 "텍스처 반지름(px)"을 조정해 그림 테두리와 판정 외곽선이 겹치는 값을 찾고, 아래 표에 기록한다. 이 값이 나중에 프리셋 `strVisualId`의 크기 기준이 된다.

프레임 수·캔버스·그림 영역(모든 프레임 합친 크기)은 sprite.json에서 Claude가 계산 (2026-12-15). **텍스처 반지름 열은 사용자가 장판 창에서 외곽선에 맞춘 값을 적는다.** 툴의 처음 기본값은 그림 영역 ÷ 2 (사각형·직선은 긴 쪽을 축으로 눕힘, 반원은 가로 폭 = 반지름).

| 비주얼 (IMG) | 프레임 수 | 캔버스 | 그림 영역 | 텍스처 반지름(px) |
|---|---|---|---|---|
| `attack_line_n1` | 7 | 870×1500 | 325×889 | [임시] 444.5 × 162.5, 90도 (바탕, 직선) |
| `attack_line_n2` | 3 | 870×1500 | 416×1123 | [임시] 561.5 × 208, 90도 (채움, 직선) |
| `attacklineout_n1` | 5 | 699×772 | 544×641 | |
| `base_warning_sector` | 4 | 1039×409 | 954×395 | |
| `box_a1` | 1 | 623×627 | 127×454 | [임시] 227 × 63.5, 90도 (채움, 사각형, 가산) |
| `box_n1` | 19 | 623×735 | 258×661 | [임시] 330.5 × 129, 90도 (바탕, 사각형. 프레임 10) |
| `box_n2` | 1 | 623×627 | 65×488 | |
| `circle_line_add1` | 10 | 833×710 | 550×550 | |
| `circle_n` | 11 | 940×731 | 493×491 | [임시] 246.5 (바탕, 원) |
| `circle_swap_add` | 9 | 833×710 | 552×545 | [임시] 276 (채움, 원, 가산) |
| `circleattack_n1` | 11 | 1090×785 | 611×627 | |
| `circleattack_n2` | 4 | 1090×785 | 620×550 | |
| `half_line_add1` | 8 | 404×672 | 280×545 | |
| `half_n` | 10 | 956×776 | 286×491 | [임시] 286 = 가로 폭 (바탕, 부채꼴) |
| `half_swap_add` | 5 | 754×672 | 303×550 | [임시] 303 = 가로 폭 (채움, 부채꼴, 가산) |
| `ring_an` | 2 | 621×623 | 447×447 | |
| `ring_n_bg` | 7 | 621×623 | 513×514 | [임시] 256.5 (바탕, 고리) |
| `ring_wave_a` | 13 | 764×773 | 669×645 | [임시] 334.5 (채움, 고리, 가산) |
| `warningfloor_circle1000` | 13 | 2000×800 | 1146×442 | |
| `warningfloor_rectangle500` | 13 | 800×599 | 783×202 | |
| `warningfloor_thin_line` | 8 | 600×200 | 540×151 | |

- **테스트 텍스처 변경 (2026-12-15, 사용자 지시 "테스트할 텍스처는 warning…으로")**: 바탕은 비우고, warning 그림 하나를 채움(진행 프레임)으로 쓴다. 아래 표의 circle_n 등 [임시] 값은 이전 선택 기록으로 남긴다.

| 모양 | 채움 IMG | 그림 누름 | 텍스처 반크기 | 화면 확인 (Claude) |
|---|---|---|---|---|
| 원 | `warningfloor_circle1000` | 0.3 | 500 (테두리 지름 1000, 번짐 제외) | 노란 테두리가 판정 외곽선과 거의 겹침 |
| 고리 | `warningfloor_circle1000` (고리 전용 warning 그림 없음) | 0.3 | 500 | 바깥 원까지 채움. 안쪽 안전지대는 외곽선으로만 보임 |
| 사각형 | `warningfloor_rectangle500` | 0.3 | 자동 (그림 영역 ÷ 2) | **그림이 기울어진 평행사변형**이라 높이만 맞고 옆으로 비스듬함 |
| 직선 | `warningfloor_thin_line` | 1 | 자동 | 흰 띠가 외곽선 안 (SharedLib 수정 후 폭 생김) |
| 부채꼴 | `base_warning_sector` (가산) | 0.3 | 자동 (가로 폭 = 반지름) | 원뿔이 반각 30도 외곽선에 맞음. 테스트 프리셋 반각을 90 → 30으로 바꿈 |

- **진행 채움 (2026-12-15, 사용자 지시·원작 스크린샷 기준)**: 진행도 = 경과 / 경고 틱 (Active면 1). 판정 모양을 그대로 쓴 반투명 붉은 다각형이 자란다. 외곽선과 같은 점 변환(`From_FloorSpace`)이라 테두리와 정확히 맞는다.
  - 사각형·직선: 축 방향 길이는 그대로, 가운데 선에서 폭이 0 → 반폭으로 퍼진다.
  - 원: 중심에서 바깥 원까지 반지름 0 → R.
  - 고리: 안쪽 원에서 바깥 원까지.
  - 부채꼴: 중심(시작)에서 호(끝)까지 반지름 0 → R.
  - warning 그림은 이제 **바탕**(전체 범위, 가장 큰 프레임)이고 채움 그림은 비운다. 창의 "진행 채움" 체크로 끈다.
  - Claude 화면 확인: 다섯 모양 모두 위 방식으로 차오름 (원 재생, 나머지는 15틱 = 약 50%).
- **그림 누름**: warning 그림은 이미 세로로 눌린 그림이라, 그리기 변환 맨 앞에 "1/그림 누름"으로 펴는 단계를 넣었다 (프레임 → 중심 보정 → 펴기 → 그림 회전 → 크기 → 축 회전 → 세로 k배 → 중심). IMG별 기본값은 `CSimulationTool.cpp` `HAZARD_IMG_DEFAULTS` [임시] 표.

- **임시 값 (2026-12-15, 사용자 지시 "대응표 없이 일단 임시로")**: 위 [임시] 열은 툴 자동 기본값(그림 영역 ÷ 2, 세로로 긴 그림은 90도 눕힘, 반원은 가로 폭)이다. 별도 표 없이 코드 규칙으로 정해진다. 화면에서 원·고리·부채꼴·직선 그림이 외곽선 안에 들어오는 것을 Claude가 확인했다 (정밀 맞춤은 아님).
- 같이 정한 [임시] 규칙: (1) 이름에 `add`가 있거나 마지막 `_` 뒤가 `a`로 시작하면 **가산 블렌드** (`_add`·`wave_a`·`box_a1`·`ring_an`은 배경이 불투명 검정이라 일반 블렌드면 검은 사각형으로 보인다). ImGui 그리기 콜백으로 블렌드 상태를 잠깐 바꾼다. (2) 바탕 기본 프레임 = **그림 영역이 가장 큰 프레임** (`box_n1`은 마지막 프레임이 사라지는 장면이라 거의 안 보였다).
- 원형 IMG(`circle_n` 493×491, `ring_n_bg` 513×514 등)는 **눌리지 않은 정원**이다 → 툴의 세로 k배 그리기가 맞다. 반대로 `warningfloor_*`는 이미 눌려 있어(1146×442) 그대로 쓰면 두 번 눌린다 (쓰려면 k = 1로 그려야 함).

## 4단계: 방 연결 (C3·C4 이후, 2026-12-15 SharedLib `bj/feature/shared` 기준)

**SharedLib 쪽 바뀐 것 (C3·C4)**
- `ROOM_DESC::pHazards` (`const CHazardTable*`, 소유 X, nullptr 허용 → 장판 생성 요청 거부 + `LOG_EVENT`).
- `CBoss::Create(tData, tRegistry, pHazards, iTickMs, vSpawnPos, pOutError)` — **세 번째에 표가 들어왔다.** 패턴에 장판 액션이 있는데 표가 nullptr이거나 프리셋이 없으면 실패 (`"... hazard preset not found. boss id: .. // pattern id: .. // index: .. // preset: .."`). **방과 보스에 같은 표 포인터를 넘긴다.**
- 액션 `SPAWN_HAZARD_ACTION{strPresetId, tPos, tTarget, iVisibleMask}`. `tPos`·`tTarget`은 이동 액션과 같은 `MOVE_TARGET`. 앵커에 `Self`(보스 위치 + 오프셋)가 추가됨. `tTarget`은 Line 끝점·Sector 바라볼 곳에만 쓰인다.
- 방 이벤트 `HAZARD_SPAWNED_EVENT{iId, strPresetId, tGeometry, iVisibleMask}`(시작 틱 = 이벤트 틱), `HAZARD_CANCELLED_EVENT{iId}`. 끝났다는 이벤트는 없다 (같은 표로 계산).
- 방 공개 함수: `Spawn_Hazard(HAZARD_SPAWN_REQUEST) → optional<ID>`, `Cancel_HazardsByOwner(실행번호)`, `Get_Hazards()`(그리기·디버그용).
- 패턴 실행 번호: 패턴 시작마다 1, 2, 3 …. 그 패턴의 장판은 `HAZARD_INSTANCE::iOwnerRunId`에 번호를 가진다. 패턴이 **끊기면**(정상 종료 아님) 그 번호의 장판이 취소된다. 지금은 Combat → Groggy 전환이 없어 끊김이 생기지 않는다 (확인 보류).

**머지하면 컴파일 오류가 나는 곳 (정상)**: 툴의 `CBoss::Create` 호출(인자), 액션 설명 `visit`(`SPAWN_HAZARD_ACTION`), `Describe_RoomEvent`(`HAZARD_SPAWNED`, `HAZARD_CANCELLED`). 나머지를 받는 람다를 두지 않는다.

**툴 구성**
- 장판 표 하나를 툴이 만들고(2단계 테스트 프리셋 그대로), 방(`ROOM_DESC::pHazards`)과 보스(`CBoss::Create`)에 같은 포인터를 넘긴다. 표를 다시 만들면 방도 다시 만든다 (방이 표를 빌려 쓰므로 먼저 사라지면 안 된다).
- 시간표 편집(보스 타임라인 창)에 액션 종류 "장판 생성": 프리셋 콤보(표의 ID), 위치·목표 앵커와 오프셋. 기본 `Self`.
- 이동 예시처럼 "장판 예시 불러오기": `HZ_CIRCLE`(0ms 원 `Self`), `HZ_LINE`(0ms 직선 `Self` → `NearestPlayer`), `HZ_SECTOR`(0ms 반원 `Self` → `NearestPlayer`), `HZ_MULTI`(0·300·600ms 원 `NearestPlayer`).
- 이벤트를 받아 그린다: `HAZARD_SPAWNED`면 툴 목록에 넣고 이벤트 틱부터 경과를 센다 (클라이언트와 같은 방식, D25). `HAZARD_CANCELLED`면 사라지는 표시(0.3초 흐려짐) 후 제거. 2·3단계의 그리기·외곽선·더미 판정을 그대로 쓴다.
- 판정은 방의 `Get_Hazards()`가 아니라 **이벤트로 만든 툴 목록**으로 한다 (D14: 피격은 맞는 쪽이 판정 → 툴이 클라이언트 경로를 검증). `Get_Hazards()`는 "방 목록 수 / 툴 목록 수" 비교 표시에만 쓴다 (둘이 다르면 경고).
- 이벤트 로그 문자열: `HazardSpawned #3 circle (300.0, 150.0)`, `HazardCancelled #3`.

**구현 메모 (2026-12-15)**
- 판정 대상 = Simulation 더미 발밑 박스 가운데. 반지름(정규화, 기본 10)·높이(기본 0)는 장판 창에서. 테두리는 정규화 공간 원을 외곽선과 같은 방식으로 그려 타원으로 보인다 (겹침 빨강 / 아님 초록, 미리보기·방 장판 모두).
- 미리보기 HIT: "한 틱"·재생마다 `Is_HitByHazard` → 장판 창에 횟수·마지막 틱.
- 방 HIT: 방 Step 뒤 툴 목록으로 `Is_HitByHazard` → 방 이벤트 창에 `HIT #id 프리셋 (경과 N틱)`. 경과 = 마지막 Step 틱 − 이벤트 틱 (방 `Update_Hazards`와 같은 값). 끝난 장판도 같은 경과로 툴 목록에서 지운다.
- 장판 예시 4개는 기존 보스 타임라인 창 "예시 불러오기" 목록 끝에 붙였다 (창을 늘리지 않음).
- 방 HIT는 패턴이 쏜 장판 기준이라 더미를 패턴 위치에 두어야 한다 (슬롯 플레이어 위치와 더미는 별개).

**확인 목록 추가**

| # | 시나리오 | 기대 결과 | 결과 |
|---|---|---|---|
| 9 | 단일 패턴 모드 + HZ_CIRCLE, 슬롯 0 참가 | 패턴 시작 틱에 보스 발밑 원 장판, 31틱 뒤 HIT(더미가 안에 있으면) | Claude 확인: 30틱 HazardSpawned, 61틱 `HIT #1 circle (경과 31틱)` |
| 10 | HZ_LINE, 슬롯 0을 보스 오른쪽 위 | 보스 → 슬롯 0 방향 기울어진 띠 | Claude 확인: 요청 2 수정 후 폭 20의 띠가 보스 → 슬롯 0 방향으로 그려짐 (`HazardSpawned #1 line (412.1, 112.6)`) |
| 11 | HZ_LINE, 슬롯 0을 보스와 같은 위치 | `Log hazard skipped, invalid placement`, 그림 없음 | Claude 확인: 30틱 `Log hazard skipped, invalid placement. preset: line`, 그림 없음 |
| 12 | 표 없이(nullptr) 장판 패턴 보스 소환 | 생성 실패 메시지 표시 | Claude 확인: line 반폭 0으로 표 생성 실패 → 소환 시 `CBoss::Create Failed, hazard preset not found ...` 표시 |
| 13 | HZ_MULTI 재생 중 방 목록 수 / 툴 목록 수 | 항상 같다 | Claude 확인: 1/1 → 3/3 → 1/1 → 0/0 |

## 5단계: 추적 장판 + 마름모 (SharedLib D1, 2026-12-15 `bj/feature/shared` 기준)

선행 조건: SharedLib D(추적 장판, 줍기 물체, 피우 기믹)가 `bj/develop`에 머지된 뒤 `git merge bj/develop`. 머지는 사용자가 한다. 머지 전이면 멈추고 보고.

**SharedLib 쪽 바뀐 것**
- **`CBoss::Create(tData, tRegistry, pHazards, pPickups, iTickMs, vSpawnPos, pOutError)`** — 네 번째에 줍기 표가 들어왔다 (6단계). 장판만 쓰면 nullptr. **방(`ROOM_DESC::pPickups`)과 같은 포인터**.
- `HAZARD_PRESET::iTrackMs` (0 = 고정, ≤ `iWarnMs`, Circle·Ring·Box만), `COMPILED_HAZARD::iTrackTicks`.
- `SPAWN_HAZARD_ACTION`에 `eTrack`(`HAZARD_TRACK::None / Player / Boss`), `tSource`(마름모 출발점 `MOVE_TARGET`), `fSourceHeight`. `Player` = 가장 가까운 참가자, 참가자가 없으면 `LOG_EVENT "spawn hazard skipped, no track target"`.
- `HAZARD_SPAWNED_EVENT`에 `eTrack`, `iTrackSlot`, `vSourcePos`, `fSourceHeight`.
- 클라·툴용 함수 (`HazardData.h`):
  - `HAZARD_TRACK_STATE` + `Update_TrackedCenter(장판, 상태, 경과, 대상 위치)` → 이번 틱 중심. 추적 틱에 고정되고 이후 고정 위치를 돌려준다.
  - `Get_ProjectilePose(장판, 출발점, 출발 높이, 현재 중심, 경과)` → `{바닥 위치, 높이, 바라봄}`. 추적 중엔 출발점 공중, 고정 뒤엔 충돌 틱(`iWarnTicks`)에 정확히 도착.
- 설계 근거: 결정 D36 (고정 위치는 각 클라가 자기 화면 기준. 서버가 정하면 핑만큼 튄다).

**툴 구성**
- 4단계 이벤트 목록의 장판마다 `HAZARD_TRACK_STATE`를 둔다. 매 틱: 대상 위치 = `eTrack`이 `Player`면 그 슬롯의 더미(툴 입력) 위치, `Boss`면 `CBoss::Get_Pos()`, `None`이면 생성 위치. `Update_TrackedCenter` 결과를 `tGeometry.vCenter`에 넣고 그리기·판정 (판정 함수는 그대로).
- 바닥 원 두 개 표시: 안쪽 = 추적 진행(경과 / `iTrackTicks`), 바깥 = 경고 진행(기존 채움). 고정되면 안쪽은 꽉 찬 상태.
- 마름모: `Get_ProjectilePose`로 그린다. 높이는 화면 y에서 빼서(FORMAT.md 1절 `posY − posZ`) 그리고, 바닥에 그림자 점. 그림은 미궁 피우 `attackprojectile` 계열이 있으면 쓰고, 없으면 마름모 도형. 회전은 `vFacing`을 화면으로 옮긴 각도.
- 장판 예시 추가: `HZ_TRACK_PLAYER`(0ms 추적 원 `Player`, 출발 `Self`+(0,−60) 높이 120, 프리셋 추적 1000ms·경고 2000ms), `HZ_TRACK_BOSS`(0ms 큰 원 `Boss`), `HZ_DIAMOND6`(0·200·…·1000ms 6발, 출발 오프셋 6개를 보스 둘레에 고르게).

**구현 메모 (2026-12-15)**
- 툴 목록 장판(`TOOL_HAZARD`)에 `eTrack`·`iTrackSlot`·`HAZARD_TRACK_STATE`·출발점·높이를 둔다. 방 Step 뒤 판정 전에 `Update_TrackedCenter`로 중심을 옮긴다 (판정·그리기 모두 옮긴 모양).
- 추적 대상 위치: `Player` = 그 슬롯 플레이어 위치(참가 중일 때), `Boss` = `CBoss::Get_Pos()`, 그 외 = 지금 중심.
- 방 이벤트 창에 "슬롯 0 = Simulation 더미" 체크: 켜면 슬롯 0 위치가 더미를 따라간다 (추적 대상과 HIT 판정 대상이 같아진다).
- 안쪽 원: 모양을 추적 진행만큼 줄여 주황 반투명 + 테두리. 바깥은 기존 붉은 진행 채움.
- 마름모: 그림 대신 도형(길쭉한 마름모 + 바닥 그림자). **출발 높이 0이면 그리지 않는다** (HZ_TRACK_BOSS). 도착(경고 틱) 뒤에는 지운다.
- 프리셋 추가: `track`(원 100, 경고 2000, 추적 1000), `track_big`(원 200). 프리셋 표에 "추적ms" 열 (원·고리·사각형만).
- 시간표 장판 생성 액션에 추적 콤보(고정/플레이어/보스)·출발 앵커·높이.
- `CBoss::Create`의 줍기 표 인자는 5단계에선 nullptr (6단계에서 연결 → 연결함).

**확인 목록 추가**

| # | 시나리오 | 기대 결과 | 결과 |
|---|---|---|---|
| 14 | HZ_TRACK_PLAYER, 더미(슬롯 0)를 움직이며 | 안쪽 원이 차는 동안 원이 더미를 따라오고, 다 차면(31틱) 그 자리에 멈춤 | Claude 확인: 추적 중 더미를 옮기자 원이 따라옴, 고정 뒤에는 그 자리 |
| 15 | 14번 | 마름모가 31틱까지 보스 위 공중에서 원을 바라보다 날아가, 바깥 원이 다 차는 61틱에 원 중심에 도착 | Claude 확인: 공중 대기 → 비행 중 모습 확인. 도착 틱은 SharedLib `Get_ProjectilePose` 계산 (화면으로 틱 단위 확인은 안 함) |
| 16 | 14번, 고정 뒤 더미가 원 밖으로 피함 | 61틱 HIT 없음 / 안 피하면 HIT | Claude 확인: 피한 #1은 HIT 없음, 가만히 있던 #2·#3은 `HIT (경과 61틱)` |
| 17 | HZ_TRACK_BOSS | 원이 보스를 따라감 | Claude 확인: 보스가 움직여야 보이므로 시간표에 추적(Chase v300) 한 줄을 더해 확인. 큰 원이 보스를 따라감, 91틱 HIT (경과 61) |

## 6단계: 줍기 물체 + 피우 기믹 (SharedLib D2·D3)

**SharedLib 쪽 바뀐 것**
- 줍기 프리셋 표 `CPickupTable::Create(vector<PICKUP_PRESET>, iTickMs, pErr)` (`PickupData.h`). `PICKUP_PRESET{strId, fRadius(정규화), iLifeMs(0 = 무제한), eEffect(None/HealPercent/Barrier), fEffectValue, fFloatHeight, strVisualId}`.
- `ROOM_DESC::pPickups`(nullptr 허용 → 생성 요청 거부 + 로그), `ROOM_DESC::iClaimGraceMs`(기본 150).
- **줍기는 신청 방식 (결정 D37)**: 감지는 클라(툴은 더미), 확정은 방.
  - `PLAYER_INPUT::iPickupClaimId`(0 = 없음), `PLAYER_INPUT::iInputTick`(방 틱 단위, 툴은 `Get_Tick()`).
  - 감지 함수: `Is_TouchingPickup(프리셋, 물체 위치, 더미 위치, 더미 반지름)`. 겹치면 그 ID를 신청에 넣는다. 서버 쪽 겹침 검사는 없다.
  - 방: `Step` 맨 앞에서 참가자 신청을 슬롯 순서로 `Try_Pickup`. 같은 Step이면 낮은 슬롯이 가진다. 신청 틱이 수명 안이어야 승인 (도착이 늦어도 여유 시간 안이면 승인).
  - `Spawn_Pickup(PICKUP_SPAWN_REQUEST)` 공개 (툴에서 직접 띄우기 가능), `Get_Pickups()`.
- 이벤트: `PICKUP_SPAWNED{iId, strPresetId, vPos, iSourceSlot, iVisibleMask}`, `PICKUP_TAKEN{iId, iSlot}`, `PICKUP_EXPIRED{iId}`(수명 + 여유 시간 뒤), `PLAYER_DRAINED{iSlot, fHpPercent}`, `GIMMICK_GAUGE{strGimmickId, iValue, iMax}`, `PLAYER_DEBUFF{iSlotMask, fSlowRatio, iDurationMs, iMashCount}`.
- 피우 기믹 (`BOSS_DATA::optPainGimmick`, `PAIN_GIMMICK_DATA`): 첫 흡수 `iFirstDelayMs` 뒤, 이후 `iIntervalMs`마다 참가자마다 `PLAYER_DRAINED` + 구슬(그 플레이어에서 정규화 거리 `fScatterMin~Max`, 막힌 칸 피함). 못 주운 구슬마다 게이지 +1(`GIMMICK_GAUGE "pain"`), `iMaxGauge`에 닿으면 `PLAYER_DEBUFF`(참가자 전원) 후 0. 표에 구슬 프리셋이 없으면 `CBoss::Create` 실패.
- 설계 근거: D37(감지와 확정), D38(줍기 물체 3층, 방 → 보스 알림).

**머지하면 컴파일 오류가 나는 곳 (정상)**: `CBoss::Create` 호출(인자 하나 추가), `Describe_RoomEvent`(이벤트 6개). 나머지를 받는 람다를 두지 않는다.

**툴 구성**
- 줍기 표: 툴 기본값 `blood_orb`(반지름 20, 수명 3000ms, HealPercent 10, 높이 40). 방과 보스에 같은 포인터.
- 보스 창: "피우 기믹" 체크 + `PAIN_GIMMICK_DATA` 입력 (기본: 첫 1000ms, 주기 6000ms, 10%, `blood_orb`, 흩어짐 40~90, 게이지 3, 둔화 0.5, 5000ms, 연타 20).
- 구슬 그리기: 이벤트로 툴 목록. 떨어진 자리 위 `fFloatHeight` 높이에 구슬, 바닥에 수명 원(받은 순간부터 내 시계로, 가운데부터 차오름). 생성 때 `iSourceSlot` 더미 위치에서 떨어진 자리까지 0.3초 포물선 (연출만).
- 더미 줍기: 매 틱 `Is_TouchingPickup`으로 겹친 첫 구슬 ID를 그 슬롯 `PLAYER_INPUT::iPickupClaimId`에, `iInputTick = Get_Tick()`. 체크박스 "더미 자동 줍기"(끄면 피하기 확인용).
- 표시: 슬롯별 HP(툴 가상값 100에서 `PLAYER_DRAINED`면 빼고 `PICKUP_TAKEN`이 내 슬롯이면 프리셋 효과만큼 더함), "스며드는 고통" 게이지(`GIMMICK_GAUGE`), 둔화 표시(`PLAYER_DEBUFF` 남은 시간). 연타는 표시만 (플레이어 상태는 팀원 영역).
- 이벤트 로그 문자열: `PickupSpawned #2 blood_orb (530.0, 140.0) from 0`, `PickupTaken #2 by 0`, `PickupExpired #2`, `Drained 0 10%`, `Gauge pain 2/3`, `Debuff mask 3 slow 0.5 5000ms mash 20`.


**구현 메모 (6단계, 2026-12-15)**
- 줍기 표 [임시]: 툴 기본값 `blood_orb` 하나 (편집 UI 없음). 장판 표를 다시 만들 때 같은 틱 길이로 함께 만든다. 방(`ROOM_DESC::pPickups`)과 `CBoss::Create`에 같은 포인터.
- 툴 목록 `TOOL_PICKUP`은 이벤트로만 만든다 (SPAWNED 추가, TAKEN·EXPIRED 제거). 수명 원은 이벤트 틱부터.
- 더미 자동 줍기(기본 켬): 방 Step 직전에 참가 슬롯마다 `Is_TouchingPickup`(반지름 = 장판 창 판정 더미 반지름)으로 겹친 첫 물체 ID → `iPickupClaimId`, `iInputTick` = 방 틱. 끄면 피하기 확인.
- 피우 기믹: (문서 계획은 보스 창이었으나 소환 입력이 있는) 방 이벤트 창 "줍기 물체 · 피우 기믹" 절에 체크 + `PAIN_GIMMICK_DATA` 입력 (다음 소환부터). 표시 값(슬롯 HP %, 둔화 남은 틱·연타, 게이지)은 툴 가상값.
- 그리기: 바닥 판정 원 + 가운데부터 차는 수명 원, 높이 40 위에 구슬과 그림자. 생성 뒤 0.3초는 슬롯 위치에서 포물선으로 튀어나옴 (실제 시간, 연출만).

**확인 목록 추가**

| # | 시나리오 | 기대 결과 | 결과 |
|---|---|---|---|
| 18 | 피우 기믹 켬, 슬롯 0·1 참가, 자동 줍기 끔 | 31틱에 `Drained 0`, `Drained 1`, 구슬 2개가 각 더미 둘레 40~90에 떨어짐 | Claude 확인: 31틱 Drained 0·1, 구슬 (431.2, 162.8) from 0 / (716.9, 161.5) from 1 (슬롯 (450,150)·(700,150)). HP 90% |
| 19 | 18번 그대로 | 구슬 수명 끝 + 여유(31 + 91 + 5틱)에 `PickupExpired` 2개 → 다음 틱 게이지 1, 2. 다음 주기에 3 → `Debuff mask 3` → 게이지 0 | Claude 확인: 127틱 Expired #1·#2 → 128틱 Gauge 1/3·2/3. 310틱 Gauge 3/3 → `Debuff mask 3 slow 0.5 5000ms mash 20` → Gauge 0/3 (다음 구슬이 사라지며 1/3). 슬롯 표시 "둔화 x0.50 남은 124틱 (연타 20)" |
| 20 | 자동 줍기 켬 | `PickupTaken`, HP 회복, 게이지 안 오름 | Claude 확인 (흩어짐 0~15로 줄여 발밑에 떨어지게): 32틱 `PickupTaken #1 by 0`, `#2 by 1`, HP 100%, 게이지 줄 없음 |
| 21 | 슬롯 0·1 더미를 같은 구슬 위에 | `PickupTaken by 0` 하나만 | Claude 확인: 두 슬롯 모두 (450,150) → 구슬 2개가 겹쳐 떨어짐. 32틱 두 슬롯이 #1을 신청 → `#1 by 0` 하나만, 33틱 `#2 by 0` (슬롯 1은 이미 없는 ID라 조용히 무시). 슬롯 0 HP 100 / 슬롯 1 90 |
| 22 | 같은 시드로 두 번 | 구슬 떨어지는 자리가 같다 | Claude 확인: 시드 12345 두 번 모두 (431.2, 162.8) / (716.9, 161.5) |

## SharedLib 요청 (사용자가 작성)

1. (완료 2026-12-15) `FloorSpace.h`에 역변환: `inline VEC2 From_FloorSpace(VEC2 vFloorDiff) { return { vFloorDiff.fX, vFloorDiff.fY * FLOOR_DEPTH_SCALE }; }` — 툴이 판정 외곽선을 월드로 되돌릴 때 같은 k를 쓰게 한다.

2. (완료 2026-12-15, 사용자 지시로 Claude가 직접 수정) `HazardData.cpp` `Build_HazardGeometry`의 Line: `tPreset.fHalfAngleDeg` → `tPreset.fHalfWidth`. 툴의 [임시] 우회(직접 `Make_LineRect`)도 지우고 미리보기도 `Build_HazardGeometry`를 쓴다.
3. (Claude 리뷰, 미해결) `RoomTypes.h` 44줄 `std::numeric_limits<float>::max()` → `(std::numeric_limits<float>::max)()`. 툴은 `CBossSimState.h`에서 push_macro로 감싸 쓰고 있다.

## 사용자 확인 목록

| # | 시나리오 | 기대 결과 | 결과 |
|---|---|---|---|
| 1 | 1단계 표의 IMG 전부 내보내기 | 실패 없음. Animation 탭에서 프레임이 깨지지 않음 | |
| 2 | Circle R 100, k = 상수 | 텍스처가 세로로 눌린 타원으로 보이고, 판정 외곽선과 텍스처 가장자리가 겹친다 (텍스처 반지름 조정 후) | Claude 확인(2026-12-15): 눌린 타원, 바탕 원판이 외곽선 안에 맞음 (임시 크기) |
| 3 | 2번에서 더미를 중심에서 위로 (0, 30) → (0, 40) | k 0.3이면 정규화 100·133 → 더미 반지름 10에서 앞은 겹침, 뒤는 아님 | Claude 확인(2026-12-15): 30 겹침(빨강), 40 아님(초록) |
| 4 | Line (0,0)→(200,100), 반폭 20 | 화면에서 기울어진 띠. 더미를 띠 옆 가장자리에 대면 외곽선에서 색이 바뀐다 | Claude 확인(2026-12-15, 가로 띠로): 더미 중심에서 띠 축까지 8 → 겹침, 12 → 아님 (경계 9 = (20+10)×0.3) |
| 5 | Sector 반각 90 (반원), 방향을 바꿔 가며 | `half_n` 그림과 외곽선이 같이 돈다 | Claude 확인: `half_n`이 외곽선 반원 안에 맞음 |
| 6 | Ring 40~100, 더미를 가운데 | 겹침 아님 (안전지대) | Claude 확인: 겹침 아님 |
| 7 | 경고 1000ms, 활성 0, 재생 | 31틱에 HIT 한 번, 32틱부터 그리지 않음 | Claude 확인: HIT 1회 (마지막 31틱), 32틱 Finished |
| 8 | k 슬라이더 0.5 | "그리기 k ≠ 판정 k" 표시, 그림과 외곽선이 어긋난다 | Claude 확인: "그리기 k ≠ 판정 k (0.300): 그림과 외곽선이 일부러 어긋난다" 표시 |
