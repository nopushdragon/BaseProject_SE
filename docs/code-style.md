# 코드 작성 규칙

프로젝트 코드는 줄바꿈을 충분히 사용하는 방식으로 작성한다. 루트 `.clang-format`이 자동 서식의 기준이다. 현재 적용 도구는 clang-format 22.1.3이다.

- 들여쓰기는 공백 4칸. 탭을 사용하지 않는다.
- 함수·클래스·구조체·네임스페이스·조건문·반복문의 여는 중괄호는 다음 줄에 둔다(Allman).
- 조건문과 반복문은 본문이 한 문장이어도 중괄호를 사용한다.
- 한 줄에 여러 실행 문장을 이어 쓰지 않는다.
- 짧은 함수와 람다도 본문을 별도 줄에 쓴다.
- 함수·타입 정의 사이와 접근 지정자 주변에 빈 줄을 둔다. 함수 안에서는 준비·처리·반환 등 의미 단위 사이에 빈 줄을 둔다.
- 한 줄은 100열을 기준으로 나누며, 긴 인수 목록은 여러 줄로 펼친다.
- 포인터와 참조 기호는 타입에 붙인다(`Renderer*`, `const Geometry&`).
- 헤더 순서는 자동 정렬하지 않는다. `.cpp`의 `stdafx.h`를 첫 include로 유지한다.
- 이름·알고리즘·외부 API를 서식 정리와 함께 임의로 변경하지 않는다.

예시:

```cpp
void Example(float dt)
{
    if (dt <= 0.0f)
    {
        return;
    }

    Update(dt);
    Draw();
}
```

적용 대상은 `SimpleGame` 바로 아래의 프로젝트 `.cpp`·`.h`와 `SimpleGame/Shaders`의 `.vs`·`.fs`다. GLSL도 같은 중괄호와 들여쓰기 규칙으로 정리하며 최종 셰이더 컴파일로 확인한다. 외부 라이브러리 `Dependencies`, 빌드 출력, 배포 사본은 제외한다.

PowerShell에서 서식 적용(도구 경로는 설치 위치에 맞춰 변경):

```powershell
$formatter = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe'
$files = @(
    Get-ChildItem SimpleGame -File | Where-Object Extension -in '.cpp', '.h'
    Get-ChildItem SimpleGame/Shaders -File | Where-Object Extension -in '.vs', '.fs'
)
& $formatter -i --style=file $files.FullName
# 변경 없이 검사하려면:
& $formatter --dry-run --Werror --style=file $files.FullName
```

서식 변경 뒤 Debug/Release 빌드와 `--self-test --hidden`을 실행해 C++와 GLSL의 동작을 확인한다.
