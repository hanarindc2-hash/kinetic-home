# [kinetic-home/ai-vision]AI 모델 학습 및 실험 기록

> **Branch:** 'feature/ai-vision'
> **Base Model:** 'yolov26n.pt'
> **Target Task:** Fine-Tuning / Quantization
> **Status:** In Progress

---

## 1. 실험 목적 및 변경 사항(Objective & Changes)
* **목적:**
* **주요 변경점('main' 브랜치 대비):**
    *
    *
    *

---

## 2. 환경 설정(Environment)
동일한 학습 환경을 재현하기 위한 필수 사양입니다.


---

## 3. 데이터셋 구성(Datasets)
Git 용량 제한으로 데이터셋 원본은 '.gitignore'에 포함되어 있으며. 아래 경로 및 버전을 기준으로 학습했습니다.
* **custom** 
    * **경로:** ./datasets/vision/custom
    * **데이터 분할(Split):** 
    * **클래스 목록(Classes):**

* **external**
    * **coco**
        * **경로:** ./datasets/vision/external/coco
        * **데이터 분할(Split):** 
        * **클래스 목록(Classes):**
    * **homeobject-3k**
        * **경로:** ./datasets/vision/external/homeobject-3k
        * **데이터 분할(Split):** 
        * **클래스 목록(Classes):**
    * **open-images**
        * **경로:** ./datasets/vision/external/open-images
        * **데이터 분할(Split):** 
        * **클래스 목록(Classes):**


---

## 4. 학습 및 평가 실행(Training & Evaluation)

#### 적용과 되돌리기

저장소 루트에서 아래 명령으로 적용 가능 여부를 확인한다. 기존 수정 사항이 있다면 먼저 변경 내역을 따로 보존한다. PATCH는 패치 파일의 실제 위치로 맞춘다.

```bash
cd ~/kinetic-home
PATCH="$HOME/Downloads/kinetic-vision-e5e0450/vision-e5e0450.patch"
git status --short --branch
git apply --stat "$PATCH"
git apply --check "$PATCH"
```

검사가 성공한 경우에만 다음 명령으로 적용한다. 커밋과 스테이징은 수행하지 않는다. 새 파일은 git diff에 표시되지 않으므로 git status도 확인한다.

```bash
git apply "$PATCH"
git status --short
git diff --check
```

적용을 취소하려면 수정본을 적용한 뒤 별도로 편집한 내용이 있는지 먼저 확인한다. 아래 두 명령은 패치의 변경만 되돌린다. 실험 결과, 변환 데이터, 가중치, 가상환경은 남는다.

```bash
git apply --reverse --check "$PATCH" && git apply --reverse "$PATCH"
```

#### 환경 및 단위 테스트

이미 검토한 가상환경에서는 재설치 없이 먼저 테스트한다.

```bash
source ~/.venvs/imx311-clean/bin/activate
python -m unittest discover -s tests -p 'test_vision.py' -v -b
```

새 환경을 구성할 때는 저장소 루트에서 `conda env create -n kinetic-vision -f environment.yml`과 `conda activate kinetic-vision`을 사용한다. Python 3.11 환경이 이미 있으면 `python -m pip install -r ai/requirements-vision.txt`도 가능하다. CUDA를 쓰려면 해당 시스템에 맞는 torch와 torchvision 빌드를 선택한다. 이미 onnxruntime-gpu가 설치된 환경에 CPU용 onnxruntime을 중복 설치하지 않는다. 이 명세는 기존 가상환경을 바탕으로 작성했으며 새 환경에서의 설치는 별도로 검증해야 한다.

```bash
python -c "import torch,ultralytics; print(torch.__version__, ultralytics.__version__, torch.cuda.is_available())"
```

#### 최초 추론과 COCO 평가

기본 경로는 `ai/models/yolo26n.pt`이다. 신뢰하는 로컬 체크포인트가 있다면 각 실행에 `--model /절대경로/yolo26n.pt`를 붙인다. 가중치가 없고 다운로드를 원하면 최초 추론에만 `--download-weights`를 지정한다. 이 옵션은 기본 YOLO26n 경로에만 적용된다. 기본 추론에는 새 COCO holdout 검증 이미지가 필요하다. HomeObjects를 사용하려면 --source로 원본 이미지 폴더를 지정한다. 다운로드 또는 모델 실행을 원하지 않으면 아래 첫 명령은 건너뛴다.

```bash
python -m ai.scripts.vision.evaluation_yolo --dataset coco_holdout --download-weights
python -m ai.scripts.vision.evaluation_yolo --dataset coco --check
python -m ai.scripts.vision.evaluation_yolo --dataset coco
```

- `--check`는 설정, 입력 경로, 장치, 가중치 파일 존재 및 크기를 확인한다. 실제 모델 로딩과 클래스 대조는 본 실행에서 진행한다. 다운로드와 실험 결과 저장은 하지 않는다.
- `--device auto`는 CUDA 0을 사용할 수 있으면 선택하고 나머지 환경에서는 CPU를 쓴다. `--device cpu`, `--device 0`으로 지정할 수 있다.
- 단일 추론은 `--source 실제이미지.jpg`를 사용한다. 기존 `data/images/test.jpg`는 0바이트다. 기본 추론은 COCO holdout 검증 폴더 전체를 순차 처리한다. 한 장만 실행하려면 --source를 지정한다. 결과 클래스 ID는 모델 기준이다.
- COCO에는 `ai/datasets/vision/external/coco/{images,labels}/val2017`이 필요하다. 라벨이 없는 48장을 확인하려면 기존 `external/coco2017labels.zip` 또는 `external/coco/annotations/instances_val2017.json`을 유지한다. JSON은 누락 검증에 사용한다. 평가는 YOLO TXT 기반이며 공식 COCO 서버 점수와 구분한다.
- 설정 파일의 상대 경로는 저장소 루트를 기준으로 해석한다. Ultralytics에 직접 템플릿을 전달하면 이 절차를 건너뛴다. 제공한 스크립트를 사용한다. 파일 직접 실행도 지원한다. 예를 들어 `python ai/scripts/vision/evaluation_yolo.py --check`를 사용할 수 있다.

#### 데이터 변환과 평가

원본 파일은 읽고, 선택된 이미지 복사본과 변환 라벨을 새 위치에 쓴다. `--dry-run`은 생성 없이 수량만 표시한다. 같은 경로에 결과가 이미 있으면 덮어쓰지 않는다. 재생성할 때는 이전 결과 디렉토리 전체를 별도 위치에 보관한 뒤 다시 실행한다.

##### HomeObjects

```bash
python -m ai.scripts.vision.prepare_benchmarks homeobjects --dry-run
python -m ai.scripts.vision.prepare_benchmarks homeobjects
python -m ai.scripts.vision.evaluation_yolo --dataset homeobjects --check
python -m ai.scripts.vision.evaluation_yolo --dataset homeobjects
```

입력은 `external/homeobject-3k/HomeObjects-3K.yaml`, `images/val`, `labels/val`이며 출력은 `benchmarks/indoor/homeobjects`다. 두 경로의 기준은 `ai/datasets/vision`이다. 원본 YAML의 클래스 이름을 읽어 COCO ID로 변환한다.

| 원본 | COCO 이름 | ID |
|---|---|---|
| chair | chair | 56 |
| sofa | couch | 57 |
| potted plant | potted plant | 58 |
| bed | bed | 59 |
| tv | tv | 62 |
| laptop | laptop | 63 |

모든 검증 이미지를 유지하고 위 6개 범주만 평가한다. table과 dining table의 범위가 달라 table은 제외했다. lamp, wardrobe, window, door, photo frame도 제외했다. 현재 파일에서는 403장, 1,677개 객체가 남았다. laptop은 6개뿐이라 해당 클래스 수치는 표본 부족에 주의한다.

##### Open Images

```bash
python -m ai.scripts.vision.prepare_benchmarks openimages --open-class chair --dry-run
python -m ai.scripts.vision.prepare_benchmarks openimages --open-class chair
python -m ai.scripts.vision.evaluation_yolo --dataset openimages --open-class chair
```

입력은 `external/open-images/open-images-v7/validation`의 `data`, `metadata/classes.csv`, `labels/detections.csv`다. 출력은 `benchmarks/indoor/open-images/<COCO ID>`다. 설정한 대응표는 `ai/configs/vision/mapping.yaml`에 있다. 다른 클래스도 준비와 평가에 같은 COCO 이름을 지정한다. 예를 들어 `--open-class book`을 쓴다.

대상 클래스가 표기된 이미지만 포함한다. 해당 클래스에 Confidence가 1이 아니거나 IsGroupOf, IsDepiction, IsInside가 0이 아닌 행이 있으면 이미지 전체를 제외한다. 가림과 잘림은 유지한다. 원본 클래스 계층 확장이나 공식 그룹 평가 규칙은 구현하지 않았다. 현재 chair는 원본 1,000장 중 33장, 83박스다. **양성 이미지로 제한한 탐색적 실험이다. 음성 이미지 오탐률, 전체 Open Images 성능, 공식 벤치마크 점수로 해석하지 않는다.** COCO와 HomeObjects의 집계 점수와도 직접 비교할 수 없다.

#### 커스텀 학습, 테스트, ONNX

`ai/datasets/vision/custom/kinetic-home` 아래에 `images/{train,val,test}` 및 `labels/{train,val,test}`를 준비한다. 라벨은 이미지와 같은 파일명의 TXT로 두고 배경으로 확인된 이미지에는 빈 TXT를 둔다. 클래스는 기존 정의인 bag 0, watch 1, glasses 2다. 학습과 검증, 테스트 간 중복 여부는 별도로 확인한다.

```bash
python -m ai.scripts.vision.train_yolo --check
python -m ai.scripts.vision.train_yolo
```

학습 출력의 best 경로를 아래 BEST에 지정한다. 임의로 최근 모델을 선택하지 않는다. 커스텀 데이터가 없는 현재 저장소에서는 아래 단계는 준비 후 실행한다.

```bash
BEST="ai/experiments/vision/train_yolo_실행시각/weights/best.pt"
python -m ai.scripts.vision.evaluation_yolo --dataset custom --split test --model "$BEST"
python -m ai.scripts.vision.predict_yolo --model "$BEST" --source ai/datasets/vision/custom/kinetic-home/images/test
python -m ai.scripts.vision.export_yolo --model "$BEST" --device cpu
```

ONNX는 임시 폴더에 가중치를 복사해 변환한 뒤 형식 검사를 거쳐 `ai/exports/vision` 아래 실행 폴더에 보관한다. 로그 마지막의 result.json 경로를 사용한다.

---

## 5. 주요 하이퍼파라미터(Hyperparameters)

| 파라미터 | 설정값 | 비고|
| :--- | :--- | :--- |
| **Epochs** | 100 | |
| **Batch Size** | 8 | |
| **Optimizer** | SGD | lr0: 0.01 |
| **imgsz** | 640 | |

## 6. 실험 결과 및 벤치마크(Results)
기존 베이스라인(파인튜닝 이전 기본 모델)과 현재 브랜치 학습 모델의 성능 비교입니다.
| 모델 / 실험 버전 | mAP50 | mAP50-95 | Inference (ms) | 모델 크기 (MiB) | 비고 |
| :--- | :---: | :---: | :---: | :---: | :--- |
| Baseline (`main`) | 0.742 | 0.510 | 4.2 ms | 6.2 MiB | 사전학습 가중치 |
| **Current (`exp1`)** | **0.815** | **0.584** | **3.9 ms** | **6.1 MiB** | **파인튜닝 완료 (채택)** |

## 7. 회고 및 다음 단계(Conclusion & Next Steps)
* **성과:** 특정 클래스(`chair`)의 오탐률이 15% 감소하고 목표 mAP50(0.80) 달성.
* **한계점:** 조도가 낮은 환경에서의 탐지율 저하 확인.
* **Next Step:** 저조도 데이터 추가 증강 후 `train/yolo-lowlight-v2` 브랜치에서 추가 실험 진행 예정.