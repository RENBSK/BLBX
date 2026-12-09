#include "PlayerMovement.h"

#include "Soccer/Player/SoccerPlayer.h"

#include <cmath>
#include <algorithm>

void PlayerMovement::Update(
    SoccerPlayer& player,
    const DirectX::XMFLOAT3& direction,
    float moveSpeed,
    float elapsedTime)
{
    if (elapsedTime <= 0.0f)
    {
        return;
    }

    if (player.IsControlLocked())
    {
        m_velocity = { 0.0f, 0.0f, 0.0f };

        player.SetMovementSpeed(0.0f);
        return;
    }

    const PlayerParameters& parameters = player.GetParameters();

    //パラメーターからMaxSpeedを取ってくる
    const float maxSpeed = std::max(parameters.maxSpeed, 0.0f);
    //ドリブルの時にスピードを抑える
    const float speedLimit = player.GetHasBall() ? maxSpeed * 0.6f : maxSpeed;
    const float targetSpeed = std::clamp(moveSpeed, 0.0f, speedLimit);

    const float inputLengthSq =
        direction.x * direction.x +
        direction.z * direction.z;

    const bool hasInput = inputLengthSq > 0.000001f;

    // 前フレームから速さを引き継ぐ
    float speed = std::sqrt(
        m_velocity.x * m_velocity.x +
        m_velocity.z * m_velocity.z);

    const float previousSpeed = speed;

    DirectX::XMFLOAT3 moveDirection = { 0.0f, 0.0f, 0.0f };

    if (hasInput)
    {
        // このフレームで回せる最大角度
        float maxTurn =std::max(parameters.turnSpeed, 0.0f) * elapsedTime;

        if (player.GetAnimationState() == PlayerAnimationState::Dribble)
        {
            //ドリブル時は少し移動などに制限をかける
            maxTurn *= 0.8f;
        }

        // 回転後の向きを、今回の進行方向にする
        moveDirection = CalcMoveDirection(player.GetForward(), direction, maxTurn);

        // 速さだけ徐々に上げる
        const float acceleration = std::max(parameters.acceleration, 0.0f);

        speed = std::min(speed + acceleration * elapsedTime, targetSpeed);

        m_velocity =
        {
            moveDirection.x * speed,
            0.0f,
            moveDirection.z * speed
        };

        player.FaceToMoveDirection(moveDirection);
    }
    else
    {
        // 入力を離したら即停止
        speed = 0.0f;
        m_velocity = { 0.0f, 0.0f, 0.0f };
    }

    // 目標速度ではなく、実際に使用する速さを渡す
    player.SetMovementSpeed(speed);
    const bool justStopped = !hasInput && previousSpeed > maxSpeed * 0.5f;
    //アニメーション処理
    UpdateAnimation(player, speed, justStopped);

    const DirectX::XMFLOAT3 move =
    {
        m_velocity.x * elapsedTime,
        0.0f,
        m_velocity.z * elapsedTime
    };

    player.Move(move);
}

void PlayerMovement::UpdateAnimation(
    SoccerPlayer& player,
    float speed,
    bool justStopped)
{

    if (player.IsAutoAnimationEnabled())
    {
        if (justStopped)
        {

            // 止まった瞬間だけ開始
            player.ChangeAnimation(PlayerAnimationState::StopRuning, false);

        }
        else if (speed > 0.01f)
        {
            if (player.GetHasBall())
            {
                player.ChangeAnimation(PlayerAnimationState::Dribble, false);
            }
            // 再入力されたら、停止アニメ中でも移動へ戻る
            else if (speed > player.GetParameters().maxSpeed * 0.6f)
            {
                player.ChangeAnimation(PlayerAnimationState::Run, false);
            }
            else
            {
                player.ChangeAnimation(PlayerAnimationState::Walk, false);
            }
        }
        else if (player.GetAnimationState() != PlayerAnimationState::StopRuning)
        {
            // 停止アニメの再生中は Idle で上書きしない
            player.ChangeAnimation(PlayerAnimationState::Idle, false);
        }
    }
}

DirectX::XMFLOAT3 PlayerMovement::CalcMoveDirection(
    DirectX::XMFLOAT3 forward,
    DirectX::XMFLOAT3 direction,
    float maxTurnAngle)
{
    const float currentAngle = std::atan2(forward.x, forward.z);

    const float targetAngle = std::atan2(direction.x, direction.z);

    // 角度差を-π～πに収め、近い方向へ回す
    const float angleDiff = std::atan2(
        std::sin(targetAngle - currentAngle),
        std::cos(targetAngle - currentAngle));

    const float turn = std::clamp(angleDiff, -maxTurnAngle, maxTurnAngle);

    const float newAngle = currentAngle + turn;

    return { std::sin(newAngle), 0.0f, std::cos(newAngle) };
}
