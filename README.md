# kinetic-home

*Robotic Living Architecture*

**작업을 잠시 멈추고 운동 매트를 펼칠 때, 책상 위의 물건을 어디까지 치워야 할까?**

kinetic-home은 레일을 따라 움직이는 모듈 가구로 생활공간을 바꾸는 방법을 연구한다. 모니터와 배선은 제자리에 두고 빈 상판만 옆으로 옮긴다. 어제 소지품을 정리해 둔 트레이는 아침에 외출을 준비하는 자리로 불러온다. 두 장면 모두 사용자가 물건을 다시 정리하는 수고를 줄이는 것이 목표다.

> **현재 단계 · 2026-12-22**
>
> 공개 이미지로 객체 탐지 모델을 평가하고 C로 레일의 상태 전이를 모의 실험했다. 두 실험은 아직 독립적이다. 실물 모듈의 구동과 체결, AI와 제어기의 연동은 검증 전이다.

[설계 개요](#01--project-overview) · [시스템](#02--system-architecture) · [저장소](#03--repository-structure) · [실행 방법](#04--getting-started) · [실험 결과](#05--research--experiments) · [문서](#06--documentation) · [로드맵](#07--development-status)

## 01 — Project Overview

### 무엇을 움직이고, 무엇을 남길까?

잠깐 운동하려고 모니터를 내리고 케이블까지 다시 연결해야 한다면 방을 바꾸는 일부터 포기하기 쉽다. 그래서 가구의 이동 시간과 함께 **원래 하던 일로 돌아갈 때까지** 걸리는 시간과 물건을 옮긴 횟수를 측정한다.

| 검증할 장면 | 그대로 둘 것과 옮길 것 | 비교 방법 |
| --- | --- | --- |
| **Desk 01** · 작업 → 운동 → 작업 | 모니터와 배선은 고정한다. 키보드와 마우스를 치우고 빈 상판만 옆 수납장 위로 민다. | 고정형·접이식·수동 레일형에서 매트와 통로가 함께 확보되는지, 준비와 복귀에 몇 초가 걸리는지 비교한다. |
| **Tray 01** · 귀가 → 정리 → 다음 날 외출 | 시계·안경·열쇠를 놓은 순서를 유지한 채 트레이를 외출 준비 위치로 부른다. | 고정 선반을 쓸 때와 걸음 수, 기다린 시간, 같은 물건을 다시 옮긴 횟수를 비교한다. |

첫 목업은 Desk 01의 수동 이동을 다룬다. 상판을 옮겨도 통로가 막히거나 복귀 시간이 길어진다면 레일의 위치와 이동 범위부터 다시 정한다.

### Chic But Smart

- **Material defines form.** 레일의 틈과 금속의 결로 이동 방향을 보여 준다. 모듈을 밀어낸 뒤 드러나는 옆면과 프레임까지 설계한다.
- **Information is engraved.** 결합 방향과 정렬 기준은 부품에 새긴다. 잠금 완료는 실제 체결 신호를 확인한 뒤에만 표시하도록 설계한다.
- **Color invites motion.** 손이 닿는 버튼과 다이얼에만 한 가지 색을 쓴다. 브러시드 실버와 그라파이트를 바탕으로 오렌지와 울트라마린 시안을 비교한다.

사용자가 움직임을 요청하기 전에는 현재 배치를 유지한다. 이동을 중단하거나 복귀할 시점도 사용자가 결정한다.

## 02 — System Architecture

아래는 **Desk 01을 전동화할 경우의 목표 동작**이다. 첫 통합 데모에서는 저장된 사진과 모의 센서 값을 입력하고, 이동 제안이나 보류 이유가 화면에 표시되는 단계까지 확인한다.

```mermaid
flowchart TD
    A["사용자 요청과 목적지"] --> C{"배치를 바꿀 수 있는가?"}
    B["비전 관찰과 촬영 시각"] --> C
    C -->|"물체가 있거나 확인 불가"| D["보류 이유 표시"]
    C -->|"빈 상판과 경로 확인"| E["사용자에게 제안"]
    E -->|"확인"| F{"현장 제어기 점검"}
    G["위치·잠금·정지 입력"] --> F
    F -->|"조건 불일치"| D
    F -->|"조건 충족"| H["이동과 정렬"]
    H --> I{"목표 위치와 체결 확인"}
    I -->|"미확인"| D
    I -->|"확인"| J["사용 가능 표시"]
```

### AI · 관찰과 제안

- **Vision · 물체 인식** — YOLO26n으로 사람과 생활물품의 위치를 탐지한다. 상판 실험에서는 관찰 결과를 `비어 있음`, `물체 있음`, `확인 불가`로 구분할 예정이다. 탐지가 없더라도 반사나 가림으로 상판이 보이지 않으면 판단을 보류한다.
- **VLM · 장면 설명** — “상판 오른쪽이 가려져 있어요”처럼 보류 이유를 설명하는 용도를 검토한다. 고정 안내문과 비교해 사용자가 다음 행동을 더 잘 이해하는지, 잘못된 설명이 늘지는 않는지 평가한다.
- **VLA · 행동 후보 연구** — 기록된 장면과 요청을 재생해 행동 후보를 비교한다. 경로가 정해진 레일에는 규칙 기반 제어를 먼저 적용하고, 학습한 정책은 오프라인에서 평가할 계획이다.

### Control · 기기 제어

| 장치 | 목표 역할 | 현재 구현과 다음 검증 |
| --- | --- | --- |
| Rail | 모듈의 수평 이송과 정렬 | [C 실험](control/rail/experiments/rail_motion.c)에 상태 전이와 질량별 속도 제한 계산이 있다. 양방향 이동, 목표점 정지와 이동 중 제동을 검증해야 한다. |
| Elevator | 높이 조절 및 레일과의 모듈 인계 | 승강 구조와 상하 한계, 하중 유지, 인계 조건을 설계할 단계다. |
| Lock / Brake | 정지 위치 유지와 체결 확인 | C 실험은 `brake_locked` 값을 시간에 따라 바꾼다. 실제 잠금 센서와 제동 장치는 연결 전이다. |

### Integration · 요청부터 사용 가능 표시까지

온디바이스 비전은 탐지 결과와 촬영 시각을 전달하고, 현장 제어기는 위치·잠금·정지 입력을 독립적으로 점검하는 구조를 목표로 한다. 모터 구동은 현장 제어기가 담당한다.

**요청 접수 → 목표 위치 도착 → 잠금 확인**을 서로 다른 사건으로 관리한다. 각 요청에 ID를 부여하고 요청 시각, 출발·목표 위치, 관찰 시각, 보류 이유, 실제 위치와 체결 결과를 함께 기록할 계획이다.

예를 들어 상판이 도착했어도 잠금 신호가 없으면 완료 표시를 보류한다. 같은 요청을 다시 받아도 이동이 중복되지 않아야 하며, 중단된 동작은 통신이 복구돼도 새 요청 없이 재개하지 않는다. 이 조건을 모의 입력으로 먼저 시험한다.

## 03 — Repository Structure

`main`에서 시작할 수 있는 작업과 별도 브랜치의 실험을 구분했다. 링크는 이 문서를 작성할 때 확인한 코드와 설정을 가리킨다.

| 위치 | 용도와 현재 범위 |
| --- | --- |
| [`ai/configs/vision/`](ai/configs/vision/) · [`ai/datasets/vision/`](ai/datasets/vision/) | 학습·평가·추론·내보내기 설정과 클래스 정의. 원본 이미지와 가중치는 별도 준비한다. |
| [`ai/scripts/vision/`](ai/scripts/vision/) · [`ai/src/vision/`](ai/src/vision/) | Python 실행 모듈과 공통 함수. 비전 명령은 이 경로에 있으며 루트 `scripts/`는 `main`에서 추적하지 않는다. |
| [`control/`](control/) · [`hardware/`](hardware/) | 레일 실험과 승강·잠금·보드별 작업 공간. 기구 도면과 부품 명세는 작성 전이다. |
| [`interfaces/`](interfaces/) · [`integration/`](integration/) | 메시지 정의와 통합 시험을 위한 자리다. 현재 `main`에는 통신 구현이 없다. |
| [`data/`](data/) · [`notebooks/`](notebooks/) | 입력 예제와 실험 노트북. `data/images/test.jpg`는 0바이트이므로 추론에는 실제 이미지가 필요하다. |
| [`tests/`](tests/) · [공개 데이터 시험](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/tests/test_public_eval.py) · [비전 시험](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/tests/test_vision.py) | `main`에는 빈 디렉터리만 있고, 실행 가능한 테스트는 `feature/ai-vision`에 있다. |
| [`docs/`](docs/) | 국문·영문 가이드라인, 공간 설계 연구, 제품 사례와 비교 자료를 모았다. |

| 브랜치 | 확인한 범위 |
| --- | --- |
| [`main`](https://github.com/hanarindc2-hash/kinetic-home/tree/334042d6df37586b4866d29aa59d81ba11029985) | 기본 YOLO 스크립트, 레일 C 실험, 노트북과 연구 문서. `feature/ai`의 변경을 병합했다. |
| [`feature/ai-vision`](https://github.com/hanarindc2-hash/kinetic-home/tree/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3) | 공개 데이터 변환·검사, 벤치마크, 소지품 3종 학습, ONNX 내보내기, 테스트를 추가했다. |
| [`feature/control`](https://github.com/hanarindc2-hash/kinetic-home/blob/6d46c5fbe1a1f10ab67707f9a8c94a6a1d46ec30/control/esp32/platformio.ini) | ESP32 개발 보드용 PlatformIO 설정이 있다. 구동 펌웨어는 작성 전이다. |
| `feature/ai-vlm` · `feature/ai-vla` · `feature/integration` | VLM·VLA 브랜치는 기준일에 `main`과 같은 커밋이다. 통합 브랜치에는 아직 장치 연동 코드가 없다. |

## 04 — Getting Started

Linux와 Bash 기준이다. 레일 예제에는 C 컴파일러만 필요하다. 비전과 ESP32 설정은 각각 별도의 작업 폴더에서 확인할 수 있다.

```bash
git clone https://github.com/hanarindc2-hash/kinetic-home.git
cd kinetic-home
```

### 1. 레일 상태 전이 확인 · main

```bash
cc -std=c11 control/rail/experiments/rail_motion.c -o /tmp/kh_rail_motion -lm
/tmp/kh_rail_motion
```

시뮬레이션 시간을 0.1초씩 늘리며 100줄을 출력한다. 기본 예제의 마지막 줄은 다음과 같다.

```text
Time: 9.9s, Position: 0.00mm, Velocity: 0.00mm/s, State: 2
```

`State: 2`는 `Rail_Moving`이다. 1.0초에 `Rail_Locked`에서 `Rail_Unlocking`으로, 1.1초에 `Rail_Moving`으로 바뀐다. 속도를 0에서 높이는 명령이 없어 위치는 그대로다. 목표 100 mm에 도달하지 않아 `Rail_Locking`과 체결 실패 시의 `Rail_Fault`도 이 실행에서는 나타나지 않는다.

### 2. 비전 환경과 오프라인 테스트 · feature/ai-vision

`main`의 추론·평가·내보내기 스크립트는 `ai/models/best.pt`를 직접 읽으며 `--check`를 지원하지 않는다. 아래 명령은 `main`을 유지한 채 실험용 CLI가 포함된 [비전 코드](https://github.com/hanarindc2-hash/kinetic-home/tree/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3)를 별도 폴더에 연다. 이미 해당 브랜치에서 작업 중이면 그 저장소 루트에서 환경 설정부터 시작한다.

```bash
git worktree add --detach ../kinetic-home-vision bb93e0f
cd ../kinetic-home-vision
```

Python 3.11 가상환경을 만들고 [비전 패키지](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/ai/requirements-vision.txt)를 설치한다. Conda를 쓴다면 아래 접힌 항목의 명령만 사용한다.

```bash
python3.11 -m venv .venv
source .venv/bin/activate
python -m pip install -r ai/requirements-vision.txt
```

<details>
<summary>Conda를 사용하는 경우</summary>

비전 작업 폴더의 [environment.yml](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/environment.yml)을 사용한다. `main`의 파일은 비전 패키지 전체를 포함하지 않는다.

```bash
conda env create -f environment.yml
conda activate kinetic-env
```

</details>

데이터와 모델을 받기 전에 테스트부터 실행한다. 이 단계에서는 GPU가 필요 없다.

```bash
python -m unittest discover -s tests -p 'test_*.py' -v
```

### 3. 공개 데이터로 YOLO26n 평가

같은 비전 작업 폴더에서 실행한다. 첫 명령은 COCO val2017 이미지와 주석을 준비한다. 이미 `ai/datasets/vision/benchmarks/coco-holdout/`을 만들었다면 이 단계는 건너뛴다. 원본만 보유했다면 `--download`를 생략한다.

```bash
python -m ai.scripts.vision.prepare_coco --download
python -m ai.scripts.vision.evaluation_yolo --dataset coco_holdout --split val --download-weights
python -m ai.scripts.vision.benchmark_yolo --dataset coco_holdout --split val --check
python -m ai.scripts.vision.benchmark_yolo --dataset coco_holdout --split val
```

- 평가 명령은 기본 가중치 `ai/models/yolo26n.pt`가 없으면 다운로드한 뒤 추론한다. 이미 가중치가 있으면 `--download-weights`를 생략한다.
- `--check`는 준비된 데이터와 가중치 경로를 검사하고 모델을 불러오기 전에 종료한다. 평가와 벤치마크는 기본적으로 장치를 자동 선택하며 `--device cpu`로 지정할 수 있다.
- 한 장만 추론하려면 실제 사진 경로를 지정한다. 예를 들어 `python -m ai.scripts.vision.predict_yolo --source /path/to/photo.jpg`를 실행한다. 입력을 생략하면 기본 설정은 COCO 로컬 검증 폴더 전체를 처리한다.
- `ai/experiments/vision/` 아래 실행별 폴더에서 설정은 `run.json`, 평가 지표는 `metrics.json`, 벤치마크 결과는 `benchmark.csv`로 확인한다.

<details>
<summary>소지품 3종 학습과 ONNX 내보내기</summary>

[oi3](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/oi3/README.md)는 Open Images에서 공개 사진 360장을 선별해 `bag`, `watch`, `glasses`로 학습한다. `custom`은 데이터 경로 이름이다. 개인 촬영 데이터가 이미 있다면 별도 작업 폴더에서 진행한다.

```bash
python oi3/prepare.py --dry-run
python oi3/prepare.py
python -m ai.scripts.vision.train_yolo --config oi3/smoke.yaml --download-weights
```

[smoke.yaml](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/oi3/smoke.yaml)은 1 epoch로 학습과 저장을 확인한다. 본 학습에는 [finetune.yaml](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/oi3/finetune.yaml)을 사용한다. 이 커밋의 본 학습 설정은 **100 epochs, batch 8**이다.

```bash
python -m ai.scripts.vision.train_yolo --config oi3/finetune.yaml --check
python -m ai.scripts.vision.train_yolo --config oi3/finetune.yaml
```

학습 후 `result.json`의 `best` 값으로 아래 경로를 바꾼다. 소지품 3종 가중치는 같은 클래스 정의를 쓰는 `custom`에서 평가한다. `oi3`는 train과 val만 생성한다.

```bash
BEST="/path/to/run/weights/best.pt"
python -m ai.scripts.vision.evaluation_yolo --dataset custom --split val --model "$BEST"
python -m ai.scripts.vision.export_yolo --model "$BEST" --device cpu
```

내보낸 파일의 위치는 `ai/exports/vision/` 아래 해당 실행의 `result.json`에서 확인한다. 장치에서의 정확도와 지연은 별도로 측정해야 한다.

</details>

<details>
<summary>ESP32 및 PlatformIO 설정 확인 · feature/control</summary>

원래 `main` 저장소 루트에서 시작한다. PlatformIO Core가 설치되어 있다면 환경 생성과 설치를 생략한다.

```bash
git worktree add --detach ../kinetic-home-control 6d46c5f
cd ../kinetic-home-control
python3.11 -m venv .venv
source .venv/bin/activate
python -m pip install platformio
cd control/esp32
pio project config
```

`platformio.ini`의 설정은 `platform = espressif32`, `board = esp32dev`, `framework = arduino`다. 현재 이 경로에는 빌드할 펌웨어 진입점이 없어 설정 확인까지만 다룬다.

</details>

## 05 — Research & Experiments

### 공개 데이터 기준선 · YOLO26n

2026년 12월 16일과 18일의 로컬 평가 기록을 요약했다. 모두 `imgsz=640`, `batch=8`이며 추론 시간은 이미지 한 장당 평균이다. 원본 로그와 가중치는 저장소에 포함하지 않는다.

| 평가 범위 | 검증 이미지 | Precision | Recall | mAP50 | mAP50–95 | 추론 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| COCO val2017 전체 · 80종 | 5,000 | 0.660 | 0.516 | 0.562 | 0.403 | 1.77 ms |
| **COCO 로컬 분할 · val** | **4,000** | **0.669** | **0.513** | **0.565** | **0.405** | **1.80 ms** |
| HomeObjects-3K · COCO와 대응하는 6종 | 403 | 0.770 | 0.608 | 0.746 | 0.531 | 3.24 ms |

[COCO 분할 코드](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/ai/src/vision/coco_holdout.py)는 `seed=42`로 val2017을 검증 4,000장과 보류한 시험 1,000장으로 나눈다. 표의 두 COCO 행은 이미지가 겹친다. 공식 test2017 점수나 독립적인 현장 평가로 해석할 수 없다. HomeObjects는 평가 대상이 6종으로 달라 별도로 해석한다.

4,000장에 포함된 객체는 28,759개다. 전처리·추론·후처리를 합친 시간은 **2.70 ms/장**이다. 카메라 입력, 통신, 제어기 응답과 기계가 멈출 때까지의 시간은 이 값에 포함되지 않는다.

비전 기준선 `v0.1`의 기록 위치는 `feature/ai-vision`의 `ai/evaluation/vision/baselines/v0.1/`이다. 현재 해당 문서는 비어 있다. 기준선을 확정할 때는 모델 파일의 해시, 코드 커밋, 데이터 분할 목록, 실행 환경과 측정값을 함께 남긴다.

### 소지품 3종 파인튜닝 · Open Images

학습 300장과 검증 60장을 사용했다. 아래는 [공개 이미지 목록](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/oi3/boxes.csv)을 사용한 각 학습 실행의 **마지막 epoch** 기록이다. 환경은 RTX 3060 Ti, Python 3.11.17, PyTorch 2.11.0+cu130, Ultralytics 8.4.226이다.

| Epochs | Batch | Precision | Recall | mAP50 | mAP50–95 |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 10 | 4 | 0.686 | 0.749 | 0.764 | 0.468 |
| 50 | 4 | 0.789 | 0.804 | 0.815 | 0.533 |
| 100 | 8 | 0.813 | 0.684 | 0.822 | 0.490 |

50 epoch에서 100 epoch로 늘린 실험에서 mAP50은 0.815에서 0.822로 올랐지만 재현율은 0.804에서 0.684로 떨어졌다. 배치 크기도 달라 학습 횟수만으로 차이를 설명하기 어렵다. 검증 사진에는 모두 대상 물체가 있다. 다음 비교에서는 빈 선반의 오탐과 가려진 작은 물건의 미탐을 따로 기록한다.

### 노트북과 실행 검증

[환경 점검](notebooks/00_environment_check.ipynb)과 [데모 00–09](notebooks/demo/)는 연구 절차를 따라가기 위한 자료다. 일부 노트북에는 실행 오류가 남아 있거나 저장된 출력이 없다. 위 표는 별도 Python 스크립트의 실행 기록에서 집계했다.

| 노트북 | 실험 질문 | 확인할 산출물 |
| --- | --- | --- |
| 00–02 | 환경이 준비됐는가? 가림에 따라 탐지 결과가 어떻게 달라지는가? | 환경 보고서, 합성 장면 목록, 탐지 박스 |
| 03–05 | 가방과 트레이가 얼마나 겹치며, 요청에 따라 어떤 행동을 제안할까? | 장면 설명, 2차원 공간 관계, 행동 후보 |
| 06–07 | 질문 응답과 행동 선택을 작은 모델로 학습할 수 있는가? | 축소 모델과 오프라인 모방 학습 결과 |
| 08–09 | 오류가 어느 단계에서 생겼는가? INT8로 저장하고 복원해도 같은 후보를 고르는가? | 시험 세션 예측, 복원 전후 비교 |

`feature/ai-vision`의 `bb93e0f`에서 오프라인 테스트 **17개가 통과**했다. 분할 중복, 라벨 오류, 클래스 불일치, 결과 저장 등을 검사한다. 실물 장치에서의 추론과 제어는 별도 검증 대상이다.

## 06 — Documentation

| 문서 | 읽을 때 확인할 내용 |
| --- | --- |
| [설계 가이드라인 · 한국어](docs/guidelines/Kinetic-Home-Experiment_guideline%28Kor%29.md) · [English](docs/guidelines/Kinetic-Home-Experiment_guideline.md) | 생활 관찰에서 도출한 문제, 사용자의 선택권, 기구·코드·인터랙션 설계 기준 |
| [공간 설계 연구](docs/research/LIVING_SPATIAL_INFRASTRUCTURE.md) · [606과 모듈 시스템 사례](docs/research/606_ARCHITECTURE_REFERENCES.md) | 장기간 유지할 구조와 사용자가 바꿀 수 있는 모듈의 경계 |
| [연구 자료 목차](docs/research/README.md) · [제품 비교](docs/research/research_products.md) | 초기 콘셉트, 제품 사례와 대안 검토 |
| [비전 실험 가이드](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/ai/VISION_GUIDE.ko.md) · [벤치마크 설정](https://github.com/hanarindc2-hash/kinetic-home/blob/bb93e0f8fa20f2faf2444b3bc2d44642b46f74c3/ai/configs/vision/benchmark.yaml) | COCO 분할, HomeObjects·Open Images 변환, 실험별 입력과 출력 |

### 개발 기록

설계 과정과 실험 일지는 별도의 비공개 Obsidian 저장소 `kinetic-home-logs`에서 관리한다. 실험(`EXP`)에는 질문·가설·성공 및 실패 조건을 먼저 쓰고, 관찰값·한계·다음 실험을 구분해 남긴다. 제작 기록(`BLD`)과 기술·디자인 결정(`ADR`, `DDR`)에는 관련 브랜치와 커밋을 연결한다.

## 07 — Development Status

### 다음 검증

| 분야 | 다음 실험 | 판정에 사용할 기록 |
| --- | --- | --- |
| 산업디자인·기구 | 실측 평면에서 상판을 양 끝과 중간에 놓고 비교한다. 레일 결합부와 조작부를 3D 프린팅한다. | 확보한 바닥 면적, 통로 폭, 결합부 유격, 손이 닿는 위치와 걸림 |
| 제조·조립 | 금속 샘플에서 각인의 가독성을 확인하고 조작부 인서트의 사출 가능성을 검토한다. | 조명에 따른 반사, 손끝에 닿는 분할선, 조립 간극과 부품 교체성 |
| 비전 | 같은 상판을 비움·물체 있음·확인 불가로 나눠 촬영한다. 촬영 세션과 방 단위로 평가 데이터를 분리한다. | 물체가 있거나 가려졌는데 이동을 제안한 비율, 비었는데 보류한 비율, 입력부터 표시까지의 지연 |
| 제어 | 모의 위치·잠금 입력으로 목표 도달, 이동 중 정지, 체결 실패를 재생한다. | 위치 오차, 정지 요청 시각과 정지 시각, 잠금 확인 전 완료 표시 여부 |
| 통합 | 중복 요청, 오래된 영상, 센서 불일치, 통신 단절과 복구를 재생한다. | 요청별 상태 이력, 보류 사유, 중복 동작과 무단 재시작 여부 |

### 시제품 v1.0 로드맵

아래 날짜는 목표일이다. 시제품 범위는 단계별 검증 결과에 따라 조정한다.

| 목표일 | 확인할 결과 |
| --- | --- |
| 2027-02-01 | 비전 기준선과 데이터 분할을 고정하고, 레일 제어 상태 및 메시지 초안을 정리한다. |
| 2027-03-01 | 수동 목업과 레일·잠금 단위 실험으로 배치와 체결 구조를 검토한다. |
| 2027-04-01 | 저장한 장면과 모의 입력을 사용해 이동 제안·보류·취소를 시연한다. |
| 2027-05-01 | 실제 제어기와 가상 장치를 연결하는 HIL 시험, 기능 부품과 조립 공차를 검토한다. |
| 2027-06-01 | 시제품을 조립하고 기구·전장·소프트웨어를 연결해 시나리오 시험을 준비한다. |
| **2027-06-29** | **시제품 v1.0 목표** · 작업 복귀 시간, 중단과 복구, 실패 사례 및 재시험 항목을 공개 가능한 범위에서 정리한다. |

첫 시제품에서는 수평 이동과 사용자 요청·중단·체결 확인을 우선한다. 승강과 다중 모듈 조정, 학습 기반 행동 제어는 필요성과 검증 범위를 확인한 뒤 확장한다.

---

[Apache License 2.0](LICENSE) · 외부 모델, 데이터셋과 이미지는 각 제공처의 이용 조건을 확인한다.
