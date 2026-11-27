#include "pch.h"
#include "RTBVHOptimizedWorld.h"
#include <Resources/Resource.h>

namespace bdt
{
	namespace
	{
		constexpr cstr EnvironmentImagePath = "Assets/Default/Images/mirrored_hall_4k.ktx2";
		constexpr cstr AlienSoldierModelPath = "Assets/ailensoldier2/aliensoldier.fbx";
		constexpr cstr AlienIdlePath = "Assets/swat_guy/Standing Idle.fbx";
		constexpr cstr AlienDancePath = "Assets/swat_guy/Chicken Dance.fbx";
		constexpr cstr PlatformAlbedoPath = "Assets/Tiles012/Tiles012_8K-PNG_Color.ktx2";
		constexpr cstr PlatformNormalPath = "Assets/Tiles012/Tiles012_8K-PNG_NormalGL.ktx2";
		constexpr cstr PlatformRoughnessPath = "Assets/Tiles012/Tiles012_8K-PNG_Roughness.ktx2";
		constexpr cstr SphereAlbedoPath = "Assets/MetalBall/worn-shiny-metal-albedo.ktx2";
		constexpr cstr SphereNormalPath = "Assets/MetalBall/worn-shiny-metal-Normal-ogl.ktx2";
		constexpr cstr SphereAOPath = "Assets/MetalBall/worn-shiny-metal-ao.ktx2";
		constexpr cstr SphereRoughnessPath = "Assets/MetalBall/worn-shiny-metal-Roughness.ktx2";
		constexpr cstr SphereMetallicPath = "Assets/MetalBall/worn-shiny-metal-Metallic.ktx2";
		constexpr float ModelEmissionStrength = 8.0f;
	}

	RTBVHOptimizedWorld::RTBVHOptimizedWorld(const String& tag) : Super(tag) { }
	RTBVHOptimizedWorld::~RTBVHOptimizedWorld() = default;

	RTBVHOptimizedWorldUPtr RTBVHOptimizedWorld::Create(const String& tag)
	{
		RTBVHOptimizedWorldUPtr world(new RTBVHOptimizedWorld(tag));
		if (!world->Init()) return nullptr;
		return world;
	}

	bool RTBVHOptimizedWorld::Init()
	{
		// TODO: RTBVHOptimizedWorld 고유의 초기 설정과 검증을 추가한다.
		// World::Init()은 창/GL 컨텍스트 생성 후 WorldManager에서 호출한다.
		return true;
	}

	void RTBVHOptimizedWorld::LoadResources()
	{
		// 배경 이미지 설정
		SetEnvironmentImage(EnvironmentImagePath);
		BDT_RESOURCE.LoadModel(AlienSoldierModelPath);
		BDT_RESOURCE.LoadAnimation(AlienIdlePath);
		BDT_RESOURCE.LoadAnimation(AlienDancePath);

		// 발판 머티리얼과 텍스처 로드
		MaterialDesc platformDesc{};
		platformDesc.roughnessFactor = 1.0f;
		MaterialTextures platformTextures{};
		platformTextures.albedo = BDT_RESOURCE.LoadImage2D(PlatformAlbedoPath);
		platformTextures.normal = BDT_RESOURCE.LoadImage2D(PlatformNormalPath);
		platformTextures.roughness = BDT_RESOURCE.LoadImage2D(PlatformRoughnessPath);
		m_platformMaterial = BDT_RESOURCE.LoadMaterial("RTBVHOptimizedWorld.Platform", platformDesc, platformTextures);

		// 구 머티리얼과 텍스처 로드
		MaterialDesc sphereDesc{};
		sphereDesc.metallicFactor = 0.0f;
		sphereDesc.roughnessFactor = 1.0f;
		MaterialTextures sphereTextures{};
		sphereTextures.albedo = BDT_RESOURCE.LoadImage2D(SphereAlbedoPath);
		sphereTextures.normal = BDT_RESOURCE.LoadImage2D(SphereNormalPath);
		sphereTextures.ao = BDT_RESOURCE.LoadImage2D(SphereAOPath);
		sphereTextures.roughness = BDT_RESOURCE.LoadImage2D(SphereRoughnessPath);
		sphereTextures.metallic = BDT_RESOURCE.LoadImage2D(SphereMetallicPath);
		m_sphereMaterial = BDT_RESOURCE.LoadMaterial("RTBVHOptimizedWorld.Sphere", sphereDesc, sphereTextures);

		// Explicit properties keep the sample independent of object submission order.
		MaterialDesc mirrorDesc{};
		mirrorDesc.metallicFactor = 1.0f;
		mirrorDesc.roughnessFactor = 0.0f;
		m_mirrorMaterial = BDT_RESOURCE.LoadMaterial("RTBVHOptimizedWorld.Mirror", mirrorDesc, {});
		MaterialDesc glassDesc{};
		glassDesc.roughnessFactor = 0.0f;
		glassDesc.ior = 1.5f;
		glassDesc.transmission = 1.0f;
		m_glassMaterial = BDT_RESOURCE.LoadMaterial("RTBVHOptimizedWorld.Glass", glassDesc, {});
	}

	void RTBVHOptimizedWorld::Update(float deltaTime)
	{
		Super::Update(deltaTime);

		// MyWorld와 동일하게 비동기 로드 후 갑옷의 거칠기와 발광 강도 설정
		const auto model = BDT_RESOURCE.LoadModel(AlienSoldierModelPath).Get();
		if (!model) return;
		for (const auto& handle : model->GetMaterials())
		{
			if (auto material = handle.Get())
			{
				material->SetRoughnessFactor(0.5f);
				material->SetEmissionStrength(ModelEmissionStrength);
			}
		}
	}

	void RTBVHOptimizedWorld::CreateActors()
	{
		// 1. 메인 카메라 설정
		CameraComponent* camera = GetMainCamera()->GetCameraComponent();
		camera->SetPosition(vec3(0.0f, 1.0f, 4.0f));
		camera->SetRotation(quat(1.0f, 0.0f, 0.0f, 0.0f));
		camera->SetFOV(45.0f);
		camera->SetNearPlane(0.01f);
		camera->SetFarPlane(1000.0f);
		camera->SetViewportSize((uint32)BDT_WINDOW.GetFramebufferWidth(), (uint32)BDT_WINDOW.GetFramebufferHeight());

		//// 2. 구 사이 뒤쪽에 AlienSoldier 배치
		//auto* soldier = AddSkinnedModelActor("AlienSoldier", BDT_RESOURCE.LoadModel(AlienSoldierModelPath));
		//auto* renderer = soldier->GetSkinnedModelRenderer();
		//renderer->SetPosition(vec3(-0.75f, 0.0f, -0.75f));
		//renderer->SetRotation(quat(1.0f, 0.0f, 0.0f, 0.0f));
		//renderer->SetScale(vec3(0.01f));

		// 3. 동일한 Mixamo 본 이름을 사용하는 Standing Idle 반복 재생
		//AnimController& controller = soldier->GetAnimComponent()->GetController();
		//controller.AddState("Idle", BDT_RESOURCE.LoadAnimation(AlienIdlePath), true, 1.0f);
		//controller.Play("Idle");

		//// 같은 모델을 공유하고 액터마다 서로 다른 클립 / 속도로 독립 재생
		//constexpr cstr additionalTags[] = { "AlienSoldier2", "AlienSoldier3", "AlienSoldier4" };
		//constexpr cstr additionalAnimations[] = { AlienDancePath, AlienDancePath, AlienIdlePath };
		//constexpr float additionalSpeeds[] = { 1.0f, 0.7f, 1.5f };
		//constexpr float additionalPositions[] = { -2.0f, 0.5f, 1.75f };
		//for (uint32 i = 0; i < 3; ++i)
		//{
		//	auto* additionalSoldier = AddSkinnedModelActor(additionalTags[i], BDT_RESOURCE.LoadModel(AlienSoldierModelPath));
		//	auto* additionalRenderer = additionalSoldier->GetSkinnedModelRenderer();
		//	additionalRenderer->SetPosition(vec3(additionalPositions[i], 0.0f, -0.75f));
		//	additionalRenderer->SetRotation(quat(1.0f, 0.0f, 0.0f, 0.0f));
		//	additionalRenderer->SetScale(vec3(0.01f));

		//	AnimController& additionalController = additionalSoldier->GetAnimComponent()->GetController();
		//	additionalController.AddState("Default", BDT_RESOURCE.LoadAnimation(additionalAnimations[i]), true, additionalSpeeds[i]);
		//	additionalController.Play("Default");
		//}

		// 4. 윗면이 Y=0인 발판형 직육면체
		auto* platform = AddPrimitiveActor("Platform", EPrimitiveType::Box, m_platformMaterial);
		auto* platformRenderer = platform->GetPrimitiveRenderer();
		platformRenderer->SetPosition(vec3(0.0f, -0.15f, 0.0f));
		platformRenderer->SetScale(vec3(6.0f, 0.3f, 4.0f));

		// 5. 발판 위에 구 3개를 중심 간격 1.5로 배치
		constexpr cstr sphereTags[] = { "Sphere", "Sphere2", "Sphere3" };
		const ResourceHandle<Material> sphereMaterials[] = { m_sphereMaterial, m_mirrorMaterial, m_glassMaterial };
		for (uint32 i = 0; i < 3; ++i)
		{
			auto* sphere = AddPrimitiveActor(sphereTags[i], EPrimitiveType::Sphere, sphereMaterials[i]);
			const float x = (static_cast<float>(i) - 1.0f) * 1.5f;
			sphere->GetPrimitiveRenderer()->SetPosition(vec3(x, 0.5f, 0.0f));
		}

		// 6. 방향광 설정
		DirectionalLightActor* sun = AddDirectionalLightActor("Sun");
		DirectionalLight* light = sun->GetDirectionalLight();
		light->SetColor(vec3(1.0f));
		light->SetIntensity(3.0f);
		light->SetShadowOrthoSize(vec2(5.0f, 5.0f));
		light->SetShadowEnabled(true);
		light->SetEulerAngles(glm::radians(vec3(35.0f, -30.0f, 0.0f)));

		//// 7. 발판과 모델을 위에서 비추는 사각 면광원 (-Y 방향)
		//RectAreaLightActor* areaActor = AddRectAreaLightActor("AreaLight");
		//RectAreaLight* areaLight = areaActor->GetRectAreaLight();
		//areaLight->SetPosition(vec3(-1.0f, 3.0f, 0.5f));
		//areaLight->SetSize(vec2(3.0f, 2.0f));
		//areaLight->SetColor(vec3(1.0f, 0.85f, 0.65f));
		//areaLight->SetIntensity(15.0f);
		//areaLight->SetTwoSided(false);
	}
}
