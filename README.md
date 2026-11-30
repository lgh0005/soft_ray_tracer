# Soft Ray Tracer

OpenGL의 Compute Shader를 기반으로 소프트웨어 레이 트레이싱을 구현하고, 성능 최적화와 관련된 실험적 분석을 수행하는 학술대회를 위한 연구 프로젝트입니다. 광선 생성과 교차 판정, 가속 구조 탐색을 셰이더에서 직접 구현하며, 알고리즘과 GPU 데이터 처리 방식에 따른 성능 차이를 측정하고 분석하는 것을 목표로 합니다.

<p align="center">
  <img src="Docs/Images/Samples/example_world_2.png" width="800">
  <br>
  <sub>본 프로젝트의 GPU 기반 소프트웨어 Ray Tracing 렌더링 결과 예시</sub>
</p>


<p>
연구 과정 및 결과는 다음의 문서에 정리하였습니다.
</p>

<p>
📄 <strong><a href="Docs/Markdown/Impl.md">2026년 한양대학교 SW·ICT·AI 종합학술대회: GPU 기반 광선 추적 기법 구현 및 분석 결과</a></strong>
</p>

## 🛠️ 기술 스택

| 구분 | 라이브러리 및 API | 용도 |
| :--- | :--- | :--- |
| 언어 | C++20 / GLSL | 프레임워크 및 셰이더 구현 |
| 그래픽스 API | OpenGL 4.6 Core / Compute Shader | GPU 연산 및 레이 트레이싱 구현 |
| 윈도우 및 입력 | GLFW / GLAD | 윈도우·컨텍스트 생성, 입력 처리 및 OpenGL 함수 로딩 |
| 에셋 로딩 | Assimp / KTX | 3D 모델 임포트 및 KTX 텍스처 로딩 |
| 수학 | GLM | 벡터·행렬 및 좌표 변환 연산 |
| 디버그 UI | Dear ImGui | 디버그 화면 및 실험 파라미터 조절 |
| 로깅 | spdlog | 실행 로그 및 디버깅 |

## 📦 에셋 및 외부 라이브러리 준비

`Assets`와 `ThirdParty`는 Git 저장소에 포함되어 있지 않습니다. 빌드 및 실행 전에 [Google Drive 다운로드 폴더](https://drive.google.com/drive/folders/1ifNkKWmHThTi0-CJdv82mU9xuHt9YDmv?usp=sharing)에서 두 폴더를 내려받고, 압축된 경우 압축을 해제해 아래와 같이 배치해 주세요.

두 폴더는 **`soft_ray_tracer.slnx`가 있는 프로젝트 루트**에 위치해야 합니다. 루트 안의 `soft_ray_tracer/` 소스 폴더가 아니라, 솔루션 파일과 같은 위치에 두세요.

```text
soft_ray_tracer/              # 저장소 루트
├─ soft_ray_tracer.slnx
├─ README.md
├─ Assets/                   # 다운로드한 에셋 폴더
├─ ThirdParty/               # 다운로드한 외부 라이브러리 폴더
│  ├─ include/
│  ├─ lib/
│  └─ src/
├─ Core/
├─ Editor/
├─ Pipelines/
├─ Rendering/
├─ Resources/
├─ Runtime/
├─ RayTracing/
└─ soft_ray_tracer/          # 실행 프로젝트 소스 폴더
```

다운로드 과정에서 폴더가 중첩되지 않도록 `Assets/Assets/` 또는 `ThirdParty/ThirdParty/` 형태가 아닌지 확인해 주세요. 폴더 내부의 파일과 하위 폴더 구조는 그대로 유지해야 합니다.

## 🗺️ 향후 로드맵

아래 항목은 향후 구현 및 실험 계획이며, 개발 과정에서 조정할 예정입니다.

1. **GPU 기반 BVH 구축 최적화**: 기존 CPU 기반 BVH Rebuild 과정을 GPU로 확장하여 동적 장면에서 발생하는 갱신 비용 및 병목 개선
2. **공간 가속 자료구조 비교**: BVH와 KD-Tree, Octree 등의 자료구조를 비교하여 장면 특성에 따른 광선 탐색 효율 분석
3. **Monte Carlo Sampling 최적화**: Importance Sampling 등 효율적인 표본 추출 기법을 적용하여 적은 샘플 수에서도 높은 렌더링 품질 확보
4. **GPU 연산 최적화**: 메모리 접근 패턴, 워크그룹 크기 및 광선 처리 구조를 개선하여 GPU 연산 효율 향상
5. **실시간 렌더링 성능 개선**: 렌더링 품질을 유지하면서 60 FPS(16.67 ms) 달성을 목표로 성능 병목 분석 및 최적화
