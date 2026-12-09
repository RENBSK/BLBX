#pragma once

#include "Evaluation.h"

class AttackEval
{
public:
	//パスの直線から最も近い敵までの距離
	float CalcPassSpace(
		const DirectX::XMFLOAT3& OwnerPos,
		const DirectX::XMFLOAT3& targetPos,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players,
		int TeamNumber);

	//攻撃の担当コスト
	std::vector<std::vector<float>> CalcAttackCost(
		const DirectX::XMFLOAT3& Apos,
		const DirectX::XMFLOAT3& Bpos,
		const DirectX::XMFLOAT3& OwnerPos,
		const DirectX::XMFLOAT3& GoalPos,
		const BlackBoard& blackboard,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players);

	DirectX::XMFLOAT3 ClampToPitch(DirectX::XMFLOAT3 pos);
};
