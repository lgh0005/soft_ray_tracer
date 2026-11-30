## 🔬 GPU 기반 광선 추적 기법의 구현 및 분석 결과
<p align="center">
  <img src="Docs/Images/Samples/example_world.png" width="800">
</p>
<p>
OpenGL 4.6 Compute Shader를 활용하여 GPU 기반 소프트웨어 Ray Tracing을 구현하고,
몇 가지 최적화 방안 및 렌더링 품질 향상을 조사하고 실험적으로 분석하였습니다.
</p>

## 1. Ray Tracing & BVH Traversal
<p style="margin-top: 24px;">
광선과 삼각형의 교차 판정 및 탐색 방식은 다음의 두 가지 방식을 사용하였습니다.
</p>

<ul>
  <li><strong>Brute Force 방식</strong>: 모든 광선이 씬에 존재하는 모든 삼각형과 교차 판정을 수행하는 방식</li>
  <li><strong>AABB 기반 BVH 방식</strong>: BVH 계층 구조를 탐색하여 필요한 삼각형에 대해서만 교차 판정을 수행하는 방식</li>
</ul>

<p>
또한 BVH 계층 구조를 구축하는 방법으로 다음의 두 가지 방식을 비교하였습니다.
</p>

<ul>
  <li><strong>Longest Axis Median Split</strong>: AABB의 가장 긴 축을 기준으로 삼각형을 균등하게 분할하는 방식</li>
  <li><strong>Surface Area Heuristic (SAH)</strong>: 경계 상자의 표면적과 포함된 삼각형 수를 고려하여 예상 탐색 비용이 낮은 방향으로 분할하는 방식</li>
</ul>
<p>
실험 결과, Brute Force 대비 SAH 기반 BVH에서 최대 약 <strong>667배의 광선 탐색 가속</strong>을 확인하였습니다.
또한 SAH는 Median Split보다 탐색 시간을 기본 시점에서 <strong>19.9%</strong>,
근접 시점에서 <strong>17.0%</strong> 단축하였습니다. 아래 이미지는 동일한 광선과 장면을 대상으로 세 가지 탐색 방식의 교차 판정 결과를 비교한 것입니다.
</p>

</ul>
<p align="center">
  <img src="Docs/Images/Samples/primary-hit-equivalence.png" width="800">
</p>

## 2. Dynamic BVH: Refit & Rebuild
<p>
BVH는 광선 탐색을 효율적으로 수행할 수 있지만, 움직이는 객체가 존재하는 동적 장면에서는 추가적인 갱신 과정이 필요합니다.
객체가 이동하거나 애니메이션에 의해 자세가 변경되면 기존 BVH의 AABB가 실제 객체의 위치와 일치하지 않아,
잘못된 광선 교차 결과가 발생할 수 있습니다.
</p>

<p>
이를 해결하기 위해 장면의 변화에 따라 다음의 두 가지 BVH 갱신 방식을 선택적으로 적용하였습니다.
</p>

<ul>
  <li><strong>Rebuild 방식</strong>: 객체의 추가·삭제 또는 기하학적 구성이 변경된 경우, CPU에서 BVH의 계층 구조와 경계 상자를 다시 구축하는 방식</li>
  <li><strong>Refit 방식</strong>: 기존 BVH의 계층 구조를 유지하면서, 객체의 위치나 자세 변화에 따라 GPU Compute Shader를 활용하여 AABB를 갱신하는 방식</li>
</ul>

<p align="center">
  <img src="Docs/Images/Samples/three-poses-contact-sheet.png" width="800">
</p>
<p>
정확성 검증에서는 GPU Refit과 CPU Rebuild가 동일한 광선 교차 결과를 반환하는 것을 확인하였습니다.
반면 BVH 갱신을 생략한 경우에는 180프레임 동안 평균 <strong>5.76%</strong>의 픽셀에서 잘못된 교차 결과가 발생하였습니다.
</p>

## 3. Monte Carlo Lighting & Sampling
확률적으로 선택한 표본을 이용하여 복잡한 조명 계산을 Monte Carlo Sampling을 통해 근사하였습니다. 본 연구에서는 이를 활용하여 면광원과 이미지 기반 환경광(IBL)을 구현하였습니다.

<p>
두 조명 방식에 대해 픽셀당 샘플 수를 1개에서 8개까지 증가시키면서,
GPU 연산 시간과 렌더링 결과에 나타나는 이미지 노이즈의 변화를 비교하였습니다.
</p>

<ul>
  <li><strong>Area Light Sampling</strong>: 면광원의 여러 위치를 확률적으로 샘플링하여 부드러운 그림자를 생성하는 방식</li>
  <li><strong>Environment Lighting Sampling</strong>: 환경맵의 여러 방향을 샘플링하여 주변 환경에서 들어오는 조명을 계산하는 방식</li>
</ul>

<p>
먼저 면광원의 경우, 샘플 수가 1개에서 8개로 증가함에 따라 GPU 연산 시간은
<strong>2.95ms에서 20.21ms</strong>로 증가하였으나,
측정 영역의 이미지 노이즈는 약 <strong>64.4%</strong> 감소하였습니다.
</p>

<p align="center">
  <img src="Docs/Images/Samples/area-noise-comparison.png" width="800">
</p>

<p align="center">
  <img src="Docs/Images/Samples/area-light-cost-compact.png" width="500">
</p>

<p>
환경광 역시 샘플 수가 증가하면서 GPU 연산 시간이
<strong>2.93ms에서 20.12ms</strong>로 증가하였으며,
이미지 노이즈는 약 <strong>52.4%</strong> 감소하였습니다.
두 실험 모두 샘플 수가 많아질수록 렌더링 결과의 노이즈가 감소하고,
그림자와 조명 표현이 점차 안정되는 경향을 확인하였습니다.
</p>

<p align="center">
  <img src="Docs/Images/Samples/ibl-noise-comparison.png" width="800">
</p>

<p align="center">
  <img src="Docs/Images/Samples/ibl-cost-compact.png" width="500">
</p>

## 4. Conclusion
<p>
본 연구에서는 OpenGL 4.6 Compute Shader를 활용하여 GPU 기반 소프트웨어 Ray Tracing을 구현하고,
광선 탐색 최적화, 동적 BVH 갱신 및 Monte Carlo Sampling에 따른 성능과 정확성을 실험적으로 분석하였습니다.
</p>

<ul>
  <li>
    <strong>Ray Tracing & BVH Traversal</strong>:
    BVH를 활용한 공간 분할을 통해 불필요한 광선과 삼각형의 교차 연산을 줄이고,
    Brute Force 대비 최대 약 667배의 탐색 가속을 확인하였습니다.
    또한 BVH의 구축 방식에 따라서도 광선 탐색 성능에 차이가 발생한다는 사실을 확인하였습니다.
  </li>
  <li>
    <strong>Dynamic BVH: Refit & Rebuild</strong>:
    동적 장면에서 정확한 광선 교차 판정을 유지하려면 객체의 변화에 따른 BVH 갱신이 필요함을 확인하였습니다.
    특히 객체의 기하학적 구성과 위치 및 자세 변화에 따라 Rebuild와 Refit을 선택적으로 수행함으로써,
    불필요한 BVH 재구축 비용을 줄일 수 있었습니다.
  </li>
  <li>
    <strong>Monte Carlo Lighting & Sampling</strong>:
    샘플 수가 증가할수록 그림자와 환경광의 노이즈가 감소하여 렌더링 품질이 개선되었지만,
    그에 따라 GPU 연산 비용도 증가하는 Trade-off를 확인하였습니다.
    따라서 제한된 연산 자원 내에서 효율적으로 샘플을 선택하고 활용하는 최적화가 중요합니다.
  </li>
</ul>
