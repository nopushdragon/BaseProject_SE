# 렌더링 배치·메시 캐시 분석 보고서

작성: 2026-09-22. 기준 커밋: e1ff802. 대상: OpenGL 3.3 호환 렌더러.

## 결과

레벨 1, seed 911, 1600×900, 블룸 활성화 기준이다.

| 항목 | 기존 | 변경 후 |
|---|---:|---:|
| 그림자 패스 | 50 calls | 3 calls |
| 월드 패스 | 50 calls | 3 calls |
| 후처리 | 9 calls | 9 calls |
| 합계 | 109 calls | 15 calls |
| 블룸 비활성화 시 합계 | 102 calls | 8 calls |
| 동적 메시 업로드, 동일 캡처 장면 | 58,752 bytes/frame | 1,512 bytes/frame |
| 변경 없는 프레임의 정적 배치 업로드 | 해당 기능 없음 | 0 bytes |

Draw call은 약 86.2%, 해당 장면의 동적 업로드는 약 97.4% 감소했다. 동적 업로드의 기존 수치는 12개 스프라이트 × 6정점 + 2개 원 × 576정점에 정점 크기 48바이트를 곱한 값이다. 변경 후는 14개 인스턴스 × 108바이트다. 플레이 중 개체 수에 따라 달라진다.

일반 실행에서 약 60 FPS를 확인했다. 타이머와 버퍼 교체 대기를 포함한 수치이므로 draw call 감소율을 FPS 증가율로 해석하면 안 된다. 현재 실제 glDrawArrays와 glDrawArraysInstanced 호출을 센다. glDrawBuffer 상태 설정, glBegin/glEnd HUD와 freeglut 글자는 제외한다.

## 기존 병목

1. 캐시된 청크는 49개지만 각 청크의 VAO/VBO가 달라 패스당 49회 제출한다. 그림자와 월드에서 같은 작업을 반복한다.
2. Renderer::Actors가 모든 동적 Actor에 Gather를 호출하여 정점을 생성한다. 원형 범위 표시는 매번 삼각함수와 576정점 생성을 수행한다.
3. 동적 정점 전체에 CPU 월드 변환을 적용한 후 glBufferData로 매 프레임 교체한다.
4. 기존 FPS 로그만으로는 패스별 호출, 업로드량, 청크 변경 프레임의 지연을 구분할 수 없다.

## 적용 구조

### 정적 배치

RenderBatch.cpp의 PrepareStaticBatch가 SceneGraph를 방문해 활성·표시 상태인 MeshActor의 버퍼, 범위, 월드 행렬을 수집한다. 이전 프레임과 정확히 비교해 같으면 기존 배치 VBO를 재사용한다. 스트리밍, 표시 상태, 부모 변환, 개별 변환, 메시 교체가 바뀌면 배치를 재구축한다. GL 핸들 재사용으로 오래된 배치를 사용하는 일을 막기 위해 Release에서도 무효화한다.

원본 청크 정점은 CPU 복사본으로 유지한다. 월드 좌표가 이미 맞는 범위는 연속 복사하고, 변환이 있는 오브젝트만 위치와 역전치 법선 변환을 적용한다. 최종 정적 배치는 그림자·월드 패스에 각각 한 번 제출한다. 기존 청크 GPU 캐시와 Actor 조작은 유지한다.

현재 월드 셰이더는 정점의 material 값과 하나의 아틀라스로 재질을 구분한다. 깊이 테스트가 켜져 있고 일반 반투명 블렌딩을 하지 않으므로 이 배치가 가능하다. 향후 다른 셰이더, 텍스처, 블렌딩, 컬링 상태가 생기면 그 상태 조합별 배치 키를 추가해야 한다. 반투명 오브젝트는 별도 정렬 큐가 필요하다.

### 파일 메시 캐시와 인스턴싱

GeometryActor::Gather는 이제 정점이 아니라 RenderInstances를 출력한다. EmitSpriteInstance와 EmitRingInstance로 로컬 변환과 표현 파라미터를 넣는다. Renderer가 월드 행렬을 합성하고 프리미티브 종류별로 묶는다.

- sprite: 6정점의 고정 판. 방향·애니메이션은 인스턴스 UV 영역으로 지정한다.
- ring: 96분할, 576정점의 고정 원형 토폴로지. 반지름·두께는 셰이더에서 적용한다.
- 각 인스턴스: 행렬 64 + 색상 12 + UV 16 + 파라미터 16 = 108바이트.
- 플레이어, NPC, 적, 보스, 발사체, 아이템, 범위 표시는 같은 두 프리미티브를 재사용한다.
- 프리미티브 VBO는 시작 시 한 번 업로드한다. 매 프레임 두 인스턴스 버퍼만 갱신하고 그림자·월드가 함께 사용한다. 종류별 인스턴스가 없으면 제출하지 않는다.

실행 파일 옆 MeshCache/sprite-v1.mesh, ring-v1.mesh를 사용한다. 파일이 없거나 손상되면 시작 시 재생성·저장하고, 다음 실행부터 읽는다. 애니메이션 프레임이나 이동 좌표별 메시를 무한히 캐시하지 않는다. 절차적 배경 청크의 디스크 캐시는 이번 대상이 아니며 기존 메모리 캐시를 유지한다.

파일 헤더는 magic, version, vertex stride, vertex count, FNV-1a checksum이다. 길이·체크섬·유한 수치를 검사하며 정점 수를 헤더로부터 무제한 할당하지 않는다. PID별 임시 파일에 완성한 뒤 교체한다. 쓰기 실패 시 메모리 생성 결과로 계속 실행하고 saved=0을 기록한다. 버전은 정점 레이아웃, 토폴로지, 셰이더 해석이 바뀌면 함께 올려야 한다. 로컬 캐시 형식이며 범용 모델 파일 포맷은 아니다.

## 지속적인 분석 로그

실행 파일 옆 Logs에 세션별 파일을 새로 만든다. 파일명에 시작 시간 값과 PID가 들어가 기존 분석을 덮어쓰지 않는다. 콘솔에 세션 로그 경로를 출력한다. Debug와 Release는 각각 자기 실행 경로에 저장한다.

### render-<session>.log

- schema, cache version, 빌드 날짜/시간, GPU/OpenGL, 초기 seed/해상도.
- cache_hit 또는 cache_miss_or_invalid, 생성 정점 수, 저장 성공 여부.
- 배치 재구축 프레임, Actor 수, 정점 수, 업로드량, 청크 수.
- 1초 단위 실제 FPS, 평균 화면 교체 간격, draw 최소/평균/최대.
- 마지막 프레임의 패스별 draw(그림자/월드/후처리), 인스턴스 수, 업로드량, 누적 배치 재구축, 준비 CPU 시간.

### frames-<session>.csv

매 Draw마다 한 행을 기록한다. 주요 열:

| 열 | 의미 |
|---|---|
| frame, simulation_seconds, monotonic_ms | 렌더 번호, 시뮬레이션 시간, 단조 시계 시간 |
| draw_calls, shadow_calls, world_calls, post_calls | 실제 제출 호출 수 |
| sprites, rings | 두 프리미티브의 인스턴스 수 |
| instance_upload_bytes | 해당 프레임 인스턴스 데이터 전송량 |
| static_upload_bytes | 해당 프레임 병합 배치 정점 전송량 |
| batch_rebuilds, static_vertices | 누적 재구축 횟수, 제출할 정적 정점 수 |
| prepare_cpu_ms | SceneGraph 수집, 배치 재구축, 인스턴스 준비 CPU 시간 |
| render_cpu_ms | 준비부터 HUD까지 Draw CPU 경과 시간, CSV 작성 전 |
| generated_chunks, chunk_cache_hits | 원본 청크 생성·메모리 캐시 재사용 누적 횟수 |
| source_mesh_bytes | 활성·캐시 청크의 원본 정점 용량. GPU와 CPU에 각각 존재 |
| static_batch_bytes | 추가 병합 배치 GPU 정점 용량 |
| width, height, bloom, seed, fog, blur, vignette, exposure | 프레임별 비교 조건 |

CPU 시간은 GPU 타이머 쿼리 결과가 아니다. render_cpu_ms는 swap, 게임 Update, CSV 기록 시간을 포함하지 않는다. CSV의 연속 Draw 간격을 일반 실행 FPS로 대체하지 않는다. 테스트·캡처도 CSV에 기록되지만 일반 Display 루프의 1초 FPS 요약은 없다.

파일 쓰기는 스트림 버퍼를 사용하고 60프레임/1초 요약 시 flush한다. 강제 종료 직전 일부 행은 유실될 수 있다. 로그 생성 실패는 콘솔에 표시하며 게임은 계속 실행한다. 로그는 자동 삭제하지 않으므로 장기 실행 시 보관·정리 정책이 필요하다. MeshCache와 Logs는 Git 제외 대상이다.

### 분석 도구

Python 표준 라이브러리만 사용하는 tools/analyze-render-profile.py를 추가했다.

```powershell
python tools/analyze-render-profile.py x64/Release/Logs/frames-<session>.csv --output artifacts/profiling/analysis-history.jsonl
```

여러 CSV 경로도 받는다. 평균·중앙값·p95·최댓값, 재구축 프레임 수, 변경 없는 프레임과 재구축 프레임의 준비 시간을 구분한다. --output은 JSONL 이력을 덧붙이므로 이전 결과를 유지한다. 실행 중 마지막 불완전 행은 제외하고 개수를 알린다.

## 검증과 비용

RTX 4060 / NVIDIA 591.86 / Windows / Release x64에서 확인했다.

- Debug/Release 빌드, 레벨 테스트, 기존 SceneGraph·청크 캐시·Actor 시각적 변환 테스트 통과.
- 새 BatchTest: 패스당 최대 3회, 블룸 7회 차이, warm 프레임의 정적 재업로드 없음, 프리미티브 VBO 내용·핸들 불변, 인스턴스 업로드 크기, 디스크 재로딩·손상 복구 통과.
- 플레이테스트 seed 911, 42 보스 토벌 통과.
- 최종 seed 911 동일 캡처의 BGR 4,320,000개 값이 모두 일치. 평균 절대 오차 0.
- 시작 장면의 병합 배치는 233,976정점, 11,230,848바이트(약 10.71MiB).

기준 커밋을 artifacts/profiling/baseline에 별도로 빌드하여 동일 --hidden --self-test의 200프레임 스트리밍 벤치마크를 비교했다. 아래는 한 번씩의 관측이며 통계적으로 확정된 성능 보장은 아니다. 경로는 같지만 비동기 청크 완료 시점과 GPU 상태는 변동한다.

| 스트리밍 벤치마크 | 기준 e1ff802 | 최종 배치 구현 |
|---|---:|---:|
| 중앙값 | 9.5673ms | 7.0257ms |
| p95 | 13.0944ms | 19.8066ms |
| 최댓값 | 27.8373ms | 32.5078ms |

중앙값은 감소했지만 p95는 악화됐다. 청크가 바뀔 때 전체 병합 배치를 업로드하는 비용 때문이다. draw call 감소만으로 모든 프레임이 빨라졌다고 결론내릴 수 없다. 기존 벤치마크는 glFinish를 포함하며 일반 실행 FPS와 별개의 측정이다. 원본 출력은 artifacts/profiling/baseline-selftest.log와 batched-selftest.log에 보존했다.

원본 청크 CPU 복사본과 병합 VBO가 추가되므로 메모리 사용량도 증가한다. source_mesh_bytes를 CPU/GPU 각각에 적용하고 static_batch_bytes를 GPU에 더해 정점 메모리를 추정할 수 있다. 렌더 타깃·텍스처·드라이버 할당·컨테이너 용량·일시 병합 CPU 버퍼는 이 추정에 포함하지 않는다. 기존 128MiB 청크 캐시 한도는 원본 GPU 캐시 한도이며 전체 메모리 한도가 아니다.

## draw call 절감 방법과 다음 우선순위

| 방법 | 현재 적용 | 효과와 주의점 |
|---|---|---|
| 같은 상태의 정적 메시 병합 | 적용 | 패스당 49→1. 원본 복사·병합 메모리와 변경 시 전체 업로드 비용 |
| 같은 토폴로지의 인스턴싱 | 적용 | 스프라이트·원별 1회. 서로 다른 형태는 별도 프리미티브 그룹 필요 |
| 아틀라스/정점 material로 재질 통합 | 기존 구조 활용 | 텍스처·셰이더 변경으로 인한 배치 분리 감소 |
| 공간별 배치와 dirty 구간 업로드 | 다음 1순위 | draw가 조금 늘어도 스트리밍 p95를 줄일 수 있음. 현재 전체 병합의 대안 |
| 뷰 프러스텀 컬링·거리별 LOD | 미적용 | 제출 정점·픽셀 수 절감. 그림자는 광원 기준 별도 컬링 필요 |
| GPU 타이머 쿼리 | 미적용 | 그림자·월드·후처리 GPU 비용 분리. 결과는 지연 회수하여 동기화 방지 |
| Multi-draw / indirect | 미적용 | API 호출 수와 논리적 sub-draw 수를 구분해야 함. 낮은 call 숫자만 목표로 도입하지 않음 |
| 후처리 패스 축소 | 미적용 | 현재 9회. 의존성 있는 블룸 ping-pong을 임의 병합하면 결과가 달라짐 |

향후 렌더링 변경마다 동일 seed·해상도·효과·빌드·경로로 cold/warm 실행을 나눠 비교하고, draw뿐 아니라 upload, CPU p95, 메모리, 이미지 회귀를 함께 확인한다. 결과와 원인, 한계, 다음 조치를 performance-journal.md에 날짜별로 추가한다. 원본 세션 로그와 JSONL 이력은 덮어쓰지 않는다.


## 2026-09-28 확장

캠페인의 한국어 스프라이트 UI도 배치 드로우 카운터에 포함한다. CSV schema 3에서 ui_calls를 분리해 post_calls와 중복 집계하지 않는다. 지역별 스프라이트는 프레임마다 메시를 만들지 않고 기존 sprite 인스턴스 그룹에 포함한다. 세부 측정과 새 텍스처 비용은 [성능 이력](performance-journal.md)의 2026-09-28 항목을 참조한다.
