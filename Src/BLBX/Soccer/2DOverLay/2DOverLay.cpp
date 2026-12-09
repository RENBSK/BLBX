#include "2DOverLay.h"

#include "Graphics/Graphics.h"
#include "Resource/Sprite/Sprite.h"
#include "Renderer/ShapeRenderer2D.h"

#include <imgui.h>
#include <algorithm>

void Soccer2DOverlay::Initialize()
{
	ShapeRenderer2D::Instance().Initialize(Graphics::Instance().GetDevice());

	m_courtSprite = std::make_unique<Sprite>(
		Graphics::Instance().GetDevice(),
		L"./Data/Sprite/SoccerCourt.png"
	);

	const auto& graphics = Graphics::Instance();

	const float screenW = graphics.GetScreenWidth();
	const float screenH = graphics.GetScreenHeight();

	const float scale = screenH / 720.0f;
	const float margin = 16.0f * scale;

	m_size = { 240.0f * scale, 150.0f * scale };

	// 常に画面の下中央へ配置
	m_pos =
	{
		(screenW - m_size.x) * 0.5f,
		screenH - m_size.y - margin
	};

	m_alpha = 0.65f;
}

void Soccer2DOverlay::Finalize()
{
	if (m_courtSprite)
	{
		m_courtSprite->Finalize();
		m_courtSprite.reset();
	}

	ShapeRenderer2D::Instance().Finalize();

	m_players.clear();
	m_hasBallPosition = false;
}

void Soccer2DOverlay::Render()
{
	if (!m_visible) return;
	if (!m_courtSprite) return;

	Graphics& graphics = Graphics::Instance();
	ID3D11DeviceContext* dc = Graphics::Instance().GetContext();

	m_courtSprite->render(
		Graphics::Instance().GetContext(),
		m_pos.x,
		m_pos.y,
		m_size.x,
		m_size.y,
		1.0f,
		1.0f,
		1.0f,
		m_alpha,
		0.0f
	);

	ShapeRenderer2D::Instance().Begin(dc);

	//パス線(仮)
	{

		/*bool hasOwner = false;
		bool hasPassTarget = false;

		DirectX::XMFLOAT2 ownerMapPos{};
		DirectX::XMFLOAT2 passTargetMapPos{};

		for (const auto& player : m_players)
		{
			if (player.isBallOwner)
			{
				ownerMapPos = WorldOverlay(player.position);
				hasOwner = true;
			}

			if (player.isPassTarget)
			{
				passTargetMapPos = WorldOverlay(player.position);
				hasPassTarget = true;
			}
		}

		if (hasOwner && hasPassTarget)
		{
			const int linePointCount = 20;

			for (int i = 0; i <= linePointCount; ++i)
			{
				float t = static_cast<float>(i) / static_cast<float>(linePointCount);

				float x = ownerMapPos.x + (passTargetMapPos.x - ownerMapPos.x) * t;
				float y = ownerMapPos.y + (passTargetMapPos.y - ownerMapPos.y) * t;

				ShapeRenderer2D::Instance().DrawPoint(
					x,
					y,
					2.5f,
					{ 0.0f, 1.0f, 0.0f, 1.0f }
				);
			}
		}*/
	}

	for (const auto& player : m_players)
	{
		DirectX::XMFLOAT2 mapPos = WorldOverlay(player.position);

		float radius = 7.0f;

		DirectX::XMFLOAT4 color = { 0.0f,0.0f,0.8f,1.0f };

		if (player.TeamNumber == 1)
		{
			color = { 0.8f,0.0f,0.0f,1.0f };
		}

		if (player.isSelected)
		{
			color = { 0.0f, 1.0f, 1.0f, 1.0f };
			radius = 8.0f;
		}

		if (player.isBallOwner)
		{
			color = { 1.0f, 1.0f, 0.0f, 1.0f };
			radius = 9.0f;
		}

		ShapeRenderer2D::Instance().DrawPoint(
			mapPos.x,
			mapPos.y,
			radius,
			color
		);
	}

	if (m_hasBallPosition)
	{
		DirectX::XMFLOAT2 ballMapPos = WorldOverlay(m_ballPosition);

		ShapeRenderer2D::Instance().DrawPoint(
			ballMapPos.x,
			ballMapPos.y,
			4.0f,
			{ 1.0f,1.0f,1.0f,1.0f }
		);
	}

	ShapeRenderer2D::Instance().End();
}


DirectX::XMFLOAT2 Soccer2DOverlay::WorldOverlay(const DirectX::XMFLOAT3& worldPos) const
{
	// +Z方向を画像の右へ
	float u = (worldPos.z - fieldMinZ) / (fieldMaxZ - fieldMinZ);

	// +X方向を画像の上へ
	float v = 1.0f - (worldPos.x - fieldMinX) / (fieldMaxX - fieldMinX);

	u = std::clamp(u, 0.0f, 1.0f);
	v = std::clamp(v, 0.0f, 1.0f);

	//左右反転
	u = 1.0 - u;

	// SoccerCourt.pngは612×459。
	// 白線の範囲は、およそX=21～590、Y=21～437
	const float imageX = 21.0f + u * (590.0f - 21.0f);
	const float imageY = 21.0f + v * (437.0f - 21.0f);

	return
	{
		m_pos.x + m_size.x * (imageX / 612.0f),
		m_pos.y + m_size.y * (imageY / 459.0f)
	};
}

void Soccer2DOverlay::ClearPlayers()
{
	m_players.clear();
}

void Soccer2DOverlay::AddPlayer(const DirectX::XMFLOAT3& position, int TeamNumber, bool isSelected, bool isBallOwner, bool isPlayerTarget)
{
	OverlayPlayer player;
	player.position = position;
	player.TeamNumber = TeamNumber;
	player.isSelected = isSelected;
	player.isBallOwner = isBallOwner;
	player.isPassTarget = isPlayerTarget;

	m_players.push_back(player);
}

void Soccer2DOverlay::SetBallPosition(const DirectX::XMFLOAT3& position)
{
	m_ballPosition = position;
	m_hasBallPosition = true;
}

void Soccer2DOverlay::ClearBallPosition()
{
	m_hasBallPosition = false;
}

void Soccer2DOverlay::DrawImGui()
{
#ifdef USE_IMGUI
	if (ImGui::Begin("2D Overlay Debug"))
	{
		DrawContentsImGui();
	}

	ImGui::End();
#endif
}

void Soccer2DOverlay::DrawContentsImGui()
{
#ifdef USE_IMGUI
	ImGui::Checkbox("Visible", &m_visible);

	ImGui::Separator();

	ImGui::DragFloat2("Position", &m_pos.x, 1.0f);
	ImGui::DragFloat2(
		"Size", &m_size.x, 1.0f, 50.0f, 1200.0f);
	ImGui::DragFloat(
		"Alpha", &m_alpha, 0.01f, 0.0f, 1.0f);

	ImGui::Separator();

	const auto& graphics = Graphics::Instance();
	const float screenW = graphics.GetScreenWidth();
	const float screenH = graphics.GetScreenHeight();

	if (ImGui::Button("Left Bottom"))
	{
		m_size = { 420.0f, 260.0f };
		m_pos = { 20.0f, screenH - m_size.y - 20.0f };
	}

	ImGui::SameLine();

	if (ImGui::Button("Center Bottom"))
	{
		m_size = { 420.0f, 260.0f };

		m_pos =
		{
			(screenW - m_size.x) * 0.5f,
			screenH - m_size.y - 20.0f
		};
	}

	if (ImGui::Button("Small"))
	{
		m_size = { 320.0f, 200.0f };
	}

	ImGui::SameLine();

	if (ImGui::Button("Large"))
	{
		m_size = { 520.0f, 320.0f };
	}
#endif
}