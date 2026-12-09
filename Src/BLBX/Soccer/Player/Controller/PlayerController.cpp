#include "PlayerController.h"

#include "Graphics/Camera/Camera.h"
#include "Soccer/Player/SoccerPlayer.h"
#include "Soccer/Ball/SoccerBall.h"
#include "Soccer/Player/Dribble/DribbleController.h"
#include "Input/Input.h"
#include <cmath>

#include <Windows.h>
#ifdef USE_IMGUI
#include <imgui.h>
#endif

bool PlayerController::Update(
	SoccerPlayer& player, 
	SoccerBall& ball, 
	DribbleController& dribble,
	ControllerInfo& info,
	float elapsedTime)
{
	m_receiveDebug = {};

	const auto direction = GetMoveDirection();

	bool hasBall = player.GetHasBall();

	//選手はタッチで確定した方向へ進む
	auto moveDirection = hasBall 
		? dribble.GetPlayerMoveDirection(direction) : direction;

	//受け取り位置が登録されている場合
	if (info.receivePos && !hasBall)
	{
		const auto playerPos = player.GetPosition();
		DirectX::XMFLOAT3 receivePos = *info.receivePos;
		DirectX::XMFLOAT3 toReceive =
		{
			receivePos.x - playerPos.x,
			0.0f,
			receivePos.z - playerPos.z
		};

		const float length = std::sqrt(
			toReceive.x * toReceive.x +
			toReceive.z * toReceive.z);

		const auto forward = player.GetForward();

		const float ahead =
			toReceive.x * forward.x +
			toReceive.z * forward.z;

		// 自動移動できる目標がなければ、その場で待つ
		moveDirection = { 0.0f, 0.0f, 0.0f };

		// 前方にある間だけ、受け取り位置へ向かう
		if (length > 0.05f && ahead > 0.0f)
		{
			moveDirection =
			{
				toReceive.x / length,
				0.0f,
				toReceive.z / length
			};
		}

		m_receiveDebug.active = true;
		m_receiveDebug.receivePos = receivePos;
		m_receiveDebug.toReceive = toReceive;
		m_receiveDebug.moveDirection = moveDirection;
	}

	//プレイヤーの移動・旋回
	player.UpdateMovement(moveDirection, player.GetParameters().maxSpeed, elapsedTime);

	if (!hasBall)
	{
		dribble.Reset();
		m_isThroughPass = false;
		return false;
	}

	dribble.UpdateDribble(player, ball, player.GetVelocity(), direction, elapsedTime);

	const auto& pad = Input::Instance().GetGamePad();
	const auto press = pad.GetButtonDown();

	const bool isPassing = player.GetAnimationState() == PlayerAnimationState::Pass_Right;
	const bool isShooting = player.GetAnimationState() == PlayerAnimationState::Shoot;

	const bool passInput =(press & GamePad::BTN_A) != 0 ||(GetAsyncKeyState('P') & 0x8000) != 0;

	const bool throughpassInput =(press & GamePad::BTN_Y) != 0 ||(GetAsyncKeyState('M') & 0x8000) != 0;

	const bool shootInput =(press & GamePad::BTN_X) != 0 ||(GetAsyncKeyState('C') & 0x8000) != 0;

	bool kicked = false;

	// パス開始前に種類を決め、アニメーション中は維持する
	if (!isPassing && !isShooting)
	{
		if (throughpassInput)
		{
			m_isThroughPass = true;
		}
		else if (passInput)
		{
			m_isThroughPass = false;
		}
	}

	if (isShooting || (shootInput && !isPassing))
	{
		kicked = player.Shoot(info.GoalPos, ball, m_shootSpeed);
	}
	else if ((passInput || isPassing||m_isThroughPass) && info.passTarget && info.passTarget != &player)
	{
		if (m_isThroughPass)
		{
			kicked = player.ThroughPass(ball, info.passTarget, m_passSpeed);
		}
		else
		{
			kicked = player.Pass(ball, info.passTarget->GetPosition(), m_passSpeed);
		}
	}

	if (kicked)
	{
		dribble.Reset();
		m_isThroughPass = false;
	}

	return kicked;
}

DirectX::XMFLOAT3 PlayerController::GetMoveDirection() const
{
    using namespace DirectX;

    Camera& camera = Camera::Instance();

	XMFLOAT3 eyePos = camera.GetEye();
	XMFLOAT3 focusPos = camera.GetFocus();

	XMVECTOR eye = XMLoadFloat3(&eyePos);
	XMVECTOR focus = XMLoadFloat3(&focusPos);

    XMVECTOR cameraForward = focus - eye;

    cameraForward = XMVectorSetY(cameraForward, 0.0f);

	if (XMVectorGetX(XMVector3LengthSq(cameraForward)) < 0.000001f)
	{
		cameraForward = DirectX::XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
	}
	else
	{
		cameraForward = XMVector3Normalize(cameraForward);
	}

	// カメラから見た右方向
	XMVECTOR up = DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
	XMVECTOR cameraRight = XMVector3Normalize(XMVector3Cross(up, cameraForward));

	const auto& pad = Input::Instance().GetGamePad();

	// 左スティックを、カメラ基準の移動方向へ変換する
	XMVECTOR MoveVec = cameraRight * pad.GetAxisLX() + cameraForward * pad.GetAxisLY();

	//if (GetAsyncKeyState('W') & 0x8000)
	//{
	//	MoveVec += cameraForward;
	//}
	//if (GetAsyncKeyState('S') & 0x8000)
	//{
	//	MoveVec -= cameraForward;
	//}
	//if (GetAsyncKeyState('D') & 0x8000)
	//{
	//	MoveVec += cameraRight;
	//}
	//if (GetAsyncKeyState('A') & 0x8000)
	//{
	//	MoveVec -= cameraRight;
	//}

	if (XMVectorGetX(XMVector3LengthSq(MoveVec)))
	{
		MoveVec = XMVector3Normalize(MoveVec);
	}

	XMFLOAT3 move;

	XMStoreFloat3(&move, MoveVec);

	return move;
}

void PlayerController::DrawImgui()
{
#ifdef USE_IMGUI
	if (ImGui::CollapsingHeader(u8"パス・シュートの設定###Kick settings"))
	{
		ImGui::SliderFloat(
			u8"パスの速度###Pass speed", &m_passSpeed,
			1.0f, 30.0f, "%.1f");

		ImGui::SliderFloat(
			u8"シュートの速度###Shoot speed", &m_shootSpeed,
			1.0f, 30.0f, "%.1f");
	}

	if (ImGui::CollapsingHeader(u8"パス受け取り中の自動移動###Auto Receive"))
	{
		const auto& debug = m_receiveDebug;

		if (!debug.active)
		{
			ImGui::TextDisabled(u8"現在は自動移動していません");
		}
		else
		{
			ImGui::Text(
				u8"受け取り目標：X %.2f / Z %.2f",
				debug.receivePos.x, debug.receivePos.z);

			ImGui::Text(
				u8"目標までの位置差：X %.3f / Z %.3f",
				debug.toReceive.x, debug.toReceive.z);

			ImGui::Text(
				u8"自動移動の方向：X %.3f / Z %.3f",
				debug.moveDirection.x, debug.moveDirection.z);
		}
	}
#endif
}
