#include "../Graphics/Graphics.h"
#include "SceneTitle.h"
#include "SceneManager.h"
#include "../Renderer/ShapeRenderer2D.h"

#include "Graphics/Camera/Camera.h"

#include "Soccer/Player/Data/PlayerConfig.h"
#include "Soccer/Player/Manager/PlayerManager.h"
#include "Scene/SceneGame.h"

#include "Input/Input.h"

#ifdef USE_IMGUI
#include <imgui.h>
#endif

//初期化
void SceneTitle::Initialize()
{
	m_freeCamera.Initialize(
		DirectX::XMFLOAT3(-1.3f, 2.0, 9.1),
		DirectX::XMFLOAT3(18.0f, -8.6, -12.0f));

	sprites[0] = std::make_unique<Sprite>(Graphics::Instance().GetDevice(), L"./Data/Sprite/Title.png");
	sprites[1] = std::make_unique<Sprite>(Graphics::Instance().GetDevice(), L"./Data/Sprite/PushEnterKey.png");

	//サッカーワールド
	PlayerConfig config;
	config.modelPath = ("./Data/Model/Character/sin/test.glb");

	PlayerManager::Instance().CreateTeam(0, 1, config);
	
	SoccerPlayer* player = PlayerManager::Instance().GetPlayer(0);

	player->SetPosition({ 0.0f, 0.64f, 5.5f });

	m_stadium.Initialize();

	m_ShootCount = 0;
	m_shootTimer = 0.0f;
	
	const auto& graphics = Graphics::Instance();

	// 基準の画面サイズに対する倍率
	const float scaleX = graphics.GetScreenWidth() / 1280.0f;
	const float scaleY = graphics.GetScreenHeight() / 720.0f;

	m_spriteX[0] = 7.0f * scaleX;
	m_spriteY[0] = 50.0f * scaleY;

	m_spriteW[0] = (SCREEN_WIDTH / 2) * scaleX;
	m_spriteH[0] = (SCREEN_HEIGHT / 2) * scaleY;

	m_spriteX[1] = 7.0f * scaleX;
	m_spriteY[1] = 360.0f * scaleY;

	m_spriteW[1] = (SCREEN_WIDTH / 2) * scaleX;
	m_spriteH[1] = (SCREEN_HEIGHT / 2) * scaleY;

	m_alpha = 0.0f;
}

//終了化
void SceneTitle::Finalize()
{
	PlayerManager::Instance().Finalize();

	m_stadium.Finalize();
}

//更新処理
void SceneTitle::Update(float elapsedTime)
{
	auto& manager = PlayerManager::Instance();
	const auto& pad = Input::Instance().GetGamePad();

	SoccerPlayer* player = manager.GetPlayer(0);

	if (player->GetPosition().z < 7.0f)
	{
		player->Move({ 0.0f, 0.0f, 1.3f*elapsedTime });
		player->ChangeAnimation(PlayerAnimationState::Run, false);
	}
	else if (m_ShootCount == 0)
	{
		// シュートを最初から再生し、時間計測を開始
		m_ShootCount = 1;
		m_shootTimer = 0.0f;

		player->SetAnimationPaused(false);
		player->ChangeAnimation(PlayerAnimationState::Shoot, true);
	}

	// シュート開始からの経過時間
	if (m_ShootCount == 1)
	{
		m_shootTimer += elapsedTime;

		if (m_shootTimer >= 0.6f)
		{
			// 現在のポーズのまま停止
			player->SetAnimationPaused(true);
			m_ShootCount = 2;
		}
	}
	if (m_ShootCount == 2)
	{
		m_alpha += elapsedTime;
	}

	if ((pad.GetButtonDown() & GamePad::BTN_A) != 0 ||(GetAsyncKeyState(VK_RETURN) & 0x8000) != 0)
	{
		SceneManager::Instance().ChangeScene(new SceneGame);
	}

	manager.Update(elapsedTime);

	m_stadium.Update(elapsedTime);
	//カメラ
	m_freeCamera.Update(elapsedTime);
}

//描画処理
void SceneTitle::Render()
{


	Camera& camera = Camera::Instance();

	SceneConstants data{};

	DirectX::XMMATRIX V =
		DirectX::XMLoadFloat4x4(&camera.GetView());

	DirectX::XMMATRIX P =
		DirectX::XMLoadFloat4x4(&camera.GetProjection());

	DirectX::XMStoreFloat4x4(&data.view_projection, V * P);

	DirectX::XMFLOAT3 eye = camera.GetEye();
	data.camera_position = { eye.x, eye.y, eye.z, 1.0f };

	data.light_direction = { 0.0f, -1.0f, 0.0f, 0.0f };

	Graphics::Instance().UpdateSceneConstants(data);

	m_stadium.Render();
	PlayerManager::Instance().Render();

	// 3Dを描いた後に、透過画像を重ねる
	if (m_ShootCount == 2)
	{
		auto& graphics = Graphics::Instance();

		graphics.SetDepthState(1); // 深度判定・書き込みなし
		graphics.SetBlendState(0); // アルファブレンド

		sprites[0]->render(
			graphics.GetContext(),
			m_spriteX[0], m_spriteY[0],
			m_spriteW[0], m_spriteH[0],
			1, 1, 1, 1,
			0);


		const float alpha = (static_cast<int>(m_alpha / 0.5f) % 2 == 0) ? 1.0f : 0.0f;

		sprites[1]->render(
			graphics.GetContext(),
			m_spriteX[1], m_spriteY[1],
			m_spriteW[1], m_spriteH[1],
			1, 1, 1, alpha,
			0);

		graphics.SetDepthState(0);
	}
}

//GUI描画
void SceneTitle::DrawGUI()
{
#ifdef USE_IMGUI

	m_freeCamera.DrawImgui();

	m_stadium.DrawImGui();

	PlayerManager::Instance().DrawImGui(m_ball);

	if (ImGui::CollapsingHeader("Title"))
	{
		ImGui::PushID("TitleSprite");

		ImGui::DragFloat("X", &m_spriteX[0], 0.1f);
		ImGui::DragFloat("Y", &m_spriteY[0], 0.1f);
		ImGui::DragFloat("Width", &m_spriteW[0], 0.1f);
		ImGui::DragFloat("Height", &m_spriteH[0], 0.1f);

		ImGui::PopID();
	}

	if (ImGui::CollapsingHeader("Button"))
	{
		ImGui::PushID("ButtonSprite");

		ImGui::DragFloat("X", &m_spriteX[1], 0.1f);
		ImGui::DragFloat("Y", &m_spriteY[1], 0.1f);
		ImGui::DragFloat("Width", &m_spriteW[1], 0.1f);
		ImGui::DragFloat("Height", &m_spriteH[1], 0.1f);

		ImGui::PopID();
	}
#endif
}