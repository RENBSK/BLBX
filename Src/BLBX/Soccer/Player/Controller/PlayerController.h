#pragma once

#include <DirectXMath.h>

#include <optional>


class SoccerPlayer;
class SoccerBall;
class DribbleController;

struct ControllerInfo
{
	const SoccerPlayer* passTarget = nullptr;
	DirectX::XMFLOAT3 GoalPos = {};
	std::optional<DirectX::XMFLOAT3> receivePos;
};

class PlayerController
{
public:
	//更新
	bool Update(
		SoccerPlayer& player,
		SoccerBall& ball,
		DribbleController& dribble,
		ControllerInfo& info,
		float elapsedTime);

	//入力方向を取る
	DirectX::XMFLOAT3 GetMoveDirection() const;

	void DrawImgui();

private:
	float m_passSpeed=10.0f;
	float m_shootSpeed=10.0f;

	bool m_isThroughPass = false;

private:
	// 自動受け取りの計算結果を表示するための情報
	struct ReceiveDebug
	{
		bool active = false;

		DirectX::XMFLOAT3 receivePos{};
		DirectX::XMFLOAT3 toReceive{};
		DirectX::XMFLOAT3 moveDirection{};
	};

	ReceiveDebug m_receiveDebug;
};