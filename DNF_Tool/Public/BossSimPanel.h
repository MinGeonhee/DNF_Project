#pragma once
#include "CBossSimState.h"	// SharedLib 장판 타입 (max 매크로 감싸기를 이 헤더가 한다)

NS_BEGIN(Tool)

// ---- tool-hazard: 장판 그리기 설정 [임시] ----
// 대응표(텍스처 크기)가 정해지면 프리셋 strVisualId 쪽으로 옮긴다. 시트(CAnimSpriteSet)는 CSimulationTool이 들고, 창은 값만 고친다

// 장판 그림 하나 (바탕 또는 채움)
struct HAZARD_VISUAL_UI
{
	std::string		strImg;						// Resource/Effect/Hazard/<이름>.sprite.json
	bool			bReload{ true };			// 창이 켜면 툴이 다시 읽고 끈다
	int32			iFrameCount{ 0 };			// 0 = 못 읽음
	Shared::VEC2	vAreaMin{};					// 모든 프레임을 합친 그림 영역 (피벗 기준 px, 표시·기본값용)
	Shared::VEC2	vAreaMax{};
	std::string		strError;
	Shared::VEC2	vTexHalf{};					// 그림의 반크기 px (모양 축 기준). 원·고리·부채꼴은 x(반지름)만 쓴다. 0이면 읽을 때 기본값
	float			fTexRotDeg{ 0.f };			// 그림을 모양 축(+x)에 맞추는 회전 (도, 화면 시계 방향 +)
	float			fTexDepthScale{ 1.f };		// 그림 자체가 이미 눌린 비율 (1 = 안 눌림). 먼저 1/이 값으로 편 뒤 모양에 맞춘다
	Shared::VEC2	vTexOffset{};				// 피벗 → 모양 중심 보정 px (회전 전, 그림 좌표)
	int32			iFixedFrame{ -1 };			// 바탕만: 그릴 프레임 (-1 = 마지막)
	bool			bAdditive{ false };			// 가산 블렌드 (배경이 불투명 검정인 원작 add 그림). IMG가 바뀔 때 이름 규칙으로 기본값
	std::string		strLoadedImg;				// 기본값을 넣은 IMG 이름 (바뀌면 기본값을 다시 넣는다)
};

struct HAZARD_KIND_VISUAL
{
	HAZARD_VISUAL_UI	tBack;					// 경고 범위 (Warning·Active 동안 항상). IMG 이름이 비면 그리지 않는다
	HAZARD_VISUAL_UI	tFill;					// 진행도 (경과에 따라 프레임)
};

struct HAZARD_DRAW_UI
{
	std::array<HAZARD_KIND_VISUAL, HAZARD_KIND_COUNT>	arrKinds;	// HAZARD_KIND 순서
	float			fDrawDepthScale{ Shared::FLOOR_DEPTH_SCALE };	// 그리기에만 쓰는 k (판정은 SharedLib 상수)
	bool			bShowBack{ true };
	bool			bShowFill{ true };
	bool			bShowOutline{ true };
	bool			bShowProgress{ true };		// 진행 채움 (경과 ÷ 경고 틱만큼 모양 안이 자란다)
	bool			bShowPreview{ true };		// 창의 미리보기 장판 (끄면 방 장판만)
	bool			bPlaceByClick{ false };		// 켜면 장면 왼쪽 클릭 = 위치, Shift+왼쪽 = 목표 (다른 장면 클릭 조작은 쉰다)
};

// Simulation 탭 "보스 검사" 창 (클라 역할: 상태를 읽어 그리고, 조작은 상태의 메서드로만 넘긴다).
// 1단계: 패턴 선택기 분포 (항목 편집 / 문맥·실행 / 결과)
void	Draw_BossSimWindow(const char* pWindowName, CBossSimState& rState);

// Simulation 탭 "보스 타임라인" 창. 2단계: 시간표 편집 → 변환 → 틱 진행
void	Draw_BossTimelineWindow(const char* pWindowName, CBossSimState& rState);

// Simulation 탭 "방 이벤트" 창. 3단계: 방 생성 → 슬롯 참가/퇴장·틱 진행 → 꺼낸 이벤트 목록
// 4단계: 보스 소환·상태·HP, 플레이어 위치
void	Draw_RoomEventWindow(const char* pWindowName, CBossSimState& rState);

// 보스 데이터 창(BossDataPanel)이 같은 위젯을 쓰도록 내놓는 편집 칸들. 바뀌면 true
bool	Edit_PatternEntryTable(std::vector<Shared::PATTERN_ENTRY>& vecEntries);			// 선택 항목 표 (고치기·지우기)
bool	Edit_MoveTargetField(Shared::MOVE_TARGET& tTarget, float fFont);					// 앵커 콤보 + 오프셋
bool	Edit_SpawnHazardArgs(Shared::SPAWN_HAZARD_ACTION& tSpawn, float fFont, const std::vector<Shared::HAZARD_PRESET>& vecPresets);

// Simulation 탭 "장판" 창 (tool-hazard 2단계): 테스트 프리셋 편집 → 표 다시 만들기, 배치, 진행, 그리기 설정
void	Draw_HazardWindow(const char* pWindowName, CBossSimState& rState, HAZARD_DRAW_UI& tUI);

NS_END
