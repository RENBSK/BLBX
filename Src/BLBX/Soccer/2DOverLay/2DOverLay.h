#pragma once

#include <memory>
#include <vector>
#include <DirectXMath.h>

class Sprite;

class Soccer2DOverlay
{
public:
	void Initialize();
	void Finalize();
	void Render();
	void DrawImGui();

	DirectX::XMFLOAT2 WorldOverlay(const DirectX::XMFLOAT3& worldPos) const;

	void ClearPlayers();

	void AddPlayer(
		const DirectX::XMFLOAT3& position,
		int TeamNumber,
		bool isSelected,
		bool isBallOwner,
		bool isPlayerTarget
	);

	void SetBallPosition(const DirectX::XMFLOAT3& position);
	void ClearBallPosition();

	void DrawContentsImGui();
private:
	struct OverlayPlayer
	{
		DirectX::XMFLOAT3 position;
		int TeamNumber = 0;
		bool isSelected = false;
		bool isBallOwner = false;
		bool isPassTarget = false;
	};

private:
	std::unique_ptr<Sprite> m_courtSprite;

	std::vector<OverlayPlayer> m_players;

	DirectX::XMFLOAT3 m_ballPosition = { 0.0f, 0.0f, 0.0f };
	bool m_hasBallPosition = false;


	DirectX::XMFLOAT2 m_pos = { 480.0f,515.0f };
	DirectX::XMFLOAT2 m_size = { 320.0f,200.0f };
	float m_alpha = 0.85f;

	const float fieldMinX = -5.4f;
	const float fieldMaxX = 5.6f;

	// 全コート画像に対応する範囲
	const float fieldMinZ = -10.7f;
	const float fieldMaxZ = 10.45f;

	bool m_visible=true;
};