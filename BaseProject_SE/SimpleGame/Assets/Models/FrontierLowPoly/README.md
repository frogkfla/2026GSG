# 잿바람 변경지 로우폴리 모델 팩

실시간 3D용 독립 재사용 메시 묶음입니다. 사람형 NPC는 약 3등신 비율이며, 몸통 기준 높이 2.45m입니다.

- `frontier_lowpoly.gltf` + `frontier_lowpoly.bin`: 이름이 보존된 glTF 2.0 메시 라이브러리. 모든 메시는 개별 mesh로 분리되어 있습니다.
- `frontier_lowpoly.blend`: Blender 5.2 편집용 원본. 메시 라이브러리 컬렉션과 네 조합 NPC 및 환경 미리보기 장면을 포함합니다.
- `frontier_lowpoly_preview.png`: 로우폴리 팔레트와 배치 확인용 렌더 미리보기.
- `npc_part_indices.json`: body/hair/outfit 슬롯 인덱스와 24가지 NPC 조합 ID. 인덱스는 각 슬롯 배열 기준 0부터 시작합니다.
- NPC 파츠는 같은 원점, Z-up 모델링 좌표계, 정면 -Y에 맞춰 조립합니다. glTF 루트 노드가 Z-up을 Y-up으로 변환합니다.
- NPC 본체는 성별 체형 실루엣, 얼굴, 기본 바지·장화를 포함합니다. 헤어와 작업 바지/수비대 갑옷/변경지 궁수 장비는 교체 파츠입니다.
- 환경 메시에는 황폐/회복 상태의 오두막·나무·풀, 바위·수로·고대 뿌리 요소가 들어 있습니다.
- 재질은 저채도 흙·마른 목재·잿빛 석재와 회복 녹색을 사용해 잿바람 변경지 분위기에 맞췄습니다.

메시 이름 접두어: `NPC_`, `BLDG_`, `PROP_`, `NATURE_`. 파일 내부의 glTF mesh/node 이름이 자산 식별자입니다.

## 리깅·애니메이션 추가 자산

- `frontier_rigged_characters.blend`: 기존 모델 라이브러리에 NPC 공용 휴머노이드 리그와 몹 7종 리그/키프레임 액션을 추가한 Blender 원본. 열면 `MOB_Art_Preview` 씬에서 몹 라인업을 볼 수 있고, 기존 인물 미리보기는 `Scene`에 남아 있습니다.
- `npc_modular_rig.glb`: 공유 스켈레톤에 바디 2종, 헤어 4종, 의상 3종을 스키닝한 모듈형 NPC와 애니메이션 12개.
- `mob_*.glb`: 몹별 스킨과 이름 붙은 애니메이션이 포함된 독립 GLB. 7종 모두 Idle/Walk/Run/Jump/Turn_Left/Turn_Right, 황혼날개 사냥새는 Fly도 포함합니다.
- `rig_animation_manifest.json`: NPC와 몹의 리그/메시/본/클립 이름, 이동 방식 및 위협·식성 정보.
- `rigged_mob_preview.png`: 일곱 몹의 모델링 미리보기.

몹 구성은 위험한 가시늑대·잿등멧돼지·잿불살무사·황혼날개 사냥새와 초식성 씨앗뿔사슴·덤불토끼·진흙등거북입니다. 사람형 NPC는 15본 공용 리그, 네 발 동물은 네 발 보행 리그, 사냥새는 두 발·날개 리그, 살무사는 몸통 분절 리그를 사용합니다.
