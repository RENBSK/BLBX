#include "AttackWideAI.h"

#include <limits>
#include <algorithm>

void AttackWideAI::SubmitRequests(
	const AIContext& context,
	AIMoveResolver& resolver,
	float elapsedTime)
{
	int TeamNumber = context.TeamNumber;
	const auto& blackboard = context.blackboard;
	auto& players = context.players;
	const auto& markTargets = context.markTargets;
	//Metaが割り当てたWide担当を取得する。
	const int WideIndex = blackboard.Get<int>(PlayerKeys::AttackWidePlayerIndex).value_or(-1);

	if (WideIndex < 0)
	{
		return;
	}
	//保持社を基準に候補位置を作る。
	int referenceIndex = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);
	//保持者がいなければ、パスの受け手を基準にする。
	if (referenceIndex < 0)
	{
		referenceIndex = blackboard.Get<int>(BallKeys::PassTarget).value_or(-1);
	}

	if (referenceIndex < 0 ||
		referenceIndex >= static_cast<int>(players.size()) ||
		!players[referenceIndex])
	{
		return;
	}

	DirectX::XMFLOAT3 referencePos = players[referenceIndex]->GetPosition();
	const auto GoalPos = blackboard.Get<DirectX::XMFLOAT3>(TeamKeys::GoalPosition);
	//基準選手から、攻めるゴールへの方向
	DirectX::XMFLOAT3 AttackDir =
	{
		GoalPos->x - referencePos.x,
		0.0f,
		GoalPos->z - referencePos.z
	};

	const float length = std::sqrt(AttackDir.x * AttackDir.x + AttackDir.z * AttackDir.z);
	//ゴールと同じ位置では、方向を正規化できない。
	if (length < 0.000001f)
	{
		return;
	}

	AttackDir.x /= length;
	AttackDir.z /= length;


	//目指す場所を計算で出す。
	DirectX::XMFLOAT3 targetPosition =
	{
		referencePos.x + m_WideDistance,
		0.0f,
		referencePos.z
	};


	//Wideならば保持者の状態も見たい。(体の向き、周りのの状態、近づくのも一個の手段、)
	//攻撃宝庫に対して、直角となる右方向を作る。
	DirectX::XMFLOAT3 rightDir =
	{
		AttackDir.z,
		0.0f,
		-AttackDir.x
	};
	//前後方向は、同じ高さに並ぶ位置と、前へ出る位置の2種類。
	const float  forwardDistances[] =
	{
		0.0f,
		m_ForwardDistance
	};
	//左右それぞれに、近い位置と遠い位置を用意する。
	//前後2種類×左右4種類で、最大8種類になる。
	float sideDistances[] =
	{
		-m_WideDistance,
		-m_WideDistance * 0.5f,
		m_WideDistance * 0.5f,
		m_WideDistance
	};
	const int OwnerInedx = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);
	//現在の処理では、保持者のいないパス中もここで終了する。
	if (OwnerInedx < 0)
	{
		return;
	}
	//位置ではなく、基準選手が向いている方向を取得する。
	DirectX::XMFLOAT3 OwnerForward = players[referenceIndex]->GetPosition();
	//向きと攻撃方向の内積
	//両方向の長さが1なら、1に近いほどを向いている。
	float dot = (OwnerForward.x * AttackDir.x + OwnerForward.z * AttackDir.z);
	// 長さ1の方向同士なら、0.5は約60度の向きの差に相当する。
	const float FacingForward = dot >= 0.5f;
	std::vector<DirectX::XMFLOAT3> candidates;
	// 前後の距離と左右の距離を組み合わせて、候補位置を作る。
	for (float forwardDistance : forwardDistances)
	{
		//前を向いていなければ、前方へ出る候補は作らない。
		if (forwardDistance > 0.0f && !FacingForward)
		{
			continue;
		}

		for (float sideDistance : sideDistances)
		{
			DirectX::XMFLOAT3 candidate =
			{
				referencePos.x + AttackDir.x * forwardDistance + rightDir.x * sideDistance,
				players[WideIndex]->GetPosition().y,
				referencePos.z + AttackDir.z * forwardDistance + rightDir.z * sideDistance
			};
			//実際に移動できるコート内の位置に補正する。
			candidate = m_attackEval.ClampToPitch(candidate);

			//攻めるゴールラインに近すぎる候補は除外する。
			constexpr float goalMargin = 1.0f;

			if (std::abs(candidate.z - GoalPos->z) < goalMargin)
			{
				continue;
			}

			candidates.push_back(candidate);
		}
	}
	//大きいほどよい評価なので、負の無限大から比較する。
	float bestCost = -std::numeric_limits<float>::infinity();
	int index = -1;

	for (int i = 0; i < static_cast<int>(candidates.size()); ++i)
	{
		//基準選手から候補へ向かう直線と、最寄りの敵との横距離。
		float cost = m_attackEval.CalcPassSpace(referencePos, candidates[i], players, TeamNumber);
		
		//横距離を0～1の評価を入れて変換する。
		//1.0f以上離れていれば、十分な間隔があるとして同じ評価にする。
		const float passScore =std::clamp(cost / 1.0f, 0.0f, 1.0f);

		const auto playerPos = players[WideIndex]->GetPosition();

		const float dx = candidates[i].x - playerPos.x;
		const float dz = candidates[i].z - playerPos.z;

		const float moveDistance = std::sqrt(dx * dx + dz * dz);

		// 遠い候補ほど移動の負担を加える。
		//パスコースだけで選び、遠くまで移動し続けることを抑える。
		constexpr float moveCostWeight = 0.1f;
		const float moveCost = moveDistance * moveCostWeight;

		//パスコースの評価と、移動の負担を合わせた最終評価
		const float score = passScore - moveCost;
		if (score>bestCost)
		{
			bestCost = score;
			index = i;
		}
	}
	//全候補が除外された場合は、移動要求を提出しない。
	if (index < 0)
	{
		return;
	}

	targetPosition = candidates[index];

	//Wide担当の基本的な位置取りとして提出する。
	AIMoveRequest request;
	request.active = true;

	request.type = AIMoveRequestType::Base;
	request.reason = AIMoveReason::Wide;
	request.mode = AIMoveMode::Arrive;

	request.priority = 45;
	request.utility = 0.5;
	request.urgency = 0.3;

	request.confirmationTime = 0.10f;
	request.minCommitmentTime = 0.30f;

	request.targetPosition = targetPosition;

	request.moveSpeed = 3.0f;

	request.stopDistance = 0.2f;

	resolver.Submit(WideIndex, request);
}

void AttackWideAI::DrawImGui()
{
#ifdef USE_IMGUI
		ImGui::SliderFloat(u8"横幅を取る距離###Wide distance", &m_WideDistance, -15.0f, 15.0f, "%.2f");
		ImGui::SliderFloat(u8"前後に取る距離###Forward distance", &m_ForwardDistance, -15.0f, 15.0f, "%.2f");
#endif
}

