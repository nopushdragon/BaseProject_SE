# 확대 월드와 로컬 모니터

작성: 2026-10-06. 갱신: 2026-10-20. 현재 일곱 지역 캠페인을 넓히고 실행 중인 월드를 브라우저에서 관측한다.

## 월드 구성

| 항목 | 기존 캠페인 | 변경 후 |
|---|---:|---:|
| 마을 중심 간격 | 60m | 320m |
| 월드 외곽 범위 | 약 368×42m | 2,240×288m |
| 마을 안전 반경 | 12~15m | 44m |
| NPC 인구 | 18명 | 350명, 마을당 50명 |
| 일반 몬스터 | 72마리 | 420마리, 지역당 60마리 |
| 일반 몬스터 아트 / 스토리 보스 | 24 / 6 | 24종 아트 / 7보스(6종 아트 공유) |
| 상주 지형 청크 | 최대 49 | 최대 49 유지 |

외곽 범위에는 산악 경계와 통행 불가능한 지형도 포함된다. 실제 이동 가능한 면적과 같은 수치가 아니다. 각 마을에서 동서남북으로 100m 이상 떨어진 필드 지점까지 접근 가능하다. 다음 마을의 개방은 기존 메인 퀘스트·보스 토벌·보고 조건을 따른다.

마을 중앙의 집과 시설을 유지하면서 외곽 주택을 추가했다. 마을별 주택 26채에 초기 20가구를 배정하며 빈집 6채를 이사·새 주민에 사용한다. 불규칙한 마을 토양의 색 변화, 64m 폭의 지역 색상 혼합, 굽은 주도로와 퀘스트 샛길로 마을과 필드를 잇는다. 마을마다 남북의 들판과 서쪽 우회 탐험 공간이 있으며, 동쪽의 조사 지점과 던전 입구까지 필드가 이어진다.

인접 지역 사이의 산악 능선은 월드 남북 경계까지 닿는다. 능선마다 약 10m 폭의 산길 하나만 통과할 수 있다. 메인 보고 전에는 해당 길에서 이동을 차단하고, 완료 후에는 양방향으로 이동한다. 검증에서는 산길의 열린 셀을 막은 뒤 BFS로 다음 마을에 도달할 수 없음을 확인한다. 보스 방만 별도 인스턴스이며 일반 필드 이동은 동일 월드에서 스트리밍한다.

단서와 입구는 마을에서 각각 약 69m, 114m 떨어져 있다. 서브 퀘스트 물품은 반대편 약 68m 지점이다. 마을 간 직선 이동은 초기 이동 속도로 약 70초이며 전투·우회 시간은 별도다.

생활 직업 의상 22종을 공유하며 주민별 이름·목적·생활 동선·가족과 주소를 갖는다. AI 모험가는 별도 42명이다. 일반 몬스터는 주도로에 12마리, 주변 야생 지역에 48마리를 분산한다. 자동 웨이브 재생성은 추가하지 않았다. [가구 이사·전송석·저장 규칙](settlements-and-waystones.md).

## 실행

```powershell
# 기본 게임: 저장된 진행을 불러오고 로컬 모니터와 브라우저 시작
.\x64\Release\SimpleGame.exe
```

기본 캠페인을 실행하면 **http://127.0.0.1:8765/** 의 HTML 모니터가 기본 브라우저에서 자동으로 열린다. 서버 시작과 첫 JSON 발행을 완료한 뒤 브라우저를 열며, FPS와 draw call을 포함한 현재 상태를 확인할 수 있다. `--monitor-port`로 포트를 변경하면 해당 주소를 연다. 게임 실행 파일 옆 `Monitor/index.html`을 내장 서버가 제공한다. 별도 Node/Python 서버나 인터넷 접속은 필요 없다. HTML을 파일로 직접 더블클릭하는 방식은 사용하지 않는다.

`--no-open-monitor`는 모니터 서버를 유지하고 브라우저 자동 열기만 끈다. `--hidden` 및 테스트·캡처 실행에서도 브라우저를 자동으로 열지 않는다. 서버 시작이나 브라우저 열기가 실패해도 게임은 계속 실행하며 콘솔에 이유를 표시한다.

`tools/OpenMonitor.cmd`를 더블클릭해도 된다. 먼저 서버를 확인하고 브라우저를 연다. 게임이 꺼져 있으면 실행 방법을 안내하며, 게임을 임의로 시작하거나 저장을 초기화하지 않는다. HTML을 직접 연 경우에도 서버 주소로 접속하라는 안내가 나타난다.

상단 세 칸에서 **서버 연결 / JSON 메시지 갱신 / 게임 시뮬레이션**을 각각 확인한다. 정상 동작이면 `응답 중 / 정상 수신 / 실행 중`이며 메시지 번호와 게임 시간이 증가한다. 대화 중에는 메시지 수신을 유지하면서 `대화로 일시 정지`로 바뀐다. 서버가 같은 JSON만 반복해서 보내면 3초 후 `갱신 멈춤`, 통신이 실패하면 `수신 중단`을 표시한다. 두 경우 모두 마지막 데이터를 보관한다. `지금 다시 확인`으로 즉시 재요청할 수 있다.

```powershell
# 여러 게임을 동시에 관측할 때는 서로 다른 포트를 지정
.\x64\Release\SimpleGame.exe --monitor-port 8766

# 모니터 비활성화
.\x64\Release\SimpleGame.exe --monitor-port 0

# 서버를 유지하고 브라우저 자동 열기만 비활성화
.\x64\Release\SimpleGame.exe --no-open-monitor
```

기본 포트가 사용 중이면 콘솔에 이유를 남기고 게임은 계속 실행한다. 새 포트를 지정해 다시 실행하면 된다. 게임 종료 후에는 마지막 값과 연결 끊김을 표시하고, 같은 포트로 게임을 다시 열면 자동 재연결한다. 대화/가방이 열리면 일시 정지 상태를 표시한다. 사망 여부도 별도 안내한다.

서버는 IPv4 `127.0.0.1`에만 바인딩한다. 같은 PC의 `localhost` Host도 허용하지만 주소창에는 127.0.0.1 사용을 권장한다. 포트 변경을 제외한 제어 명령이나 쓰기 API는 제공하지 않는다. 일반 게임에만 켜지며 `--campaign-test`, 캡처, 레거시/렌더링 테스트에는 서버를 자동으로 열지 않는다.

## 화면

- 전체 NPC 수, 일반 몬스터 생존 수, 보스 토벌 수, 희망, 실제 표시 프레임 기준 FPS와 glDraw 수.
- 월드 개요도: 마을, 산길, NPC, 몬스터, 플레이어 위치. 던전에서는 소속 마을 위에 플레이어를 표시하고 툴팁에 실제 던전 이름을 표시한다. 축척은 월드 좌표 기반이며 지형 메시 전체를 그리는 지도는 아니다.
- 마을 카드: 컨셉·마을 유형·사회 분위기·현재 상황, 개방·방문 여부, 메인/서브 퀘스트 단계, 보스 상태, 주민과 주변 몬스터 수, 들은 소문 수, 입주 주택/전체 주택.
- NPC 표: 고유 Actor ID, 영구 주민 ID, 이름, 소속, 역할, 가구·가족 ID, 주거 사연, 행동 트리의 현재 행동, 시뮬레이션 여부, X/Z 위치, 8방향 시선. 이름/ID/가족/가구, 마을, 활동 여부로 필터링한다.
- 몬스터 표: 이름/ID, 마을, 행동, 체력, 실제 이동 여부, 시선, 위치, 순찰 목표 또는 남은 휴식 시간. 이름/ID와 행동으로 필터링한다.
- 사건 기록: 관측 시작, 퀘스트 진행, 실제 대화에서 들은 소문, 일반 몬스터/보스 토벌, 플레이어 사망, 전승 NPC 탄생, 가구 이사와 전송석 발견·이용. 마을·종류별 필터와 관련 Actor ID를 제공한다.
- 원본 JSON 보기와 API 링크, 수신 시각·메시지 번호·시드·프로세스 ID.

NPC에는 아직 피해/체력 시스템이 없으므로 JSON `health`는 null이다. 임의의 정상/부상 수치를 만들어 표시하지 않는다. 퀘스트 완료에 따른 별도 경제·치안·식량 시뮬레이션도 이번 구현 범위에는 없다. 마을의 전체 상태는 실제 저장된 퀘스트·보스·개방·인구 상태에 근거한다. 마을 유형과 사회 분위기는 일곱 마을의 설정 및 메인 퀘스트 완료 상태에 따른다. 현재 설정에 없는 해적 마을이나 임의의 선악 점수를 만들지 않는다.

### 사건 수집 범위

`CampaignWorld::RecordEvent`로 게임 로직의 실제 전환 시점에 기록한다. 밀하와 물잠에서 처음 듣는 메인 의뢰의 소문은 각각 한 번만 추가된다. NPC가 스스로 소문을 전파하는 시뮬레이션은 아직 없다. `murder`는 플레이어/AI 모험가 사이의 실제 살해, `damage`는 이들의 실제 체력 감소, `adventurer_death`는 몬스터에 의한 AI 사망이다. 마을 주민은 공격 대상이 아니므로 `npcMurderGameplay: false`를 유지하고 `adventurerCombat: true`를 추가했다. 대시보드의 모험가 목록에서 성향·타깃·체력·스태미나·장비와 생존 여부를 확인한다.

최근 200건을 메모리에 보관하며 세션 전체 종류별/마을별 누적 수는 별도로 유지한다. 게임을 다시 시작하면 사건 목록과 누적 수는 초기화된다. 기존 저장 파일에 과거 사건이 있는 것처럼 복원하지 않는다. 콘솔에는 `[EVENT]` ID·종류·마을·관련 Actor·게임 시간을 남긴다. 상세 문장은 JSON에 포함한다. 영구 사건 저장, 목격자/범죄 평판 처리, 자율 소문 전파는 별도 확장 사항이다.

## JSON 수신 규약 v2

- 요청: `GET /api/state`.
- 응답: HTTP 200, `application/json; charset=utf-8`, `Cache-Control: no-store`.
- 생산: 게임 메인 스레드에서 약 500ms마다 완전한 상태 메시지 생성.
- 수신: HTML이 약 500ms마다 fetch 후 JSON 파싱. WebSocket/SSE가 아닌 HTTP 폴링이다.
- 메시지의 `schemaVersion`은 2. `sequence`는 프로세스 내에서 증가하며 재실행 시 초기화된다. `sessionId`는 PID와 첫 샘플 시각으로 세션을 구분한다.
- `sampledAtUnixMs`는 UTC Unix epoch 밀리초. 브라우저는 새 세션/증가한 시퀀스를 마지막으로 받은 뒤 3초가 지나면 갱신 지연을 알린다. 같은 메시지를 다시 받아도 정상 갱신으로 처리하지 않는다. 통신 오류 시 마지막 값 보존, 500ms 후 재시도. 요청 타임아웃은 2초.
- HTTP는 상태 전체를 제공하며 차분 적용이나 별도 메시지 브로커는 없다. 브라우저 탭이 여러 개여도 월드 조회는 샘플당 한 번이다.
- 진단 요청 `GET /api/health`: `running`, `published`, `requests`, `lastPublishedUnixMs`. 서버 응답과 실제 스냅샷 생산을 별도로 검사할 수 있다.

| 필드 | 내용 |
|---|---|
| ready, schemaVersion, sequence, sampledAtUnixMs, processId, sessionId | 준비 상태, 버전, 순서, 시각, 프로세스/세션 |
| seed, simulationSeconds, paused, instance, hope | 월드 시드, 시뮬레이션 시간, 대화 정지, 던전 번호(-1=필드), 희망 |
| player | position, region, location, level, hp, maxHp, stamina, maxStamina, inventoryItems, dead |
| counts | adventurers, adventurersAlive, npcs, npcsActive, monsters, spawnedBosses, enemiesActive, enemiesSimulating |
| performance | fps, drawCalls, prepareMs, loadedChunks, cachedChunks, aiTickMs, aiCandidates, settlementTickMs, settlementEvaluations |
| world | width, depth, regionSpacing, townRadius |
| regions[] | id, name, mood, settlementType, ethos, situation, rumorsHeard, murdersRecorded, field, position, gate, unlocked, visited, homes, occupiedHomes, migrationAppeal, localDanger, mainStage, mainQuest, sideStage, sideQuest, bossDefeated, bossName, npcs, npcsActive, monsters, spawnedBosses, enemiesActive |
| npcs[] | id(문자열 Actor ID), residentId, householdId, familyId, originRegion, houseNumber, familyRole, housingStory, name, region, role, purpose, active, simulating, behavior, facing, health, position, home |
| households[] | id, region, houseNumber, familyId, kind, temperament, moves, lastMove, reason, members(영구 주민 ID 목록) |
| enemies[] | id(문자열), region, boss, active, simulating, name, hp, maxHp, behavior, facing, moving, returningHome, restSeconds, position, home, patrolTarget(null 또는 좌표) |
| adventurers[] | id, name, region, concept, behavior, targetId, hp, maxHp, stamina, active, dead, position, equipment[4] |
| eventMonitoring | scope(session), capacity(200), total, dropped, npcMurderGameplay(false), adventurerCombat(true), rumorSource(story_dialogue) |
| events[] | id(문자열), time(게임 초), kind, region, actorId(문자열), subjectId(문자열), title, detail |

`position`/`home`/`gate`는 `{x,y,z}`이며 마지막 지역의 `gate`는 null이다. Actor ID는 JavaScript 정수 정밀도 손실을 피하도록 문자열로 제공한다. JSON 문자열의 제어 문자·따옴표·역슬래시를 escape하고 한글은 UTF-8로 전달한다.

`active`는 부모를 포함한 SceneGraph 활성 상태이고, `simulating`은 현재 AI를 갱신할 수 있는 상태다. 던전 진입 중에는 필드 NPC·몬스터가 남아 있지만 비활성이다. 대화 중에는 활성 개체도 시뮬레이션이 정지한다. 일반 적은 플레이어와 90m 초과이며 주변 AI 모험가도 없을 때 이동 AI를 쉬며 idle로 전환하고 마지막 시선을 보존한다. NPC 행동값은 비활성 동안 마지막 값이다. 전체 몬스터 수는 생존 일반 적만 세며, 보스는 별도 집계한다. 아직 방문하지 않은 던전의 보스는 생성 수에 포함되지 않는다. 보스 토벌 여부는 마을 상태에 항상 포함된다.

메인 단계: 0 의뢰 전, 1 현장 조사, 2 발견 보고, 3 보스 토벌, 4 승리 보고, 5 완료.
서브 단계: 0 의뢰 전, 1 수색, 2 전달/선택, 3 완료.

행동값: idle, resolve_attack, attack, chase, return_home, flee, talk, patrol, work.
방향값: 0 남, 1 남동, 2 동, 3 북동, 4 북, 5 북서, 6 서, 7 남서.

사건 종류: session, quest, rumor, monster_defeated, boss_defeated, player_death, birth, murder, damage, adventurer_death.

## 몬스터 주변 행동

기존에는 약 1.5m 순찰 목표와 1m 귀환 조건이 충돌해 이동 중 계속 순찰/귀환을 반복했다. 시간에 따라 움직이는 목표, 목표를 지나치는 이동량, 정지 중 방향 갱신도 시선 떨림을 키웠다.

- 한 번 정한 순찰 목표(서식지에서 2~3.9m)를 도착할 때까지 유지한다. 걸을 수 있고 시야가 연결된 목표만 선택한다.
- 도착하면 1.2~3.5초 쉰다. 막히면 해당 순찰을 끝내고 휴식 후 새 목표를 찾는다. 휴식/정지 상태에서는 걷기 애니메이션과 시선 변경이 멈춘다.
- 실제 이동에만 시선을 갱신한다. 8방향 전환에 32도 여유와 최소 0.18초 유지 시간을 두고 이동량을 남은 거리 이하로 제한한다.
- 플레이어 감지와 해제 거리를 다르게 설정해 경계에서 추격이 반복되지 않게 한다. 위협을 놓치거나 서식지에서 12m 이상 멀어지면 귀환 상태를 도착까지 유지한다.
- 귀환 직선이 막히면 서식지까지의 격자 경로를 한 번 만들어 따라간다. 경로를 못 찾으면 1초 간격으로 재시도한다. 플레이어와 90m보다 먼 일반 적은 이동 계산을 쉰다.

## 구조와 비용

- CampaignData: 위치·반경·산길·샛길 함수와 한 번 생성한 건물 배치를 공유한다.
- FarmingMap: 캠페인 내비게이션을 1121×145 직사각형으로 저장한다. 장애물 약 159KiB, int 거리장 약 635KiB. 던전과 기존 파밍 모드는 41×41 유지.
- GameplayUpdate: 전투 거리장은 48셀 이내로 BFS 방문을 제한하고 방문 셀과 큐를 재사용한다. 벡터 저장 용량은 월드 크기에 비례하며 무한 확장 시 청크 단위 내비게이션이 필요하다.
- CampaignWorld: NPC 위협 검사는 10Hz로 지역별 적 좌표를 모아 재사용한다. 모험가는 16m 공간 격자의 주변 후보를 10Hz로 확인한다. 원거리 적은 움직임·경로 계산을 생략한다.
- Renderer: 청크 49개, 비활성 청크 캐시 최대 128개/128MiB, 정적 배치·스프라이트 인스턴싱을 유지한다. 메시를 전체 월드 크기만큼 미리 만들지 않는다.
- CampaignMonitoring: 메인 스레드에서 숫자와 문자열만 읽어 JSON 스냅샷을 만든다.
- MonitorServer: 별도 네트워크 스레드는 mutex로 보호된 완성 문자열만 복사한다. Actor 포인터나 OpenGL 객체를 읽지 않는다. 제한된 경로와 GET만 제공하고 CORS는 허용하지 않는다. 수신/송신 타임아웃과 크기 제한으로 지연 클라이언트가 게임을 막지 않게 한다.
- 콘솔/세션 로그: `[WORLD]`에 크기·거리·내비게이션 셀·인구, `[MONITOR]`에 메시지 순서·바이트·생성 CPU 시간·샘플 간격을 기록한다. 모니터 상세 로그는 첫 샘플과 약 30초마다 남긴다.

현재 일곱 지역은 유한한 주선 월드다. 무한 외곽 생성, 영구 생태계 저장, 먼 지역의 저빈도 AI는 이후 확장 지점이다. 부분 정적 배치 업로드는 구현되어 있다.

## 검증

```powershell
# 전체 여정·산길 유일성·사방 필드 접근·NPC/적·인스턴스·저장과 캡처
.\x64\Release\SimpleGame.exe --campaign-test --hidden --seed 911 --capture artifacts/rendering/expanded-final.bmp

# 위 테스트가 작성한 스냅샷과 실행 중인 모니터 검증
python tools/test-world-monitor.py --url http://127.0.0.1:8765

# 저장 파일과 분리된 숨김 모니터: 35초 뒤 정상 종료(별도 터미널에서 API 검사)
.\x64\Release\SimpleGame.exe --monitor-test --monitor-port 18765 --seed 911
python tools/test-world-monitor.py --url http://127.0.0.1:18765

# 서버 없이 게임이 생성한 JSON만 검증
python tools/test-world-monitor.py --snapshots-only

# 기존 모드 회귀
.\x64\Release\SimpleGame.exe --level-test --hidden --seed 911
.\x64\Release\SimpleGame.exe --self-test --hidden
```

캠페인 상태 테스트는 `artifacts/monitor-overworld.json`, `monitor-dungeon.json`, `monitor-completed.json`을 기록한다. `monitor-event-fixture.json`은 200건 보관 제한을 검증하는 합성 사건이며 실제 플레이 사건이 아니다. API 검증은 인구/지역 합계, 비활성 NPC, 한글, 시퀀스 증가, 서버 health, 실제 행동 변화, HTTP 헤더·경로·메서드·Host 검증, 불완전한 클라이언트 연결을 확인한다.

2026-10-12 검증: 기존 서버도 게임 실행 중에는 동작했으며, 시작 시 프로세스/리스너가 없던 상태와 실행 이후 2Hz JSON 발행을 확인했다. 상태 판별 UI를 추가하고 40초 주변 행동 검사(방향 전환 7회, 이동 1,500프레임/휴식 900프레임, 불필요한 귀환 0회), 정지 시선, 90m 휴면, 위협 감지, 귀환 완료와 장애물 우회를 검증했다. 기존 파밍·렌더링·종료 검사도 통과했다. 자세한 실행 조건과 로그는 [성능 분석 이력](performance-journal.md)에 기록한다.
