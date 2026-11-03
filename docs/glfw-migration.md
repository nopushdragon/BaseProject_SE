# FreeGLUT → GLFW 전환 및 성능 검증

작성: 2026-11-03. 비교 기준 소스: `a2cc8fe`.

## 변경 내용

`WindowHost`가 GLFW 창·OpenGL 컨텍스트·이벤트·입력을 관리한다. 렌더러는 기존 OpenGL
3.3 호환 프로필과 GLEW, HDR/후처리, 배치, 모델 캐시를 그대로 사용한다. 렌더러의 GPU
자원과 작업자를 먼저 해제한 뒤 창·컨텍스트를 파괴한다. Esc와 창 닫기를 같은 수명 관리
경로로 처리하며 초기화 실패도 종료 코드로 보고한다.

- WASD/방향키, 양쪽 Shift, Space, Enter/키패드 Enter, Tab, 숫자, 확대/축소와 효과 키를
  GLFW 키 이벤트로 연결한다. repeat 이벤트는 명령을 재실행하지 않는다.
- 마우스 방향 공격·우클릭 상호작용·인벤토리 클릭을 유지한다. 창 좌표를 실제 framebuffer
  픽셀로 바꾸므로 DPI 배율이 달라도 조준과 UI가 같은 좌표계를 사용한다.
- 포커스/커서 이탈·최소화·닫기 때 입력을 해제한다. Windows 전역 키 상태를 매 프레임
  조회하던 코드를 제거했다. 크기 변경은 이벤트를 모아 한 번 적용한다.
- 최소화/0 크기에서는 시뮬레이션과 그리기를 중단하고 100ms 이벤트 대기를 사용한다.
  모니터 서버는 유지하며 복귀 때 시간 기준을 재설정해 긴 `dt`가 생기지 않게 한다.
- 60Hz deadline을 사용하고 update/draw/swap 시간을 포함해 다음 프레임을 예약한다.
  VSync는 명시적으로 0으로 설정해 CPU 제한과 이중 대기하지 않는다. Windows 고해상도
  waitable timer와 메시지 대기로 기다리므로 마지막 1ms를 busy-spin하지 않는다.
  구형 Windows에서는 일반 timer/1ms 해상도로 대체하고 종료 시 해상도 요청을 반납한다.
- 레거시 미리보기의 FreeGLUT bitmap 글꼴은 Arial 12/18px의 GDI/WGL 글꼴 캐시로
  교체했다. 각 크기당 한 번 생성하고 문자열을 재사용 가능한 display list로 출력한다.
  캠페인의 기존 한국어 스프라이트 UI는 같은 경로를 사용한다.

## 라이브러리와 다른 PC의 빌드

`ThirdParty/GLFW`에 공식 **3.5.1 전체 소스 배포본**, 헤더, CMake, 문서·예제·테스트,
라이선스, 출처와 ZIP SHA-256을 포함했다. upstream 소스는 수정하지 않았다.
[라이브러리 포함 내역과 빌드 설정](../ThirdParty/GLFW/INTEGRATION.md).

솔루션의 프로젝트 참조가 GLFW 정적 라이브러리를 먼저 빌드한다. Debug/Release와
Win32/x64마다 출력·중간 폴더와 CRT 설정을 분리했다. 별도 GLFW 설치·네트워크·패키지
관리자·CMake·GLFW DLL은 필요하지 않다. 기존 FreeGLUT 헤더·라이브러리·DLL은 제거했다.

필요 도구는 Visual Studio C++ 데스크톱 개발, MSVC v143(또는 v145), Windows SDK 10,
Python 3.10 이상이다. LowPoly 원본이 같으면 커밋된 모델 캐시를 사용하므로 Blender는
실행하지 않는다. Windows 게임 전체의 Linux/macOS 포팅은 이 변경의 범위에 포함하지 않는다.

```powershell
MSBuild.exe SimpleGame.sln /m /p:Configuration=Release /p:Platform=x64
MSBuild.exe SimpleGame.sln /m /p:Configuration=Debug /p:Platform=x86
x64/Release/SimpleGame.exe --hidden --window-test --campaign-test
x64/Release/SimpleGame.exe --hidden --self-test
x64/Release/SimpleGame.exe --hidden --level-test
x64/Release/SimpleGame.exe --hidden --playtest
```

Python이 PATH에 없다면 `/p:LowPolyPython=<python.exe 경로>`를 지정한다. 모든 GLFW
include/library/project 경로는 저장소 기준이다. 생성된 `ThirdParty/GLFW/build`는 커밋하지
않으며 해당 `.lib`를 만드는 모든 소스와 프로젝트를 커밋한다.

## 성능 측정

NVIDIA GeForce RTX 4060, OpenGL 4.6.0/NVIDIA 610.88, Release x64, seed 911,
1600×900에서 기존 FreeGLUT 실행 파일을 별도 보존하고 GLFW와 순차 ABBA로 비교했다.
동시에 컴파일하거나 다른 게임 테스트를 실행하지 않았다. 원시 CSV·로그는
`artifacts/glfw-migration/comparison-final/`, 숫자와 SHA-256은
[비교 데이터](glfw-migration-metrics-2026-11-03.json)에 기록했다.

| 측정값 | FreeGLUT | GLFW |
|---|---:|---:|
| 캠페인 마을 total 중앙값 평균 | 1.203ms | 1.189ms |
| 캠페인 이동 total 중앙값 평균 | 1.171ms | 1.164ms |
| 마을 GPU 중앙값 평균 | 0.623ms | 0.622ms |
| 이동 GPU 중앙값 평균 | 0.566ms | 0.566ms |
| 캠페인 draw calls/frame | 26 | 26 |
| 실제 루프 FPS 중앙값 평균 | 59.9 | 60.0 |
| 실제 루프 1초 창별 p95 간격의 중앙값 평균 | 30.65ms | 17.10ms |
| 실제 루프 프로세스 CPU, 한 코어 환산 | 22.72% | 17.12% |

캠페인 렌더 검증은 60프레임 warm-up 후 960프레임(마을 360, 이동 600)을 실행하며
GPU 완료를 기다린다. 각 백엔드 2회다. 이 수치를 실제 화면 표시 FPS로 해석하지 않는다.
평균은 각 실행의 중앙값 2개를 평균한 값이며 작은 시간 차이를 성능 향상으로 단정하지 않는다.

실제 루프 검증은 레거시 마을에서 update/draw/swap/wait를 12초씩 2회 실행했다.
FreeGLUT는 숨김 창의 redisplay를 생략하므로 양쪽 모두 화면 밖(-32000)의 창을 활성화나
작업 표시줄 항목 없이 매핑했다. 사용자 화면에 창을 올리지 않았다. 처음 두 1초 표본을
제외했으며 CPU 값은 초기화를 포함한다. 이는 실제 모니터의 표시 지연/VSync 측정이 아니다.
FreeGLUT의 평균 FPS는 약 60이지만 간격이 흔들렸고 GLFW는 약 60FPS와 짧은 p95를
함께 유지했다. 이 조건에서 렌더 비용·드로 콜·프레임 간격의 성능 저하는 관측되지 않았다.

비교 도구는 자신이 실행한 PID와 게임 제목의 창에만 WM_CLOSE를 보내고 종료 코드를 기록한다.
기준 FreeGLUT 실행은 닫기 때 두 번 모두 1을 반환했으며 새 GLFW 실행은 두 번 모두 0으로
정상 종료했다. 새 백엔드의 비정상 종료는 비교 도구의 실패로 처리한다.

```powershell
python tools/compare-window-backends.py --before <보존한-FreeGLUT-exe> --after <GLFW-exe> --output artifacts/backend-comparison
```

두 실행 파일은 각자 옆에 Assets/Shaders와 필요한 DLL을 갖춰야 한다. 도구는 저장을
사용하지 않는 마을 모드로 실제 루프를 측정한다.

## 검증 기록

- Release/Debug × x64/x86 솔루션 빌드 통과, 새 빌드 로그에 경고/오류 없음.
- Release x64: 창·입력/리사이즈, 일곱 마을·보스·한국어 UI·장착·전송석, self/level/play
  회귀 통과. 레거시 글꼴 캡처를 확인했다.
- `--window-test`는 실제 framebuffer resize와 컨텍스트, 키/repeat/양쪽 Shift,
  포커스·커서 이탈, 최소화·복원/0 크기, 명령 매핑과 종료 플래그를 검사한다.
  입력은 같은 콜백을 직접 호출하며 실제 키보드나 마우스 입력을 보내지 않는다.
- 실제 150%/200% DPI 모니터 이동은 이 PC에서 재현하지 않았다. 픽셀 좌표 변환을 적용했고
  실제 framebuffer 크기 변경은 검증했다.
- Debug x64 창·캠페인 전체 검증과 x86 Release/Debug 창 검증 통과. Debug 캠페인은
  첫 120초 제한을 넘겨 제한을 360초로 늘린 뒤 정상 완료했다. 해당 재실행은 성능 측정과
  겹치지 않았으며 타임아웃을 기능 통과로 처리하지 않았다.
- staged Git tree만 archive하여 공백이 포함된 새 경로에 추출하고, 실행 파일·생성된 GLFW
  라이브러리·FreeGLUT DLL 없이 Release x64를 빌드했다. 모델 캐시가 hit하여 Blender나
  추가 다운로드 없이 성공했다. 그 결과물을 `C:/` 작업 디렉터리에서 실행한 창·캠페인·self
  검증도 통과했다. 다른 PC 자체에서의 검증은 아니며, 숨은 로컬 파일 의존성을 확인한 것이다.
- 실행 파일의 PE import 목록에서 FreeGLUT/GLFW DLL 의존성이 없음을 확인했다.
  포함한 upstream 원본 353개 파일은 공식 ZIP과 바이트 단위로 대조했다.

## 2026-11-03 — Visual Studio 디버그 콘솔 시작 실패 수정

후속 실행에서 VS가 “Microsoft Visual Studio 디버그 콘솔을 시작할 수 없습니다”를 표시했다.
동일 Debug 실행 파일을 직접 실행한 `--hidden --window-test`는 0으로 종료했다. 관측한
실패 지점은 게임의 GLFW 초기화가 아니라 IDE의 콘솔 실행 경로다. VS 콘솔 구성 요소
자체의 실패 원인까지 확인한 것은 아니며, 게임이 해당 런처를 요구하지 않게 수정했다.

네 가지 구성 모두 `/SUBSYSTEM:WINDOWS`와 `/ENTRY:mainCRTStartup`을 사용한다.
CRT의 초기화·`main(argc, argv)`·정적 객체 종료 처리를 유지하면서 실행 파일의 PE 형식을
GUI로 바꾼다. [Microsoft의 subsystem 설명](https://learn.microsoft.com/en-us/cpp/build/reference/subsystem-specify-subsystem)
및 [CRT 진입점 설명](https://learn.microsoft.com/en-us/cpp/build/reference/entry-entry-point-symbol).

진단 콘솔은 게임 내부에서 부모 콘솔에 연결하거나 새로 생성한다. 생성 실패는 게임 시작을
막지 않으며 Logs의 launcher-output/launcher-errors 파일로 대체한다. 이미 연결된 파일과
파이프는 교체하지 않는다. 숨김 실행에서는 새 콘솔을 생성하지 않는다. 소유한 콘솔만 종료 때
해제한다. FPS 로그는 디버거 연결 시 `OutputDebugStringA`로 VS 출력 창에도 전달한다.
[AllocConsole의 GUI 지원과 표준 핸들 동작](https://learn.microsoft.com/en-us/windows/console/allocconsole).

검증 결과는 `artifacts/debug-launch-fix/`에 보관했다.

- x64/x86 Debug/Release 빌드 성공. 네 실행 파일의 PE subsystem이 Windows GUI(2)임을 확인.
- `tools/test-debug-launch.cpp`가 `DEBUG_ONLY_THIS_PROCESS`로 각 실행 파일을 시작하여
  초기 breakpoint를 처리하고, 창·입력 테스트의 정상 종료(0)를 확인했다. 테스트 자식만 디버깅한다.
- 출력 리다이렉션, 잘못된 인자의 종료 코드 2, Release 캠페인/self 회귀 및 960프레임 성능 검증 통과.
  성능 검증은 24~26 draw calls/frame으로 기존 최대 26회 예산을 유지했다.
- 콘솔·표준 입출력을 상속하지 않는 detached GUI 실행도 정상 종료했고 파일 로그에 PASS가 남았다.
- VS UI의 F5 자체를 자동 조작한 검증은 포함하지 않았다. 기존 VS 세션에서 프로젝트 변경
  알림이 나오면 다시 로드한 뒤 실행한다.

네이티브 디버거 검증 도구는 MSVC Developer Command Prompt에서 빌드할 수 있다.

```bat
cl /nologo /EHsc /std:c++17 tools\test-debug-launch.cpp /Fo:artifacts\test-debug-launch.obj /Fe:artifacts\test-debug-launch.exe
artifacts\test-debug-launch.exe "F:\path\to\x64\Debug\SimpleGame.exe" "artifacts\debug-child.log"
```
