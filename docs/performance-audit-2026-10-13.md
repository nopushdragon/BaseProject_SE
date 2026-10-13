# 프레임 지연 원인 분석 및 개선 — 2026-10-13

## 결과와 측정 범위

렌더러뿐 아니라 Actor/SceneGraph, 주민 판단, 전투 충돌, 내비게이션, 모니터 직렬화, UI 문자열 캐시를 조사했다. 주요 원인은 반복되는 월드 변환·객체 조회, 주민별 위협 검사 안의 중복 좌표 계산, 청크가 바뀔 때 발생하는 전체 정적 배치 재생성과 업로드였다. Debug에서는 이 반복 작업과 JSON 생성 비용이 특히 컸다.

동일한 캠페인 경로로 수정 전후를 비교했다. 정점·표시 인스턴스·청크 수와 기본 효과를 유지하고 계산과 업로드 방식을 변경했다. 아래 시간은 숨김 테스트에서 측정한 **프레임 작업 완료 시간**이며, 화면에 표시되는 FPS가 아니다.

| 빌드 / 구간 | 이전 중앙값 | 이후 중앙값 | 이전 p95 | 이후 p95 | 이전 최대 | 이후 최대 |
|---|---:|---:|---:|---:|---:|---:|
| Release / 마을 | 2.830ms | 1.018ms | 5.535ms | 1.430ms | 7.654ms | 2.050ms |
| Release / 이동 | 2.489ms | 0.974ms | 5.943ms | 1.501ms | 12.519ms | 2.968ms |
| Debug / 마을 | 32.013ms | 4.033ms | 70.465ms | 6.255ms | 81.312ms | 14.470ms |
| Debug / 이동 | 33.692ms | 4.340ms | 71.101ms | 8.434ms | 103.614ms | 23.890ms |

조건:

- Windows, x64, RTX 4060 / NVIDIA 591.86, 1600×900, seed 911. Debug와 Release를 각각 같은 구성끼리 비교했다.
- 기준은 `ca999dc`에 생활 월드·장비·AI 모험가 등 기존 미커밋 변경이 적용된 상태다. 이전 커밋의 작은 마을이나 적은 인구와 비교한 결과가 아니다.
- 새 게임 상태, 초기 주민 144명·AI 모험가 36명·일반 적 360마리. AI 판단과 실제 전투를 유지하므로 진행 중 개체 수는 변한다.
- 60프레임 준비 후 마을 360프레임, 길을 따라 120m 범위의 이동 600프레임을 측정한다. 시뮬레이션 dt는 1/60초이고 이동 구간에서는 수동 방향 발사체를 발사한다. 테스트 플레이어만 무적이다.
- 이동 드라이버는 길 위 통행 가능한 격자 중심으로 플레이어를 옮긴다. 키보드 입력 지연·일반 걷기 속도 측정이 아니라 청크 이동 부하를 재현하는 경로다.
- 기본 그림자·HDR·안개·배경/가장자리 블러·블룸·비네트를 유지한다. 저장 파일을 읽거나 변경하지 않는다. HTTP 전송 대신 같은 JSON 생성 함수를 30 시뮬레이션 프레임마다 실행한다.
- `total_ms`는 Update, JSON 생성, Draw, 명시적 GPU 완료 대기를 포함한다. swap, 타이머 대기, 실제 디스플레이 표시, 브라우저 DOM 갱신은 포함하지 않는다.
- 구성별 전후 한 번씩의 관측이다. 비동기 청크 완료 시점, OS 스케줄링, GPU 상태는 달라질 수 있다. 전체 지역·해상도에서의 성능 보장이나 이 시간의 역수로 계산한 FPS를 제시하지 않는다.

## 원인과 수정

### Actor / SceneGraph

`WorldPosition()`마다 부모를 ID로 찾고 행렬을 다시 만드는 처리가 전투·주민·렌더 수집에서 중첩됐다. 타입 인덱스가 있어도 조회 과정에서 객체와 조상을 계속 해시 조회했다.

- Actor에 월드 행렬과 로컬 변환·부모 버전 캐시를 둔다. 실제 변경이 있을 때만 행렬을 계산하고 `WorldVersion()`을 올린다.
- 기존 공개 `position`, `rotationY`, `scale` 직접 대입을 지원한다. 읽을 때 로컬 값과 부모 버전을 확인하므로 setter 호출 누락으로 변환이 오래 남지 않는다.
- 부모 연결과 타입 조회 인덱스는 SceneGraph 소유 객체의 포인터를 사용한다. ID 순서를 유지해 같은 거리의 충돌 대상 선택과 시뮬레이션 순서를 바꾸지 않는다.
- 지연 삭제 확정 전에 인덱스에서 포인터를 제거한다. Query 결과를 `FlushDestroyed()` 이후까지 보관할 수 없는 기존 수명 규칙은 유지한다.
- MeshActor 구조 변경을 별도 revision으로 추적한다. 발사체나 전리품 생성만으로 정적 메시 목록을 다시 만들지 않는다.

### 주민, 발사체, 내비게이션

주민 144명이 지역 위협 목록을 검사할 때 같은 주민의 위치를 적마다 다시 구했다. 이를 주민당 한 번으로 옮겼다. Debug 마을의 실제 주민 판단 tick 중앙값은 33.065→0.876ms였다. 주민 판단은 기존 10Hz로 유지한다.

발사체는 매 발사체마다 전체 적의 월드 좌표를 조회하던 구조를 바꿨다. 4m 공간 해시와 재사용하는 후보 버퍼에 적·AI·플레이어 충돌체를 한 번 수집한다. 이동 선분의 범위와 최대 충돌 반경에 걸치는 칸만 조회한 뒤 기존 선분 충돌·시야·대상 조건을 확인한다. 가장 빠른 충돌을 고르고, 동률은 기존 객체 순서로 결정하며, 앞선 발사체가 죽인 대상은 다시 검사한다. 음수 좌표와 해시 버킷 충돌도 구분한다.

플레이어 거리장은 0.2초마다 전체 139,345셀 벡터를 할당·초기화하던 처리를 개선했다. 거리 벡터와 BFS 큐를 재사용하고 직전에 방문했던 셀만 비운다. 기존 48셀 탐색 범위와 갱신 주기를 유지하며 맵 전환 시에는 전체를 초기화한다. 같은 맵의 통행 상태 변화도 다음 갱신에서 반영한다.

### 정적 지형 배치와 업로드

이전에는 한 청크가 바뀌어도 활성 지형 전체를 CPU에서 다시 합치고 한 VBO에 전부 올렸다. 변경이 없는 프레임도 전체 씬 순회와 행렬·배치 목록 비교를 반복했다.

지금은 MeshActor 의존 목록과 변환 버전·가시성·원본 정점 구간을 비교하고 변경된 원본 청크만 갱신한다. 공유 VBO 안에 청크별 범위를 예약하며 빈 범위를 병합해 재사용한다. 변경된 범위만 `glBufferSubData`로 올린다. 풀을 늘리거나 조각화를 정리할 때는 GPU 버퍼 복사로 기존 범위를 이동한다. 원본 청크 메시와 기존 디스크 프리미티브 캐시는 유지한다.

| 동일 이동 경로의 지표 | 이전 | 이후 |
|---|---:|---:|
| 프레임당 최대 정적 CPU→GPU 업로드 | 3,443,328bytes | 124,704bytes |
| Debug 정적 준비 중앙값 / p95 | 7.113 / 17.989ms | 0.983 / 3.267ms |
| 실제 glDraw 계열 API 호출 | 16회 | 16회 |

측정 구간 중 변경된 56프레임의 이후 업로드 중앙값은 65,304bytes, p95는 115,200bytes다. 변경이 없는 프레임은 정적 업로드 0이다. 표시 정점은 중앙값 52,899개, 최대 71,736개로 전후 동일했다.

API 호출과 실제 하위 드로우를 구별해야 한다. 지금은 정적 청크들을 패스당 한 번의 `glMultiDrawArrays`에 넣으므로 API 호출은 16회를 유지하지만, 정적 하위 드로우는 기본 장면에서 패스당 49개다. 그림자·월드 각 49개 정적 범위 + sprite 1 + ring 1, 후처리 9 + UI 1로 논리적 드로우는 통상 112개다. 이전 한 덩어리의 정적 draw와 GPU 명령 비용이 같다는 뜻이 아니다. `static_subdraws`를 따로 기록한다.

부분 업로드의 대가로 예약 공간이 생긴다. 이 경로의 정적 풀 예약량은 처음 3MiB에서 최대 6MiB이며, 실제 정점은 최대 약 3.28MiB다. 확장 프레임에는 최대 2,481,120bytes의 GPU 내부 복사가 있었다. 이를 CPU 업로드 감소량에 숨기지 않고 `static_gpu_copy_bytes`, `static_reserved_bytes`로 별도 기록한다. 원본 청크 CPU/GPU 복사본·텍스처·렌더 타깃은 이 풀과 별도다.

### 모니터 JSON과 UI

JSON 생성에서 문자열 스트림으로 수천 개 수치와 문자열을 조립하던 처리를 예약 문자열과 `std::to_chars`로 바꿨다. UTF-8 문자열은 이스케이프가 필요한 부분만 나눠 복사한다. JSON schema 2와 소수 둘째 자리 표현, 주민/지역/사건 필드는 유지한다. 메인 스레드의 완성된 스냅샷을 네트워크에 전달하므로 SceneGraph를 다른 스레드에서 직접 읽는 경쟁 상태를 만들지 않는다.

| 실제 JSON 생성 샘플 중앙값 | 이전 | 이후 |
|---|---:|---:|
| Release / 마을 | 3.351ms | 0.556ms |
| Release / 이동 | 3.439ms | 0.586ms |
| Debug / 마을 | 30.775ms | 8.265ms |
| Debug / 이동 | 32.352ms | 8.692ms |

JSON이 없는 프레임의 0ms로 평균을 희석하지 않고 실제 생성 프레임만 별도로 집계했다. 모니터 샘플 생성은 여전히 메인 스레드 2Hz 작업이며 브라우저 DOM 갱신 방식은 이번에 변경하지 않았다.

UI 문자열 캐시는 배치용 넓은 사각형 전체를 아틀라스에 저장하던 방식에서 실제 글자 픽셀 범위만 저장하도록 바꿨다. 정렬·줄바꿈은 기존 GDI 레이아웃을 사용하고 잘라낸 위치를 보정한다. 피해 숫자와 이름이 추가될 때 아틀라스가 빨리 차서 16MiB 텍스처 초기화와 재래스터가 반복될 가능성을 줄였다. HUD·인벤토리 텍스트와 실제 장착 클릭을 캡처로 확인했다. 아틀라스 교체 자체를 완전히 없앤 것은 아니다.

## 지속 분석용 로그

일반 실행 콘솔은 FPS, glDraw/frame, 표시 간격 p95/최대, Update/스트리밍/모니터/스왑 비용과 정적 하위 드로우 수를 보여 준다. 시작 로그에는 Debug/Release 구성을 기록한다. 표시 간격은 연속 `glutSwapBuffers()` 반환 시각 간격이며 실제 모니터 scan-out이나 입력 지연 측정은 아니다.

`Logs/frames-*.csv`는 schema 5다. 기존 열에 다음을 추가했다.

| 열 | 의미 |
|---|---|
| `update_cpu_ms`, `stream_cpu_ms` | Update와 그 안의 청크 스트리밍 CPU 시간 |
| `navigation_cpu_ms`, `projectile_cpu_ms`, `enemy_cpu_ms`, `resident_cpu_ms` | 시뮬레이션 단계별 CPU 시간. 실행되지 않은 단계는 0 |
| `static_prepare_cpu_ms`, `instance_prepare_cpu_ms`, `ui_cpu_ms` | 정적 준비, 동적 인스턴스 수집/업로드, UI 제출 |
| `monitor_cpu_ms` | 해당 갱신의 JSON 스냅샷 생성 CPU 시간 |
| `previous_present_ms`, `previous_swap_ms` | 앞서 완료된 표시 간격과 swap 호출의 CPU 대기 시간 |
| `static_gpu_copy_bytes` | 해당 프레임의 정적 풀 GPU 내부 복사량 |
| `static_reserved_bytes` | 정적 풀 VBO 예약량. 실제 정점 바이트와 구별 |
| `static_subdraws` | 정적 multi-draw의 하위 범위 수, 패스당 값 |

단계 시간은 중첩된다. `stream_cpu_ms`와 시뮬레이션 단계는 Update의 일부이고 준비·UI는 Draw의 일부이므로 모두 더하면 중복 계산된다. 기존 `ai_tick_cpu_ms`는 마지막 AI tick 값이 여러 렌더 프레임에 반복되므로 `ai_ticks`로 중복을 제거한다. GPU 완료 대기는 일반 실행에 추가하지 않았다.

`--perf-test`의 별도 CSV는 JSON 생성과 GPU 완료 대기를 포함한 통제 실험용이다. `gpu_ms`의 GL elapsed query는 전체 Draw를 감싸므로 GPU가 CPU 명령 제출을 기다린 간격도 포함할 수 있다. 순수 셰이더 비용이나 패스별 GPU 시간으로 해석하지 않는다. 60프레임 준비는 분석 대상에서 제외하며 주기 작업은 활성 샘플 통계도 출력한다.

## 재현 및 원본

저장소 루트에서 빌드 후 아래 예로 숨김 Release 캡처를 실행한다. 출력 파일을 구별해 과거 결과를 보존한다. Debug 비교는 실행 파일 경로만 해당 구성으로 바꾼다.

```powershell
New-Item -ItemType Directory -Force artifacts/perf-audit | Out-Null
$perfProcess = Start-Process -FilePath .\x64\Release\SimpleGame.exe -ArgumentList '--hidden --seed 911 --perf-test artifacts/perf-audit/recheck-release.csv' -WindowStyle Hidden -RedirectStandardOutput artifacts/perf-audit/recheck-release.log -RedirectStandardError artifacts/perf-audit/recheck-release.err -PassThru
$perfProcess.WaitForExit()
$perfProcess.ExitCode
python tools/analyze-runtime-profile.py artifacts/perf-audit/recheck-release.csv --output artifacts/perf-audit/recheck-summary.json
```

일반 렌더 로그는 `python tools/analyze-render-profile.py <frames.csv> --output artifacts/profiling/analysis-history.jsonl`로 누적 분석한다.

이번 원본은 로컬 `artifacts/perf-audit/`에 보존했다. 생성 산출물은 Git에서 제외한다.

- `baseline-release.csv`, `baseline-debug.csv`: 계측을 붙인 수정 전 코드의 측정. 기준 소스는 `baseline-source/`에 보존.
- `optimized-release-2.csv`, `optimized-debug-2.csv`: 최종 최적화 측정. `comparison.json`은 위 네 파일의 통계.
- 연결된 frame CSV: Release 기준 `frames-17918739790174752-57956.csv`, 이후 `frames-17918752098296522-54928.csv`; Debug 기준 `frames-17918740940880333-57420.csv`, 이후 `frames-17918754277144627-30352.csv`. 각 실행 구성의 `x64/<configuration>/Logs/`에 있다.
- 캠페인 회귀: `campaign-final-release.log`, `campaign-debug.log`. 전체 레벨·렌더 회귀: `level-test.log`, `self-test.log`.
- 모니터: `monitor-api.log`, `monitor-live.log`. 화면: `verified*.bmp`.

## 검증과 남은 범위

Release/Debug x64 빌드와 양쪽 여섯 지역 캠페인 완주·저장·보상·장비 검사를 통과했다. 월드 변환 캐시의 직접 수정/부모 변경, BFS 재사용과 맵 변경, 음수 칸 경계의 다중 발사체 충돌 순서, JSON 제어 문자·한글 보존 검사를 추가했다.

기존 레벨·Actor 시각 변환·부모 가시성·청크 재방문/퇴출·디스크 캐시 손상 복구·HDR/안개/블러/비네트·리사이즈·종료 회귀도 통과했다. 새 배치 검사는 객체 하나를 옮겼을 때 관련 청크 이하만 업로드하고, 복원 후 warm 업로드가 0인지 확인한다. 120 warm 캠페인 프레임은 16 API 호출과 정적 업로드 0을 유지했다.

모니터는 별도 숨김 프로세스와 포트 18765에서 실제 HTTP/JSON을 검증했다. 인구 합계, UTF-8, 시퀀스/행동 변화, health, Host/메서드/경로 제한, 지연 클라이언트 처리를 통과했다. 테스트 프로세스만 종료했다. GLUT 숨김 상태에서 표시 콜백이 없으면 API의 FPS/draw 값은 0일 수 있으며 성능 벤치마크 결과와 혼동하지 않는다.

후속 분석 범위:

1. Debug 이동 최대 23.890ms가 남았다. JSON 활성 샘플 최대는 17.541ms로 주기적 스파이크의 후보이며, Debug에서 모든 프레임이 16.67ms 안에 끝났다는 결과가 아니다.
2. 던전 진입/종료의 스트리밍 대기, 모든 지역의 긴 이동·대규모 전투, 저사양 GPU와 다른 해상도는 이번 120m 경로로 대표하지 않는다.
3. 공개 변환 필드의 직접 수정을 지원하기 위해 정적 의존 목록은 여전히 확인한다. 매우 많은 상주 Actor에서 이벤트 기반 변경 전파를 도입하려면 API 수명·변경 규칙을 먼저 정해야 한다.
4. GPU 패스별 지연 회수 타이머, 프러스텀/그림자 컬링, 브라우저 DOM 부분 갱신은 미구현이다. 현재 GPU query는 테스트용 전체 구간만 측정한다.
5. 일반 전경 플레이의 표시 간격과 실제 입력 체감은 사용자 작업을 방해하지 않기 위해 자동 조작하지 않았다. 다음 일반 실행의 schema 5 로그로 CPU 작업, swap 대기, 주기 작업을 구별할 수 있다.
