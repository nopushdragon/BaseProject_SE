# 확대 월드와 로컬 모니터

작성: 2026-10-06. 현재 여섯 지역 캠페인을 넓히고 실행 중인 월드를 브라우저에서 관측한다.

## 월드 구성

| 항목 | 기존 캠페인 | 변경 후 |
|---|---:|---:|
| 마을 중심 간격 | 60m | 320m |
| 월드 외곽 범위 | 약 368×42m | 1,920×288m |
| 마을 안전 반경 | 12~15m | 44m |
| NPC 인구 | 18명 | 54명, 마을당 9명 |
| 일반 몬스터 | 72마리 | 360마리, 지역당 60마리 |
| 일반 몬스터 종류 / 스토리 보스 종류 | 24 / 6 | 24 / 6 |
| 상주 지형 청크 | 최대 49 | 최대 49 유지 |

외곽 범위에는 산악 경계와 통행 불가능한 지형도 포함된다. 실제 이동 가능한 면적과 같은 수치가 아니다. 각 마을에서 동서남북으로 100m 이상 떨어진 필드 지점까지 접근 가능하다. 다음 마을의 개방은 기존 메인 퀘스트·보스 토벌·보고 조건을 따른다.

마을 중앙의 집과 시설을 유지하면서 외곽 주택을 추가했다. 마을별 총 건물 수는 11/14/17/17/20/23동이다. 불규칙한 마을 토양의 색 변화, 64m 폭의 지역 색상 혼합, 굽은 주도로와 퀘스트 샛길로 마을과 필드를 잇는다. 마을마다 남북의 들판과 서쪽 우회 탐험 공간이 있으며, 동쪽의 조사 지점과 던전 입구까지 필드가 이어진다.

인접 지역 사이의 산악 능선은 월드 남북 경계까지 닿는다. 능선마다 약 10m 폭의 산길 하나만 통과할 수 있다. 메인 보고 전에는 해당 길에서 이동을 차단하고, 완료 후에는 양방향으로 이동한다. 검증에서는 산길의 열린 셀을 막은 뒤 BFS로 다음 마을에 도달할 수 없음을 확인한다. 보스 방만 별도 인스턴스이며 일반 필드 이동은 동일 월드에서 스트리밍한다.

단서와 입구는 마을에서 각각 약 69m, 114m 떨어져 있다. 서브 퀘스트 물품은 반대편 약 68m 지점이다. 마을 간 직선 이동은 초기 이동 속도로 약 70초이며 전투·우회 시간은 별도다.

추가 주민은 지역별 기존 스프라이트를 공유한다. 이번 인구 증가가 NPC 외형 54종을 뜻하지는 않는다. 일반 몬스터는 주도로에 12마리, 주변 야생 지역에 48마리를 분산한다. 자동 웨이브 재생성은 추가하지 않았으며 기존 성장·전리품·저장 규칙을 유지한다.

## 실행

```powershell
# 기본 게임: 저장된 진행을 불러오고 로컬 모니터 시작
.\x64\Release\SimpleGame.exe
```

브라우저에서 **http://127.0.0.1:8765/** 에 접속한다. 게임 실행 파일 옆 `Monitor/index.html`을 내장 서버가 제공한다. 별도 Node/Python 서버나 인터넷 접속은 필요 없다. HTML을 파일로 직접 더블클릭하는 방식은 사용하지 않는다.

```powershell
# 여러 게임을 동시에 관측할 때는 서로 다른 포트를 지정
.\x64\Release\SimpleGame.exe --monitor-port 8766

# 모니터 비활성화
.\x64\Release\SimpleGame.exe --monitor-port 0
```

기본 포트가 사용 중이면 콘솔에 이유를 남기고 게임은 계속 실행한다. 새 포트를 지정해 다시 실행하면 된다. 게임 종료 후에는 마지막 값과 연결 끊김을 표시하고, 같은 포트로 게임을 다시 열면 자동 재연결한다. 대화 중에는 일시 정지 상태를 표시한다. 사망 여부도 별도 안내한다.

서버는 IPv4 `127.0.0.1`에만 바인딩한다. 같은 PC의 `localhost` Host도 허용하지만 주소창에는 127.0.0.1 사용을 권장한다. 포트 변경을 제외한 제어 명령이나 쓰기 API는 제공하지 않는다. 일반 게임에만 켜지며 `--campaign-test`, 캡처, 레거시/렌더링 테스트에는 서버를 자동으로 열지 않는다.

## 화면

- 전체 NPC 수, 일반 몬스터 생존 수, 보스 토벌 수, 희망, 실제 표시 프레임 기준 FPS와 glDraw 수.
- 월드 개요도: 마을, 산길, NPC, 몬스터, 플레이어 위치. 던전에서는 소속 마을 위에 플레이어를 표시하고 툴팁에 실제 던전 이름을 표시한다. 축척은 월드 좌표 기반이며 지형 메시 전체를 그리는 지도는 아니다.
- 마을 카드: 컨셉·상황, 개방 여부, 메인/서브 퀘스트 단계, 보스 상태, 주민과 주변 몬스터 수.
- NPC 표: 고유 Actor ID, 이름, 소속, 역할, 행동 트리의 현재 행동, 시뮬레이션 여부, X/Z 위치, 8방향 시선. 이름/ID, 마을, 활동 여부로 필터링한다.
- 원본 JSON 보기와 API 링크, 수신 시각·메시지 번호·시드·프로세스 ID.

NPC에는 아직 피해/체력 시스템이 없으므로 JSON `health`는 null이다. 임의의 정상/부상 수치를 만들어 표시하지 않는다. 퀘스트 완료에 따른 별도 경제·치안·식량 시뮬레이션도 이번 구현 범위에는 없다. 마을의 전체 상태는 실제 저장된 퀘스트·보스·개방·인구 상태에 근거한다.

## JSON 수신 규약 v1

- 요청: `GET /api/state`.
- 응답: HTTP 200, `application/json; charset=utf-8`, `Cache-Control: no-store`.
- 생산: 게임 메인 스레드에서 약 500ms마다 완전한 상태 메시지 생성.
- 수신: HTML이 약 500ms마다 fetch 후 JSON 파싱. WebSocket/SSE가 아닌 HTTP 폴링이다.
- 메시지의 `schemaVersion`은 1. `sequence`는 프로세스 내에서 증가하며 재실행 시 초기화된다. `processId`로 세션을 구분한다.
- `sampledAtUnixMs`는 UTC Unix epoch 밀리초. 샘플이 3초 이상 오래되면 갱신 지연을 알린다. 통신 오류 시 마지막 값 보존, 500ms 후 재시도. 요청 타임아웃은 2초.
- HTTP는 상태 전체를 제공하며 차분 적용이나 별도 메시지 브로커는 없다. 브라우저 탭이 여러 개여도 월드 조회는 샘플당 한 번이다.

| 필드 | 내용 |
|---|---|
| ready, schemaVersion, sequence, sampledAtUnixMs, processId | 준비 상태, 버전, 순서, 시각, 세션 |
| seed, simulationSeconds, paused, instance, hope | 월드 시드, 시뮬레이션 시간, 대화 정지, 던전 번호(-1=필드), 희망 |
| player | position, region, location, level, hp, maxHp, dead |
| counts | npcs, npcsActive, monsters, spawnedBosses, enemiesActive, enemiesSimulating |
| performance | fps, drawCalls, prepareMs, loadedChunks, cachedChunks |
| world | width, depth, regionSpacing, townRadius |
| regions[] | id, name, mood, field, position, gate, unlocked, mainStage, mainQuest, sideStage, sideQuest, bossDefeated, bossName, npcs, npcsActive, monsters, spawnedBosses, enemiesActive |
| npcs[] | id(문자열), name, region, role, active, simulating, behavior, facing, health, position, home |
| enemies[] | id(문자열), region, boss, active, simulating, name, hp, maxHp, behavior, position |

`position`/`home`/`gate`는 `{x,y,z}`이며 마지막 지역의 `gate`는 null이다. Actor ID는 JavaScript 정수 정밀도 손실을 피하도록 문자열로 제공한다. JSON 문자열의 제어 문자·따옴표·역슬래시를 escape하고 한글은 UTF-8로 전달한다.

`active`는 부모를 포함한 SceneGraph 활성 상태이고, `simulating`은 현재 AI를 갱신할 수 있는 상태다. 던전 진입 중에는 필드 NPC·몬스터가 남아 있지만 비활성이다. 대화 중에는 활성 개체도 시뮬레이션이 정지한다. 일반 적은 플레이어와 90m 초과 시 이동 AI를 쉬며 마지막 행동값을 보존한다. NPC 행동값도 비활성 동안 마지막 값이다. 전체 몬스터 수는 생존 일반 적만 세며, 보스는 별도 집계한다. 아직 방문하지 않은 던전의 보스는 생성 수에 포함되지 않는다. 보스 토벌 여부는 마을 상태에 항상 포함된다.

메인 단계: 0 의뢰 전, 1 현장 조사, 2 발견 보고, 3 보스 토벌, 4 승리 보고, 5 완료.
서브 단계: 0 의뢰 전, 1 수색, 2 전달/선택, 3 완료.

행동값: idle, resolve_attack, attack, chase, return_home, flee, talk, patrol, work.
방향값: 0 남, 1 남동, 2 동, 3 북동, 4 북, 5 북서, 6 서, 7 남서.

## 구조와 비용

- CampaignData: 위치·반경·산길·샛길 함수와 한 번 생성한 건물 배치를 공유한다.
- FarmingMap: 캠페인 내비게이션을 961×145 직사각형으로 저장한다. 장애물 약 136KiB, int 거리장 약 544KiB. 던전과 기존 파밍 모드는 41×41 유지.
- GameplayUpdate: 전투 거리장은 48셀 이내로 BFS 방문을 제한한다. 거리 벡터 초기화는 아직 전체 셀 크기이며, 무한 확장 시 청크 단위 내비게이션이 필요하다.
- CampaignWorld: NPC 위협 검사에서 적의 월드 좌표를 프레임당 한 번 모아 재사용한다. 원거리 적은 움직임·경로 계산을 생략한다.
- Renderer: 청크 49개, 비활성 청크 캐시 최대 128개/128MiB, 정적 배치·스프라이트 인스턴싱을 유지한다. 메시를 전체 월드 크기만큼 미리 만들지 않는다.
- CampaignMonitoring: 메인 스레드에서 숫자와 문자열만 읽어 JSON 스냅샷을 만든다.
- MonitorServer: 별도 네트워크 스레드는 mutex로 보호된 완성 문자열만 복사한다. Actor 포인터나 OpenGL 객체를 읽지 않는다. 제한된 경로와 GET만 제공하고 CORS는 허용하지 않는다. 수신/송신 타임아웃과 크기 제한으로 지연 클라이언트가 게임을 막지 않게 한다.
- 콘솔/세션 로그: `[WORLD]`에 크기·거리·내비게이션 셀·인구, `[MONITOR]`에 메시지 순서·바이트·생성 CPU 시간·샘플 간격을 기록한다. 모니터 상세 로그는 첫 샘플과 약 30초마다 남긴다.

현재 여섯 지역은 유한한 주선 월드다. 무한 외곽 생성, 영구 생태계 저장, 먼 지역의 저빈도 AI, 부분 정적 배치 업로드는 이후 확장 지점이다.

## 검증

```powershell
# 전체 여정·산길 유일성·사방 필드 접근·NPC/적·인스턴스·저장과 캡처
.\x64\Release\SimpleGame.exe --campaign-test --hidden --seed 911 --capture artifacts/rendering/expanded-final.bmp

# 위 테스트가 작성한 스냅샷과 실행 중인 모니터 검증
python tools/test-world-monitor.py --url http://127.0.0.1:8765

# 기존 모드 회귀
.\x64\Release\SimpleGame.exe --level-test --hidden --seed 911
.\x64\Release\SimpleGame.exe --self-test --hidden
```

캠페인 상태 테스트는 `artifacts/monitor-overworld.json`, `monitor-dungeon.json`, `monitor-completed.json`을 기록한다. API 검증은 인구/지역 합계, 비활성 NPC, 한글, 시퀀스 증가, 실제 행동 변화, HTTP 헤더·경로·메서드·Host 검증, 불완전한 클라이언트 연결을 확인한다.
