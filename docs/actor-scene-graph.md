# Actor와 SceneGraph 구조

2026-09-21

레벨의 배치 객체는 SceneGraph가 소유하는 Actor다. 기존 LevelOne의 값 타입 배열과 Renderer의 개별 객체 그리기를 연결해서, 생성·삭제·부모 관계·변환·가시성이 같은 객체를 대상으로 동작하도록 변경했다.

## 파일별 역할

| 파일 | 역할 |
|---|---|
| Actor.h / Actor.cpp | Actor ID, 로컬·월드 변환, MeshActor / SpriteActor, 스프라이트·원 표시 기하 생성 |
| SceneGraph.h / SceneGraph.cpp | 객체 소유권, 생성·조회·부모 변경·하위 트리 삭제·깊이 우선 순회·타입별 조회 인덱스 |
| GameActors.h / GameActors.cpp | PlayerActor, EnemyActor, ProjectileActor, LootActor, NpcActor의 상태와 표현 |
| GameplayWorld.h / GameplayWorld.cpp | 공통 플레이 상태, Actor 생성, 성장·피해·처치 보상 |
| GameplayUpdate.cpp | 입력→습득→레벨 진행→발사체→적→삭제 확정의 실행 순서 |
| CombatSystem.cpp | 사거리 자동 조준·유도 발사체·충돌·적 이동·공격 예고 |
| PickupSystem.cpp | 자석 이동·습득·회복·무기 강화 |
| FarmingMap.h / FarmingMap.cpp | 랜덤 맵 생성·연결성·통행 검사·배경 메시 생성 |
| LevelOne.h / LevelOne.cpp | 레벨 1의 초기 적 배치, 추가 생성 주기, 보스 해금, 재시작 |
| GameplayTests.cpp | 레벨 규칙과 자동 플레이 검증. 플레이 코드에서 분리 |
| Renderer | 공유 메시 캐시, Actor의 기하 수집, 그래프 순회에 따른 월드·그림자 렌더링, 화면 UI |

Actor와 SceneGraph는 LevelOne을 참조하지 않는다. GameplayWorld를 사용하는 다음 레벨은 Actor·공통 시스템을 그대로 사용하고 UpdateScenario를 구현해 진행 규칙을 정의할 수 있다. 현재 GameplayWorld가 사용하는 이동 표면은 FarmingMap이다. 다른 형태의 지형을 추가할 때 이 표면 인터페이스도 확장해야 한다.

## 소유권과 계층

```text
SceneGraph
├─ Gameplay (Actor)
│  ├─ PlayerActor
│  ├─ EnemyActor / 보스
│  ├─ ProjectileActor
│  └─ LootActor
├─ Chunk x,z (Actor)
│  ├─ MeshActor: 지형·수면 타일
│  ├─ MeshActor: 나무·바위·풀 묶음
│  └─ MeshActor: 건물·등불·가구
└─ 마을 미리보기의 SpriteActor / NpcActor
```

- SceneGraph가 unique_ptr로 객체를 소유한다. 다른 코드가 직접 delete하지 않는다.
- ActorId는 같은 그래프 안에서 재사용하지 않는다. 발사체 표적도 ID로 참조한다.
- Spawn은 그래프에 객체를 등록하고 부모의 자식 목록에 연결한다. 부모 0은 루트 배치다.
- position은 부모 기준 로컬 위치다. rotationY는 라디안 단위 Y축 회전, scale은 축별 배율이다. 월드 위치는 WorldPosition / SetWorldPosition으로 접근한다.
- 부모의 이동·회전·배율은 자식에게 전달된다. Reparent(..., true)는 월드 **위치**를 유지한다. 월드 회전·배율까지 보존하는 옵션은 아니다.
- active=false는 하위 트리의 게임플레이 조회와 그리기를 중단한다. visible=false는 그리기만 중단한다.
- 순환 부모 관계, 없는 부모, 역변환할 수 없는 부모로의 월드 위치 보존 이동은 거부한다.
- Destroy는 하위 트리를 즉시 조회 대상에서 제외하고, FlushDestroyed가 저장 공간을 해제한다. 시스템 실행 중에는 삭제 표시만 하고, 순회를 마친 뒤 해제한다.
- Query의 결과는 비소유 포인터 스냅샷이다. 생성 중 벡터 재할당 문제는 없지만 FlushDestroyed 이후까지 보관해서는 안 된다. 장기 참조는 ID를 보관하고 Find로 다시 확인한다.
- Query<T>(root)는 해당 하위 트리의 활성 객체만 반환한다. 서로 다른 플레이 구역의 객체가 다른 구역의 전투에 섞이지 않는다.
- 그래프 수정과 GPU 작업은 메인 스레드에서 한다. 청크 작업 스레드는 정점과 객체 구간 설명만 반환한다.

## Actor 추가 예시

```cpp
auto& group = world.scene->Spawn<proto::Actor>(world.Root(), "Encounter");
group.position = {4, 0, 0};

auto& enemy = world.scene->Spawn<proto::EnemyActor>(
    group.Id(), 1, proto::V3{0, 0, -5}, 40.f, 40.f);

const proto::ActorId enemyId = enemy.Id();
enemy.SetWorldPosition({0, 0, 20});

group.visible = false; // 하위 객체의 렌더링 중단
group.visible = true;
group.active = false; // 하위 객체의 전투 및 렌더링 중단

world.scene->Destroy(group.Id());
// 프레임의 시스템 순회가 끝난 뒤 실행한다.
world.scene->FlushDestroyed();
// world.scene->Find(enemyId)는 nullptr이다.
```

새 동적 표현은 GeometryActor를 상속해 Gather(RenderInstances&, ...)에서 EmitSpriteInstance/EmitRingInstance로 로컬 인스턴스 정보를 출력한다. 정점 자체는 파일 캐시에서 로드한 공유 프리미티브를 사용한다. 렌더러가 월드 변환을 적용하므로 렌더러에 새 타입 분기문을 추가하지 않는다. 공통 시스템에 해당하지 않는 새 행동은 별도 시스템에서 해당 Actor 타입을 조회해 갱신한다.

## 메시 캐시와 렌더링

청크 정점 버퍼는 계속 공유한다. MeshSection이 기록한 객체별 정점 구간으로 각각 MeshActor를 만들고, Actor는 해당 구간과 원래 중심점을 참조한다. 캐시의 소유권은 Renderer에 있으며 MeshActor는 GL 자원을 직접 삭제하지 않는다.

변경되지 않은 연속 구간은 한 번의 draw 호출로 합친다. 특정 나무나 등불을 이동·회전·숨김 처리하면 해당 구간만 분리해서 그린다. 정점 재생성이나 GPU 재업로드는 하지 않는다. World.vs와 Shadow.vs 모두 u_Model을 사용하므로 본체와 그림자에 같은 변환이 적용된다.

표시 범위를 벗어난 청크는 부모 Actor를 비활성화하고 GPU 메시와 Actor 하위 트리를 함께 캐싱한다. 재방문 시 같은 객체와 GPU 버퍼를 다시 활성화한다. 캐시 퇴출 시 자식 Actor를 삭제한 뒤 GPU 버퍼를 해제한다. 동일 시드 재시작은 Gameplay 하위 트리만 교체하고, 새 시드는 기존 지형 캐시를 비운다.

픽셀 HUD와 전체 화면 후처리는 장면에 배치하는 월드 객체가 아니므로 Renderer의 화면 UI/후처리 패스로 유지한다. 사거리 원과 공격 예고는 각각 플레이어·적 Actor의 시각 표현에 포함한다.

현재 정적 지형의 통행·경로 데이터는 생성 시 확정된다. MeshActor 변환은 렌더링에 즉시 반영되지만 **배경 나무를 실행 중 옮기거나 삭제한다고 원래 통행 격자가 자동 갱신되지는 않는다.** 지형 편집·파괴 기능을 추가할 때 Actor 변경 이벤트와 통행 데이터 재생성을 연결해야 한다. 플레이어·적·발사체·아이템의 전투 판정은 Actor의 월드 좌표를 사용한다.

## 검증과 빌드

- 계층 이동·회전·크기 상속, 월드 위치 지정, 부모 변경, 순환 거부, 부모 가시성·활성 상태 상속.
- 하위 트리 지연 삭제, 삭제한 ID 재사용 방지, 생성·삭제 후 타입 조회 인덱스 갱신, 구역별 조회 격리.
- 변환된 부모 아래의 적을 실제 월드 위치로 조준하고 비활성 트리를 전투에서 제외.
- 등불 Actor 이동·숨김 및 부모 숨김 전후의 실제 프레임 픽셀 변화. 복구 시 원래 프레임과 동일하고 추가 메시 업로드 없음.
- 기존 캐시·레벨·마을 렌더링·후처리 회귀 검증, 8개 시드의 파밍→보스 처치.

2026-09-21 Windows / RTX 4060 / OpenGL 4.6 / Debug·Release x64에서 검증했다. 기존 v143 설정은 유지하고, 해당 도구가 없고 v145가 설치된 환경에서는 v145를 자동 선택한다. 모든 외부 셰이더는 빌드 후 실행 폴더로 복사된다.

```powershell
.\x64\Release\SimpleGame.exe --hidden --level-test --seed 911
.\x64\Release\SimpleGame.exe --hidden --self-test
.\x64\Release\SimpleGame.exe --hidden --playtest --seed 911
```


## 렌더링 배치 변경 (2026-09-22)

MeshActor의 원본 청크 GPU 캐시는 유지하며, 실제 제출에는 Renderer의 병합 배치를 사용한다. 표시·변환·스트리밍 변경 시 병합 배치를 재구축하므로 원본 메시 업로드가 없어도 배치 업로드는 발생할 수 있다. 자세한 비용과 확장 방법은 [렌더링 배치 보고서](render-batching-report.md)를 따른다.

## 변환·조회·정적 배치 캐시 변경 (2026-10-13)

월드 행렬을 Actor에 캐시하고 로컬 position/rotationY/scale, 부모 ID와 부모 변환 버전이 바뀔 때만 계산한다. 공개 필드 직접 대입도 다음 읽기에서 감지한다. `WorldVersion()`은 부모 변화까지 반영한 캐시 버전이다. 조회 인덱스와 부모 연결은 그래프가 소유한 객체 포인터를 사용해 반복 ID 조회를 줄이되 기존 ID 순서를 유지한다. 인덱스에서는 `FlushDestroyed()`가 메모리를 해제하기 전에 삭제 대상을 제거한다. 외부 Query 스냅샷의 수명은 기존처럼 삭제 확정 전까지다.

렌더러는 `MeshRevision()`으로 MeshActor 구조 변경을 감지한다. 발사체 생성은 메시 목록을 무효화하지 않는다. 정적 의존 목록에서 가시성·월드 변환 버전·원본 정점 구간을 확인하고 바뀐 원본 청크만 정적 VBO 풀에 올린다. 따라서 나무 하나의 이동도 해당 청크의 배치 업로드는 발생하지만 다른 청크 전체를 다시 올리지 않는다. 표시 청크 범위는 패스당 한 번의 glMultiDrawArrays로 제출한다. API 호출 수와 하위 드로우 수는 별도로 기록한다.

부모 직접 수정에 따른 자식 캐시 갱신, 부모 가시성, 삭제/재조회, 단일 객체 변경 시 부분 업로드와 복원 후 warm 업로드 0을 검증했다. 성능과 풀 메모리 비용, 남은 확장 경계는 [2026-10-13 분석 보고서](performance-audit-2026-10-13.md)를 참고한다.
