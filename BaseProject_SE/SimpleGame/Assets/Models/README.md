# 모델 에셋 로딩

게임 런타임은 `model_assets.txt`를 읽어 Blender에서 내보낸 glTF 2.0 또는 GLB 2.0 파일을 로드합니다. 모델 목록과 파일 경로는 TXT만 수정하면 갱신할 수 있습니다.

## 카탈로그 형식

```text
id|category|relative model path|mesh name
```

경로는 `Assets/Models` 폴더 기준입니다. 예를 들어 `FrontierLowPoly/mob_thornwolf.glb`처럼 기록합니다. 마지막 열에 `BLDG_*`, `NATURE_*`, `NPC_*`처럼 접두어 뒤에 `*`를 붙이면 해당 파일 안에서 접두어가 같은 모든 메시를 자동 등록합니다. 개별 몹은 파일별 메시 이름을 적습니다. ID는 게임 코드에서 찾을 때 사용할 문자열입니다.

새 에셋을 추가할 때는 GLB 파일(또는 glTF와 같은 이름의 BIN 파일)을 이 폴더 아래에 두고 TXT에 한 줄을 추가합니다. 기존 glTF mesh/node 이름을 식별자로 사용하므로 Blender에서 이름을 바꾸면 TXT도 함께 갱신해야 합니다. 같은 이름의 새 메시가 들어오면 prefix 항목으로 자동 검색됩니다.

## 로더 지원 범위

- 삼각형 메시의 POSITION, NORMAL, TEXCOORD_0, JOINTS_0, WEIGHTS_0와 인덱스
- glTF 기본 재질의 baseColorFactor
- 노드 계층과 TRS, skin joint 목록 및 inverse bind matrix
- 애니메이션 클립, 대상 본, 경로, 보간 방식 및 키프레임 데이터
- LINEAR, STEP 및 CUBICSPLINE 애니메이션 포즈 샘플링 (재생 시 loop 옵션 제공)

Blender 원본 `.blend`는 편집 파일이며 런타임 입력은 아닙니다. 리그와 애니메이션 메타데이터는 `FrontierLowPoly/rig_animation_manifest.json`을 참고합니다. 현재 게임의 기존 2D 렌더링은 유지되며, 이 로더는 메시와 포즈를 런타임에서 사용할 수 있도록 적재합니다.
