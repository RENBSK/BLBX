#include "DefenceEval.h"

#include "Soccer/AI/Core/BlackBoard.h"
#include "Soccer/AI/Keys/BlackBoardKeys.h"
#include "Soccer/Player/SoccerPlayer.h"

#include <algorithm>
#include <cmath>
#include<limits>

#ifdef USE_IMGUI
#include <imgui.h>
#endif

Evaluation DefenceEval::Calculation(
    const BlackBoard& blackboard, 
    std::vector<std::unique_ptr<SoccerPlayer>>& players, 
    int playerIndex, 
    float elapsedTime)
{
	//距離を0～1の評価へ変換する際の基準
	const float Maxreach = m_MaxReach;
	const float Maxdanger = m_MaxDangerDistance;
	//選ばれたプレイヤーの位置
	DirectX::XMFLOAT3 PlayerPos = players[playerIndex]->GetPosition();
	//保持者の位置
	int OwnerIndex = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);
	//この計算は保持者を対象とする。
	//パス中など、保持者がいない場合は初期値の評価を返す。
	if (OwnerIndex < 0)
	{
		return Evaluation{};
	}
	DirectX::XMFLOAT3 OwnerPos = players[OwnerIndex]->GetPosition();
	//守備選手から保持者への位置差。
	//高さを除き、コート状のXZ平面で距離を調べる。
	DirectX::XMFLOAT3 targetDirection =
	{
		OwnerPos.x - PlayerPos.x,
		0.0f,
		OwnerPos.z - PlayerPos.z
	};

	float distance = DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMLoadFloat3(&targetDirection)));

	//最大距離からみて、今の距離の割合を計算し、近ければ高く
	//選ばれたプレイヤーから保持者までの距離
	float nearScore = std::clamp(1.0f - distance / Maxreach, 0.0f, 1.0f);

	//ゴールから保持者までの距離
	const auto GoalPos = blackboard.Get<DirectX::XMFLOAT3>(TeamKeys::DefendGoalPosition);

	DirectX::XMFLOAT3 GoalDirection =
	{
		GoalPos->x - OwnerPos.x,
		0.0f,
		GoalPos->z - OwnerPos.z
	};

	float Goaldistance = DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMLoadFloat3(&GoalDirection)));

	//ゴールまでの距離が近ければ危険度を上げる
	//次はある範囲に入れば、より危険度を増すように
	float nearGoal = std::clamp(1.0f - Goaldistance / Maxdanger, 0.0f, 1.0f);

	//仮制作
	const float halfWidth = m_DangerHalfWidth;
	const float depth = m_DangerDepth;
	//ゴールからピッチ内へ向かうz方向
	const float frontSign = GoalPos->z < 0.0 ? 1.0f : -1.0f;
	const float sideDistance = OwnerPos.x - GoalPos->x;
	const float frontDistance = (OwnerPos.z - GoalPos->z) * frontSign;
	// 横・奥行きそれぞれを、危険範囲の大きさで割る。
	// 横端や奥行きの端に達すると、その方向の割合が1になる。
	const float xRate = sideDistance / halfWidth;
	const float zRate = frontDistance / depth;
	// 楕円の内外を調べる値。
	// 1以下なら楕円内、1より大きければ楕円外。
	const float ellipseValue = xRate * xRate + zRate * zRate;

	const bool inside = frontDistance >= 0.0f && ellipseValue <= 1.0f;

	const float areaDanger = inside ? 1.0f - std::sqrt(ellipseValue) : 0.0f;

	const float baseDanger = std::clamp(1.0f - Goaldistance / Maxreach, 0.0f, 1.0f);

	// ゴールへ近いほど高くなる、基本の危険度
	const float distanceDanger = nearGoal;

	// 危険エリア内にいることによる追加分
	const float areaBonus = areaDanger * m_AreaDangerBoost;

	// 最終的な危険度を0～1に収める
	const float danger = std::clamp(distanceDanger + areaBonus, 0.0f, 1.0f);

	Evaluation evaluation;

	evaluation.distance = distance;
	evaluation.goalDistance = Goaldistance;

	evaluation.nearScore = nearScore;
	evaluation.nearGoal = nearGoal;
	evaluation.areaDanger = areaDanger;
	evaluation.danger = danger;

	evaluation.insideDangerArea = inside;

	evaluation.utility = danger * nearScore;
	evaluation.urgency = danger;

	return evaluation;
}

float DefenceEval::CalculationCover(
	const DirectX::XMFLOAT3& ownerPos, 
	const DirectX::XMFLOAT3& playerPos, 
	const DirectX::XMFLOAT3& goalPos)
{
	DirectX::XMFLOAT3 OwnerToPlayer =
	{
		playerPos.x - ownerPos.x,
		0.0f,
		playerPos.z - ownerPos.z
	};

	DirectX::XMFLOAT3 OwnerToGoal =
	{
		goalPos.x - ownerPos.x,
		0.0f,
		goalPos.z - ownerPos.z
	};


	const float length = std::sqrt(
		OwnerToGoal.x * OwnerToGoal.x +
		OwnerToGoal.z * OwnerToGoal.z);

	if (length <= 0.000001f)
	{
		return 0.0f;
	}

	OwnerToGoal.x /= length;
	OwnerToGoal.z /= length;

	//前方の距離の計算
	float distanceTowardGoal = OwnerToPlayer.x * OwnerToGoal.x + OwnerToPlayer.z * OwnerToGoal.z;

	//保持者より後ろなら守れてない。
	if (distanceTowardGoal <= 0.0f)
	{
		return 0.0f;
	}

	//ゴールへの直線からの横ずれ
	float sideSlip = std::abs(OwnerToPlayer.x * OwnerToGoal.z - OwnerToPlayer.z * OwnerToGoal.x);

	const float score = std::clamp(1.0f - sideSlip / m_MaxSideSlip, 0.0f, 1.0f);

	return score;
}

float DefenceEval::CalcMarkThreat(
	const DirectX::XMFLOAT3& opponentPos, 
	const DirectX::XMFLOAT3& goalPos, 
	bool hasBall)
{
	if (hasBall)
	{
		return 1.0f;
	}

	const float dx = goalPos.x - opponentPos.x;
	const float dz = goalPos.z - opponentPos.z;
	const float distance = std::sqrt(dx * dx + dz * dz);

	const float nearGoal = std::clamp(1.0f - distance / m_MaxDangerDistance, 0.0f, 1.0f);

	//遠い選手でも最低限の警戒を残す
	return 0.15f + nearGoal * 0.7f;
}

float DefenceEval::CalcMarkCost(
	const DirectX::XMFLOAT3& defenderPos, 
	const DirectX::XMFLOAT3& opponentPos, 
	const DirectX::XMFLOAT3& goalPos, 
	float threat)
{
	constexpr float markDistance = 1.0f;

	float dirX = goalPos.x - opponentPos.x;
	float dirZ = goalPos.z - opponentPos.z;

	const float goalDistance =
		std::sqrt(dirX * dirX + dirZ * dirZ);

	if (goalDistance <= 0.00001f)
	{
		// ゴール方向を作れない位置は、評価上の大きな負担とする
		return 10.0f;
	}

	dirX /= goalDistance;
	dirZ /= goalDistance;

	// 相手からゴール側へ間合いを取った、対応の目安位置
	const float targetX = opponentPos.x + dirX * markDistance;
	const float targetZ = opponentPos.z + dirZ * markDistance;

	const float dx = targetX - defenderPos.x;
	const float dz = targetZ - defenderPos.z;

	const float moveDistance = std::sqrt(dx * dx + dz * dz);

	const float moveCost = std::clamp(
		moveDistance / m_MaxReach,
		0.0f,
		1.0f);

	// 守備選手が、相手よりどれだけゴール側にいるか
	const float toDefenderX = defenderPos.x - opponentPos.x;
	const float toDefenderZ = defenderPos.z - opponentPos.z;

	const float depth = toDefenderX * dirX + toDefenderZ * dirZ;

	// 相手と同じ位置や後ろなら負担が高い
	// ゴール側へmarkDistance以上入れていれば0
	const float positionCost = std::clamp(
		1.0f - depth / markDistance,
		0.0f,
		1.0f);

	return threat * (moveCost + positionCost * 0.5f);
}

void DefenceEval::DrawImGui()
{
#ifdef USE_IMGUI
	if (!ImGui::TreeNode("Calculation settings"))
	{
		return;
	}

	if (ImGui::TreeNode("Distance evaluation"))
	{
		ImGui::SliderFloat(u8"近さを評価する基準距離###Reach distance",&m_MaxReach,0.5f, 20.0f, "%.2f");

		ImGui::TextDisabled(u8"保持者との距離がこの値以上なら、近さの評価は0になります。");

		ImGui::SliderFloat(u8"ゴールへの近さを評価する距離###Goal danger distance",&m_MaxDangerDistance,0.5f, 20.0f, "%.2f");

		ImGui::TextDisabled(u8"ゴールまでの距離がこの値以上なら、距離による危険度は0になります。");

		ImGui::TreePop();
	}

	if (ImGui::TreeNode("Danger area"))
	{
		ImGui::SliderFloat(u8"危険エリアの横半径###Half width",&m_DangerHalfWidth,0.1f, 8.0f, "%.2f");

		ImGui::Text(u8"危険エリアの全幅：%.2f",m_DangerHalfWidth * 2.0f);

		ImGui::SliderFloat(u8"危険エリアの奥行き###Depth",&m_DangerDepth,0.1f, 10.0f, "%.2f");

		ImGui::SliderFloat(u8"危険エリアによる最大加算###Additional danger",&m_AreaDangerBoost,0.0f, 1.0f, "%.2f");

		ImGui::TextDisabled(u8"エリア評価が1のとき、危険度に加える最大値です。");

		ImGui::TreePop();
	}

	if (ImGui::TreeNode("Coverage evaluation"))
	{
		ImGui::SliderFloat(u8"進路からの横ずれの許容距離###Max side slip",&m_MaxSideSlip,0.1f, 3.0f, "%.2f");

		ImGui::TextDisabled(u8"進路からこの距離以上ずれると、守れている度合いは0になります。");

		ImGui::TreePop();
	}

	ImGui::TreePop();
#endif
}

void DefenceEval::DrawDangerImGui(const Evaluation& evaluation) const
{
#ifdef USE_IMGUI
	if (!ImGui::TreeNode(u8"危険度の内訳###DangerBreakdown"))
	{
		return;
	}

	const float danger =
		std::clamp(evaluation.danger, 0.0f, 1.0f);

	const float areaBonus =
		evaluation.areaDanger * m_AreaDangerBoost;

	// 危険度に応じた表示色と、表示用の区分
	ImVec4 dangerColor;
	const char* dangerLevel;

	if (danger >= 0.7f)
	{
		dangerColor = ImVec4(1.0f, 0.35f, 0.25f, 1.0f);
		dangerLevel = u8"高い";
	}
	else if (danger >= 0.35f)
	{
		dangerColor = ImVec4(1.0f, 0.8f, 0.25f, 1.0f);
		dangerLevel = u8"中程度";
	}
	else
	{
		dangerColor = ImVec4(0.35f, 0.85f, 0.5f, 1.0f);
		dangerLevel = u8"低い";
	}

	// 最初に、AIが使った最終結果を表示する。
	ImGui::TextColored(
		dangerColor,
		u8"最終危険度：%.0f%%",
		danger * 100.0f);

	ImGui::PushStyleColor(
		ImGuiCol_PlotHistogram,
		dangerColor);

	ImGui::ProgressBar(
		danger,
		ImVec2(-1.0f, 24.0f));

	ImGui::PopStyleColor();

	ImGui::Text(
		u8"表示上の目安：%s",
		dangerLevel);

	ImGui::Spacing();
	ImGui::Separator();

	ImGui::Text(
		u8"保持者から守るゴールまで：%.2f",
		evaluation.goalDistance);

	ImGui::TextColored(
		evaluation.insideDangerArea
		? ImVec4(1.0f, 0.65f, 0.25f, 1.0f)
		: ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
		u8"ゴール前の危険エリア：%s",
		evaluation.insideDangerArea
		? u8"入っている"
		: u8"入っていない");

	ImGui::Spacing();

	// すべて0～100％の共通スケールで表示する。
	if (ImGui::BeginTable(
		"DangerContributions",
		3,
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_BordersInnerV |
		ImGuiTableFlags_SizingStretchProp))
	{
		ImGui::TableSetupColumn(u8"危険になる要素");

		ImGui::TableSetupColumn(
			u8"加算分",
			ImGuiTableColumnFlags_WidthFixed,
			60.0f);

		ImGui::TableSetupColumn(u8"大きさ");
		ImGui::TableHeadersRow();

		auto DrawRow = [](
			const char* label,
			float value,
			const ImVec4& color)
			{
				ImGui::TableNextRow();

				ImGui::TableSetColumnIndex(0);
				ImGui::TextUnformatted(label);

				ImGui::TableSetColumnIndex(1);
				ImGui::Text("%.0f%%", value * 100.0f);

				ImGui::TableSetColumnIndex(2);

				ImGui::PushStyleColor(
					ImGuiCol_PlotHistogram,
					color);

				ImGui::ProgressBar(
					std::clamp(value, 0.0f, 1.0f),
					ImVec2(-1.0f, 0.0f),
					"");

				ImGui::PopStyleColor();
			};

		DrawRow(
			u8"ゴールへの近さ",
			evaluation.nearGoal,
			ImVec4(0.3f, 0.65f, 1.0f, 1.0f));

		DrawRow(
			u8"危険エリア内の追加分",
			areaBonus,
			ImVec4(1.0f, 0.65f, 0.25f, 1.0f));

		ImGui::EndTable();
	}

	ImGui::TextWrapped(
		u8"この2つを足して、0～100%%に収めた値が最終危険度です。");

	ImGui::Spacing();

	// 細かい式は、必要なときだけ開いて確認する。
	if (ImGui::TreeNode(u8"計算を詳しく見る###DangerDetails"))
	{
		ImGui::TextUnformatted(u8"① ゴールへの近さ");

		ImGui::TextWrapped(
			u8"ゴールに近いほど高くなります。距離が%.2f以上なら0%%です。",
			m_MaxDangerDistance);

		ImGui::Text(
			u8"計算：1 - %.2f / %.2f → %.2f",
			evaluation.goalDistance,
			m_MaxDangerDistance,
			evaluation.nearGoal);

		ImGui::Spacing();
		ImGui::Separator();

		ImGui::TextUnformatted(u8"② 危険エリア内の追加分");

		ImGui::TextWrapped(
			u8"ゴール前の半楕円内にいる場合、中心に近いほど加算します。");

		ImGui::Text(
			u8"エリアの全幅：%.2f",
			m_DangerHalfWidth * 2.0f);

		ImGui::Text(
			u8"エリアの奥行き：%.2f",
			m_DangerDepth);

		ImGui::Text(
			u8"エリア内の評価：%.2f",
			evaluation.areaDanger);

		ImGui::Text(
			u8"加算の最大値：%.0f%%",
			m_AreaDangerBoost * 100.0f);

		ImGui::Text(
			u8"計算：%.2f × %.2f = %.2f",
			evaluation.areaDanger,
			m_AreaDangerBoost,
			areaBonus);

		ImGui::Spacing();
		ImGui::Separator();

		ImGui::TextUnformatted(u8"③ 最終危険度");

		ImGui::Text(
			u8"距離の評価 %.2f ＋ エリア加算 %.2f",
			evaluation.nearGoal,
			areaBonus);

		ImGui::Text(
			u8"合計を0～1に収める → %.2f",
			evaluation.danger);

		ImGui::TextDisabled(
			u8"※危険度は評価値で、失点する確率ではありません。");

		ImGui::TreePop();
	}

	ImGui::TreePop();
#endif
}