# 커밋 복원 결과

기준 커밋: `ca999dc` (2026-09-22). 기존 커밋을 수정하거나 force push하지 않고 후속 커밋을 추가한다.
AuthorDate는 역사적 체크포인트이고 CommitDate는 2026-10-21 실제 생성 시각이다.
최종 LowPoly 커밋은 실제 작업 시각을 사용한다.

| 체크포인트 (한국 시간) | 복원 커밋 | 내용 |
|---|---|---|
| 2026-09-28T19:29:59+09:00 | `03061c4d2f55` | feat(campaign): connect six story regions and boss instances |
| 2026-09-29T20:50:00+09:00 | `adad5e445e50` | docs(progress): preserve the September 29 campaign checkpoint |
| 2026-10-05T19:15:00+09:00 | `bfbab66d16c3` | docs(progress): record unchanged October 5 checkpoint |
| 2026-10-06T20:50:00+09:00 | `0a24c01fe847` | feat(world): expand regional fields and add local JSON monitoring |
| 2026-10-12T19:15:00+09:00 | `b382b9c8f0b9` | fix(world): stabilize ambient behavior and expose monitor health |
| 2026-10-13T21:00:00+09:00 | `f5fffd9b4c8b` | feat(rpg): complete equipment, autonomous adventurers and performance fixes |
| 2026-10-19T19:15:00+09:00 | `3c769371b1b9` | docs(progress): record unchanged October 19 checkpoint |
| 2026-10-20T17:47:00+09:00 | `981cce4ee387` | feat(settlements): add seven villages, households and discovered waystones |

9/28~10/19 소스는 대화의 파일 쓰기/패치 기록을 별도 디렉터리에서 재구성했다.
원래 명령 전체를 재실행하지 않고 파일 편집만 반영했으며 네트워크/게임 실행/프로세스 종료
명령은 재생하지 않았다. 당시 바이너리 그림 파일은 보존된 원본에서 복구했다.
9/29·10/6·10/12·10/13 스냅샷을 각각 빌드하고 캠페인 테스트를 실행했다.
게임 소스가 같은 10/5·10/19는 직전 검증 상태를 유지한다.

10/13 복원에서 반복 편집으로 초기 아이템과 드랍 코드가 중복된 부분 두 곳을 보존 사본과
대조해 제거했고, 프로젝트 등록에서 빠진 WorldEvents.cpp/PerformanceMetrics.h를 복구했다.
10/12도 WorldEvents.cpp 등록을 복구했다. 따라서 이것은 검증 가능한 진행 단계의 복원이며
당시 디스크 상태의 완전한 바이트 단위 복사라고 주장하지 않는다.

10/20 첫 커밋은 모델 통합 전에 보존한 실제 코드 사본으로 구성했다. 마지막 커밋에는
10/20부터 작업한 Blender 변환·모델 로더·GPU 스키닝·장비/전투 연결과 원본 Art/LowPoly를 포함한다.
상세 완료 상태와 제한은 각 커밋의 progress-checkpoints.md에 함께 남긴다.
검증 원본은 로컬 artifacts/lowpoly/history-build-*.log와 history-test-*.log에 보존한다.
