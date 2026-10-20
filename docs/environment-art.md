# 환경 그래픽 — 단순한 픽셀 스타일

2026-10-06. 기존 게임 화면과 NPC 시트를 기준으로 재제작한 마을 집·지면 스프라이트다. 캐릭터보다 배경의 질감이 복잡해지지 않도록 큰 색면, 제한된 명암, 단순한 지붕·문·창문을 사용한다. 지역색과 따뜻한 창문으로 마을의 성격을 구분한다.

## 원본과 지역별 구성

- [집 18종 PNG](../SimpleGame/Assets/village-houses-simple.png): 1536×1024 RGBA. 열은 재울/밀하/검은못/물잠/백서원/문턱, 행은 단층/2층/별채형이다.
- [지면 24종 PNG](../SimpleGame/Assets/regional-ground-simple.png): 1024×1536. 행은 여섯 지역, 열은 흙/풀/흙길/돌길이며 각 셀은 256×256이다.

| 지역 | 배경의 주색과 특징 |
| --- | --- |
| 재울 | 회청색 지붕, 녹회색 벽, 차분한 숲 바닥 |
| 밀하 | 황토색 초가지붕과 곡창의 카키색 지면 |
| 검은못 | 숯빛 지붕, 굴뚝, 회갈색 흙과 돌 |
| 물잠 | 청록색 지붕, 작은 난간, 젖은 녹회색 지면 |
| 백서원 | 회보라색 지붕, 아치형 문, 보랏빛 회색 바닥 |
| 문턱 | 적갈색 지붕과 버팀목, 올리브 갈색 지면 |

## 적용 구조

- `EnvironmentArt.cpp`: 실행 파일 옆 `Assets`에서 WIC로 PNG를 한 번 읽는다. CPU 원본은 불변 캐시로 공유한다. 집은 행별 투명 열의 간격에서 실제 윤곽을 찾아 UV를 계산한다. 생성 이미지의 넓은 지붕이 명목상 256px 칸 경계를 넘더라도 옆집 일부가 섞이지 않는다. 알파 128 이상을 윤곽으로 사용한다.
- `EnvironmentRender.cpp`: 집은 RGBA8 텍스처 하나, 지면은 24층 texture array 하나다. 지면 밉맵은 층별로 생성해 옆 지역 셀이 섞이지 않는다. mirrored repeat와 월드 좌표 UV로 반복 경계를 연결한다. 두 PNG 원본 파일은 변형하지 않는다.
- 집은 고정 카메라를 향한 알파 컷아웃 판으로 3D 월드에 배치한다. 지형·식생·바위·랜드마크는 기존 3D 구조를 사용한다. 집마다 `MeshSection`을 통해 Actor/SceneGraph에 등록되며 정적 배치에 합쳐진다.
- 지면 메시 격자는 2m, 텍스처 반복은 4m다. 이웃 격자는 UV와 흙/풀/길 혼합 가중치를 공유한다. 마을에서 돌길이 강해지고 외곽에서는 흙길로 이어진다. 지역 경계는 64m 폭으로 색을 섞는다.
- `World.fs`의 material 10은 지면, 11은 집이다. 지면의 vertex color는 RGB 색 대신 혼합 가중치로 사용한다. 집은 alpha discard와 따뜻한 창문 발광을 적용하고, `Shadow.fs`도 동일 알파로 그림자 윤곽을 자른다. 기존 캐릭터/발광 스프라이트 8/9와 분리했다.
- 새 평면 재질에는 그림자 PCF의 수신면 깊이 편차를 감안한 bias를 적용해 대각선 줄무늬를 줄였다. 안개·배경 블러·비네트의 기존 설정을 유지한다.
- 추가 GPU draw 없이 기존 정적 배치를 사용한다. 초기 PNG 읽기/GPU 업로드 이후 매 프레임 이미지 디코딩이나 메시 생성은 없다. 청크가 생성/변경될 때만 해당 정적 메시를 만든다.

## 배치와 이동

집 후보는 길·다른 집과의 간격을 확인하고 배치한다. 물리적 바닥 면적뿐 아니라 고정 카메라에서의 지붕 높이와 화면 투영 간격도 고려한다. 마을별 집 수는 11/14/17/17/20/23채다.

`BuildingFootprint`는 충돌 영역, `BuildingClearance`는 식생과 바위의 배치 제외 영역이다. 지붕 뒤쪽과 출입구 앞에 여유를 두고 동일 규칙을 맵 장애물 생성과 렌더 메시 생성에 적용한다. 단순히 바위를 감추고 충돌만 남기는 방식이 아니다.

## 검증과 재현

Release/Debug x64 빌드 및 `--campaign-test --hidden --monitor-port 0`으로 원본 크기, 18개 집 윤곽, 공유 타일 UV, 화면상 집 간격, 모든 마을의 집 수, 식생 메시 경계, NPC 54명의 생성 위치와 실제 여섯 지역 여정을 검증한다. `--self-test`, `--level-test`로 기존 모드와 HDR/블러/안개/그림자/캐시를 회귀 검사한다.

```powershell
.\x64\Release\SimpleGame.exe --campaign-test --hidden --monitor-port 0 --seed 911 --capture artifacts/rendering/simple-environment.bmp
```

마을 6곳, 보스 방 6곳, 대화, 주변 필드, 산길의 BMP 캡처를 저장한다. PNG 미리보기는 `artifacts/rendering/simple-environment-town-0.png` 등에 있다. `artifacts`는 Git에 포함하지 않는다. 성능 측정 조건과 결과는 [분석 이력](performance-journal.md)에 기록한다.

빌드 후 `Assets`의 두 PNG가 exe 옆으로 복사된다. 배포할 때 `Assets`, `Shaders`, `Monitor`, DLL을 함께 포함해야 한다. 원본 아틀라스의 행/열 구성이나 집 비율을 바꾸면 윤곽 추출과 카메라 배치 간격 검사를 다시 실행한다.

## 이미지 제작 기록

내장 `image_gen` 도구로 생성했다. 실제 마을/필드 렌더링과 NPC 스프라이트 시트를 스타일 참고로 제공했다. 아래는 최종 생성 프롬프트 원문이다. 사실적인 이전 시안은 런타임 자산에서 제외했다.

### 집 아틀라스 프롬프트

```text
Create a NEW HOUSE SPRITE ATLAS for the existing game. The two input images are STYLE REFERENCES ONLY, not images to edit: image1 shows the actual game, image2 shows its very simple NPC sprites. Match the NPCs' simple chunky shapes, sparse pixels, flat colors and muted palette. The earlier detailed realistic house art was rejected; do not imitate it.
Output transparent PNG, SIX columns by THREE rows, exactly 18 houses. 1536x1024 canvas. Precisely isolated regular cells, 256px wide; rows 0..340,341..681,682..1023. Keep each house comfortably inside its own cell with at least 20px clear padding, NO touching neighbouring cell, NO labels.
CRITICAL STYLE: each building should look designed on a tiny approximately 32x40 pixel grid and enlarged with nearest-neighbour. Very large visible pixel blocks, flat opaque fills, max 8 to 10 colors per house, at most TWO tones per surface. Large simple triangular/trapezoid roof, simple rectangular walls, one plain door and one/two tiny square amber windows. A few timber beams only. Almost NO SURFACE TEXTURE. No individual shingles, no brick texture, no wood grain, no tiny decorative props. No painted texture, no gradients, no grain, no realistic lighting, no blur, no photorealism, no render, no intricate outlines. Keep the same low-detail visual language as the reference NPCs. Muted dusk palette, not oversaturated.
View: frontal orthographic sprite with a little roof top visible; very small right side, no exaggerated isometric perspective. Clean silhouettes and transparent empty background. All houses grounded at same baseline per row.
Columns: 1 forest village muted sage/blue-grey roofs, cream simple walls; 2 farming village dull ochre thatch and tan walls; 3 mining village charcoal roof and grey-brown walls with simple square chimney; 4 lake village faded teal roof and green-grey walls with short wooden porch; 5 archive village desaturated mauve roof and pale grey walls, small arched door; 6 frontier village muted russet roof and brown stone-tone walls, few dark support beams.
Rows: 1 small cottage, 2 taller narrow two-storey home, 3 wide cottage with side annex. Variation through SILHOUETTE, roof color, door/window arrangement rather than detailed texture.
Only 18 house cutouts. No people, no landscape, no terrain tiles, no cast shadows, no glow bloom; amber windows are simple colored squares.
```

### 지면 아틀라스 프롬프트

```text
Create a NEW GROUND TILE ATLAS that matches the attached SIMPLE game screenshot and tiny flat-colored NPC sprite reference. These images are references only; do not edit the screenshots. The user explicitly rejected realistic, intricate textures. Keep the same extremely simple chunky pixel-art style as these NPCs.
ONE portrait opaque PNG 1024x1536: exactly FOUR columns by SIX rows, each cell a square 256x256, perfectly regular grid edge-to-edge. No borders, margins, dividers, labels or text.
Each cell must look like a tiny 16x16 or 32x32 pixel tile enlarged with nearest-neighbour: broad flat color areas, only 3-4 closely related colors, sparse chunky 1-3-pixel marks. NO fine noise, no photorealism, no naturalistic rocks, no realistic grass blades, no painted detail, no gradients, no directional light, no shadows. Flat overhead tileable ground. At least 85% of each dirt/grass cell is a calm uninterrupted base color, with just a FEW simple pixel speckles or two-pixel grass tufts.
Columns for every row:
1 plain earth with a few muted coarse flecks;
2 same earth with a few sparse simple short-grass pixel marks (not covered in dense grass);
3 worn footpath: nearly flat smoother matching earth, occasional tiny square pebble;
4 simple irregular rounded-square cobbles, only about 4x4 stones per cell, matching the dirt color and brightness, subtle soil gaps, no dark black grout. Not bright modern brick pavement.
Rows:
1 woodland refugee village: desaturated sage olive ground, grey-green path and mossy cobbles.
2 farming village: muted khaki-ochre earth, dull olive grass, khaki-grey stone.
3 mining village: muted grey brown ground, sparse dark sage weeds, grey-brown cobbles.
4 lake village: grey teal-green damp ground, sparse dull teal grass, green-grey cobbles.
5 archive village: muted lavender-grey earth, pale grey-sage grass, grey mauve cobbles.
6 frontier village: grey olive-brown earth, subdued green flecks, desaturated brown-grey cobbles.
Critical: all four tiles in a row have VERY SIMILAR average brightness and hue so stone paths belong naturally to the adjacent ground. Pixel-simple, minimal, calm readable backing for the existing tiny low-detail characters. The 24 cells are actual seamless repeating material tiles, not isolated patches or landscape drawings.
```
