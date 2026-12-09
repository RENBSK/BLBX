#pragma once

#include <DirectXMath.h>

class SoccerPlayer;
class SoccerBall;
class PlayerParameters;

/**
 * @brief 選手の移動、旋回、移動アニメーションを更新する。
 */
class PlayerMovement
{
public:
	/**
	 * @brief 指定された方向と速さをもとに、選手の移動を更新する。
	 * @param player 更新する選手。
	 * @param direction 操作入力やAIが指定した移動方向。
	 * @param moveSpeed 要求された移動速度。
	 * @param elapsedTime 前フレームからの経過時間
	 */
	void Update(
		SoccerPlayer& player,
		const DirectX::XMFLOAT3& direction,
		float moveSpeed,
		float elapsedTime);
	/**
	 * @brief 移動状態に応じて、待機・歩き・走りなどのモーションを選ぶ。
	 * @param player モーションを更新する選手。
	 * @param speed このフレームの実際の移動速度。
	 * @param justStopped 走っていた選手が、このフレームで止まったかどうか。
	 */
	void UpdateAnimation(
		SoccerPlayer& player,
		float speed,
		bool justStopped);
	/**
	 * @brief 現在の向きから希望方向へ、旋回できる範囲で向きを変える。
	 * @param forward 選手の現在の向き。
	 * @param direction 希望する移動方向。
	 * @param maxTurnAngle このフレームで旋回できる最大角度
	 * @return 旋回後の移動方向
	 */
	DirectX::XMFLOAT3 CalcMoveDirection(
		DirectX::XMFLOAT3 forward,
		DirectX::XMFLOAT3 direction,
		float maxTurnAngle);
	//現在の速度ベクトルを返す。
	DirectX::XMFLOAT3 GetVelocity() const
	{
		return m_velocity;
	}

private:
	//現在の移動速度
	DirectX::XMFLOAT3 m_velocity = { 0.0f,0.0f,0.0f };
};
