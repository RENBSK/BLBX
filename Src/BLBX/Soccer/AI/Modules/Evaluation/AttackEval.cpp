#include "AttackEval.h"

#include "Soccer/AI/Core/BlackBoard.h"
#include "Soccer/AI/Keys/BlackBoardKeys.h"
#include "Soccer/Player/SoccerPlayer.h"

#include <algorithm>
#include <cmath>
#include<limits>

float AttackEval::CalcPassSpace(
    const DirectX::XMFLOAT3& OwnerPos, 
    const DirectX::XMFLOAT3& targetPos, 
    const std::vector<std::unique_ptr<SoccerPlayer>>& players, 
    int TeamNumber)
{
	// 最小値を探すため、最初は正の無限大にする
		// 調べる相手がいなければ、無限大のまま返る
	float minSideSlip = std::numeric_limits<float>::infinity();

	for (const auto& player : players)
	{
		// 選手が存在しない、または自チームなら対象外
		if (!player || player->GetTeamNumber() == TeamNumber)
		{
			continue;
		}

		DirectX::XMFLOAT3 enemyPos = player->GetPosition();

		// 保持者から敵への位置差
		// 横距離を求めたいので、こちらは正規化しない
		DirectX::XMFLOAT3 OwnerToEnemy =
		{
			enemyPos.x - OwnerPos.x,
			0.0f,
			enemyPos.z - OwnerPos.z
		};

		// 保持者から、調べる候補位置への位置差
		DirectX::XMFLOAT3 OwnerToTarget =
		{
			targetPos.x - OwnerPos.x,
			0.0f,
			targetPos.z - OwnerPos.z
		};

		// 保持者から候補位置までの距離
		float length = std::sqrt(OwnerToTarget.x * OwnerToTarget.x + OwnerToTarget.z * OwnerToTarget.z);

		// 保持者と候補位置が同じなら、方向を計算できない
		if (length <= 0.00001f)
		{
			continue;
		}

		// パス方向を長さ1にする
		// これにより、下の計算結果を横距離として扱える
		OwnerToTarget.x /= length;
		OwnerToTarget.z /= length;

		// パスの直線から、この敵までの横距離
		float sideSlip = std::abs(OwnerToTarget.x * OwnerToEnemy.z - OwnerToTarget.z * OwnerToEnemy.x);

		// 全相手の中で、一番小さい横距離を残す
		// 括弧はWindowsのminマクロとの衝突を避けるため
		minSideSlip = (std::min)(minSideSlip, sideSlip);
	}

	return minSideSlip;
}

std::vector<std::vector<float>> AttackEval::CalcAttackCost(
	const DirectX::XMFLOAT3& Apos,
	const DirectX::XMFLOAT3& Bpos,
	const DirectX::XMFLOAT3& OwnerPos,
	const DirectX::XMFLOAT3& GoalPos,
	const BlackBoard& blackboard,
	const std::vector<std::unique_ptr<SoccerPlayer>>& players)
{
	//保持者から攻撃ゴールへの方向
	DirectX::XMFLOAT3 attackDir =
	{
		GoalPos.x - OwnerPos.x,
		0.0f,
		GoalPos.z - OwnerPos.z
	};

	const float length = std::sqrt(attackDir.x * attackDir.x + attackDir.z * attackDir.z);

	if (length < 0.000001f)
	{
		return{};
	}

	attackDir.x /= length;
	attackDir.z /= length;

	//仮位置からではなくて、現在地から負担などを足していく？
	{
		DirectX::XMFLOAT3 AposDir =
		{
			Apos.x - OwnerPos.x,
			0.0f,
			Apos.z - OwnerPos.z
		};

		const float length = std::sqrt(AposDir.x * AposDir.x + AposDir.z * AposDir.z);

		if (length < 0.00001f)
		{
			return {};
		}

		AposDir.x /= length;
		AposDir.z /= length;

		const int OwnerTeam = blackboard.Get<int>(BallKeys::OwnerTeam).value_or(-1);

		float PassDanger = CalcPassSpace(OwnerPos, Apos, players, OwnerTeam);

		//仮でコースから敵が2m以上離れていれば十分とする
		const float safeWidth = 2.0f;

		const float passScore = std::clamp(PassDanger / safeWidth, 0.0f, 1.0f);

		const float supportCost = 1.0 - passScore;

	}

	//仮の位置設定
	const float supportForward = 2.0f;
	const float supportSide = -2.0f;

	const float wideForward = 6.0f;
	const float wideSide = 3.0f;

	const DirectX::XMFLOAT3 supportPos =
	{
		OwnerPos.x + attackDir.x * supportForward + attackDir.z * supportSide,
		0.0f,
		OwnerPos.z + attackDir.z * supportForward - attackDir.x * supportSide,
	};

	const DirectX::XMFLOAT3 widePos =
	{
		OwnerPos.x + attackDir.x * wideForward + attackDir.z * wideSide,
		0.0f,
		OwnerPos.z + attackDir.z * wideForward - attackDir.x * wideSide,
	};

	//選手の並び。
	const DirectX::XMFLOAT3 playerPositions[2] =
	{
		Apos,
		Bpos
	};

	//役割の並び。
	const DirectX::XMFLOAT3 rolePositions[2] =
	{
		supportPos,
		widePos
	};


	std::vector<std::vector<float>> costs(2, std::vector<float>(2, 0.0f));

	for (int i = 0; i < 2; ++i)
	{
		for (int j = 0; j < 2; ++j)
		{
			const float dx = rolePositions[j].x - playerPositions[i].x;

			const float dz = rolePositions[j].z - playerPositions[i].z;

			costs[i][j] = std::sqrt(dx * dx + dz * dz);
		}
	}

	return costs;
}

DirectX::XMFLOAT3 AttackEval::ClampToPitch(DirectX::XMFLOAT3 pos)
{
	constexpr float minX = -5.4f;
	constexpr float maxX = 5.6f;
	constexpr float minZ = 0.0f;
	constexpr float maxZ = 10.45f;
	constexpr float margin = 0.2f;

	pos.x = std::clamp(pos.x, minX + margin, maxX - margin);
	pos.z = std::clamp(pos.z, minZ + margin, maxZ - margin);
	return pos;
}
