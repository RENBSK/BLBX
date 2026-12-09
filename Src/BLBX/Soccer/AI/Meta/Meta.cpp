#include "Meta.h"

#include "Soccer/AI/Core/BlackBoard.h"
#include "Soccer/AI/Keys/BlackBoardKeys.h"
#include "Soccer/Player/SoccerPlayer.h"
#include "Renderer/PrimitiveRenderer.h"

#include <cmath>
#include <algorithm>
#include <limits>

#ifdef USE_IMGUI
#include <imgui.h>
#endif

void Meta::Update(
	const BlackBoard& sharedBB,
	BlackBoard& allyTeamBB,
	BlackBoard& enemyTeamBB,
	std::vector<std::unique_ptr<SoccerPlayer>>& players,
	float elapsedTime)
{

	const int owmerTeam = sharedBB.Get<int>(BallKeys::OwnerTeam).value_or(-1);
	// 保持チームを攻撃側とする。
	// パス中は保持者がいなくなるため、パスを出したチームを使う。
	int attackTeam = sharedBB.Get<int>(BallKeys::OwnerTeam).value_or(-1);
	if (attackTeam < 0)
	{
		attackTeam = sharedBB.Get<int>(BallKeys::PassTeam).value_or(-1);
	}
	
	//0=味方、1=敵
	//攻撃チームが不明なら、両チームとも攻撃・守備をfalseにする。
	allyTeamBB.Set(TeamKeys::IsAttacking, attackTeam == 0);
	allyTeamBB.Set(TeamKeys::IsDefending, attackTeam == 1);

	enemyTeamBB.Set(TeamKeys::IsAttacking, attackTeam == 1);
	enemyTeamBB.Set(TeamKeys::IsDefending, attackTeam == 0);

	//両チームについて、それぞれのブラックボードに担当を登録する。
	for (int team = 0; team < 2; ++team)
	{
		BlackBoard& teamBB = team == 0 ? allyTeamBB : enemyTeamBB;
		// Coverの選考で除外できるよう、Pressを先に決める。
		AssignPress(team, teamBB, players, elapsedTime);
		AssignCover(team, teamBB, players);
		// 攻撃時のSupport・Wideを決める。
		AssignAttack(team, teamBB, players);
		//各選手に、マークする相手を割り当てる。
		AssignMarks(team, teamBB, players);
		//保持中でもパス中でもなければ、ボールを追う担当を決める。
		AssignChase(team, teamBB, players);
	}
}

void Meta::AssignPress(
	int teamNumber,
	BlackBoard& teamBB,
	std::vector < std::unique_ptr<SoccerPlayer>>& players,
	float elapsedTime)
{
	//保持者、またはパスの受け手を守備の基準にする。
	int referenceIndex = GetReference(teamBB, players);
	//基準となる相手がいなければ、この処理では担当を変更しない。
	if (referenceIndex < 0)
	{
		return;
	}
	const auto referencePos = players[referenceIndex]->GetPosition();
	//今の位置から最も近い味方を、次のPress担当候補にする。
	const auto bestIndex = FindNearest(players, teamNumber, referencePos);
	//参照で取得し、今回の変更を次のフレームにも残す。
	auto& state = m_pressStates[teamNumber];
	const int currentIndex = teamBB.Get<int>(PlayerKeys::PressPlayerIndex).value_or(-1);
	const bool isDefending = teamBB.Get<bool>(TeamKeys::IsDefending).value_or(false);
	//担当を決められなければ、最後に-1を登録する。
	int pressIndex = -1;

	if (!isDefending || bestIndex < 0)
	{
		//守備中でない。まはた候補がいない場合は選考状態も解除する。
		state = PressAssignmentState{};
	}
	else if (currentIndex < 0 || currentIndex == bestIndex)
	{
		//担当なしなら即座に決定する。
		//現在の担当が最も近い場合も、そのまま維持する。
		pressIndex = bestIndex;
		state = PressAssignmentState{};
	}
	else
	{
		//別の選手が近くても、確認中は現在の担当を維持する。
		pressIndex = currentIndex;
		//候補が変わった場合、確認時間を引き継がず計りなおす。
		if (state.candidateIndex != bestIndex)
		{
			state.candidateIndex = bestIndex;
			state.timer = 0.0f;
		}

		state.timer += elapsedTime;

		//同じ候補が一定時間続いたら場合にだけ交代する。
		//距離の小さな変化による、頻繁な担当変更を抑える。
		if (state.timer >= m_PressSwitchTimer)
		{
			pressIndex = bestIndex;
			state = PressAssignmentState{};
		}
	}
	//担当がいない場合は、対象の選手番号も解除する。
	teamBB.Set(PlayerKeys::PressPlayerIndex, pressIndex);
	teamBB.Set(PlayerKeys::PressTargetIndex, pressIndex >= 0 ? referenceIndex : -1);
}


void Meta::AssignCover(
	int teamNumber,
	BlackBoard& teamBB,
	std::vector < std::unique_ptr<SoccerPlayer>>& players)
{
	int referenceIndex = GetReference(teamBB, players);
	//基準となる相手がいなければ、この処理では担当を変更しない。
	if (referenceIndex < 0)
	{
		return;
	}
	//攻撃中など、守備担当が不要な場合は解除する。
	if (!teamBB.Get<bool>(TeamKeys::IsDefending).value_or(false))
	{
		teamBB.Set(PlayerKeys::DefenceCoverIndex, -1);
		return;
	}

	const int pressIndex = teamBB.Get<int>(PlayerKeys::PressPlayerIndex).value_or(-1);
	const int coverIndex = teamBB.Get<int>(PlayerKeys::DefenceCoverIndex).value_or(-1);

	//現在のCoverが自チームに所属し、Pressと重複していなければ維持する。
	//距離が変わるたびに、担当を選び直すことを避ける。
	const bool canKeepCover = coverIndex >= 0
		&& players[coverIndex]->GetTeamNumber() == teamNumber
		&& coverIndex != pressIndex;

	if (canKeepCover)
	{
		return;
	}

	//Press意外から、基準となる相手に最も近い味方を選ぶ。
	const auto referncePos = players[referenceIndex]->GetPosition();
	const int bestIndex = FindNearest(players, teamNumber, referncePos, pressIndex);
	teamBB.Set(PlayerKeys::DefenceCoverIndex, bestIndex);
}

void Meta::AssignAttack(
	int teamNumber,
	BlackBoard& teamBB,
	const std::vector<std::unique_ptr<SoccerPlayer>>& players)
{
	//攻撃中でなければ、前回の攻撃担当を解除する。
	if (!teamBB.Get<bool>(TeamKeys::IsAttacking).value_or(false))
	{
		teamBB.Set(PlayerKeys::AttackSupportPlayerIndex, -1);

		teamBB.Set(PlayerKeys::AttackWidePlayerIndex, -1);

		return;
	}

	//保持者、またはパスの受ける予定の選手を基準にする。
	const int referenceIndex = GetReference(teamBB, players);

	if (referenceIndex < 0)
	{
		return;
	}

	//基準選手以外の、有効な味方かを判定する。
	//SupportとWideの両方で、同じ条件を使う。
	const auto isCandidate = [&](int index)
		{
			return index >= 0 &&
				index < static_cast<int>(players.size()) &&
				players[index] &&
				players[index]->GetTeamNumber() == teamNumber &&
				index != referenceIndex;
		};

	int supportIndex = teamBB.Get<int>(PlayerKeys::AttackSupportPlayerIndex).value_or(-1);
	int wideIndex = teamBB.Get<int>(PlayerKeys::AttackWidePlayerIndex).value_or(-1);

	//現在のSupportが有効なら維持する。
	//保持者になるなど、候補から外れた場合だけ選び直す。
	if (!isCandidate(supportIndex))
	{
		const auto referencePos = players[referenceIndex]->GetPosition();

		supportIndex = FindNearest(players, teamNumber, referencePos, referenceIndex);
	}

	// Wideが無効、またはSupportと重複した場合だけ選び直す。
	if (!isCandidate(wideIndex) || wideIndex == supportIndex)
	{
		wideIndex = -1;
		//Support以外で、最初に見つかった候補をWideにする。
		for (int i = 0; i < static_cast<int>(players.size()); ++i)
		{
			if (i != supportIndex && isCandidate(i))
			{
				wideIndex = i;
				break;
			}
		}
	}

	// 候補がいない役割は-1のまま登録する。
	teamBB.Set(PlayerKeys::AttackSupportPlayerIndex, supportIndex);
	teamBB.Set(PlayerKeys::AttackWidePlayerIndex, wideIndex);
}

void Meta::AssignMarks(
	int teamNumber,
	const BlackBoard& teamBB,
	const std::vector<std::unique_ptr<SoccerPlayer>>& players)
{
	//選手一覧と同じ要素数に合わせる。
	//既存の値は残し、追加された要素だけ-1にする。
	//前回の担当は、後で担当変更コストの計算に使う。
	m_markTargets.resize(players.size(), -1);
	//このチームの選手一覧を、現在のPlayersから作り直す。
	auto& defenders = m_markPlayers[teamNumber];
	defenders.clear();

	std::vector<int> opponents;

	for (int i = 0; i < static_cast<int>(players.size()); ++i)
	{
		if (!players[i])
		{
			m_markTargets[i] = -1;
			continue;
		}

		const int team = players[i]->GetTeamNumber();

		if (team == teamNumber)
		{
			defenders.push_back(i);
		}
		else if (team == 1 - teamNumber)
		{
			//チーム番号が0・１なので、1から引くと相手チームになる。
			opponents.push_back(i);
		}
	}
	//相手の危険度は、自分たちが守るゴールを基準に評価する。
	const auto goalPos = teamBB.Get<DirectX::XMFLOAT3>(TeamKeys::DefendGoalPosition);
	//現在の組み合わせ計算は、同人数の1対1の割り当てを前提とする。
	//計算できない場合は、このチームのマーク対象外にする。
	if (!goalPos ||
		defenders.empty() ||
		defenders.size() != opponents.size())
	{
		for (int index : defenders)
		{
			m_markTargets[index] = -1;
		}

		return;
	}

	const int ownerIndex = teamBB.Get<int>(BallKeys::OwnerIndex).value_or(-1);

	const int count = static_cast<int>(defenders.size());

	//相手の危険度は、誰が担当するかに関係なく決まるために先に計算する。
	std::vector<float> threats(count);

	for (int j = 0; j < count; ++j)
	{
		const int opponentIndex = opponents[j];

		threats[j] = m_defenderEval.CalcMarkThreat(
			players[opponentIndex]->GetPosition(),
			*goalPos,
			opponentIndex == ownerIndex);
	}

	//行i=自チームの選手、行j=相手チームの選手。
	//costs[i][j]に、その組み合わせの担当コストを保存する。
	std::vector<std::vector<float>> costs(count, std::vector<float>(count));

	for (int i = 0; i < count; ++i)
	{
		const int defenderIndex = defenders[i];
		const auto defenderPos =
			players[defenderIndex]->GetPosition();

		for (int j = 0; j < count; ++j)
		{
			const int opponentIndex = opponents[j];

			float cost = m_defenderEval.CalcMarkCost(
				defenderPos,
				players[opponentIndex]->GetPosition(),
				*goalPos,
				threats[j]);

			const int currentTarget =m_markTargets[defenderIndex];
			//前回と違う相手へ変更する場合は、追加コストを加える。
			//少し有利なっただけでは、担当を入れ替えにくくする。
			if (currentTarget >= 0 &&
				currentTarget != opponentIndex)
			{
				cost += m_markSwitchCost;
			}

			costs[i][j] = cost;
		}
	}

	//全組み合わせを比較し、合計コストが最も小さい割り当てを選ぶ。
	const auto bestOrder = FindOrder(costs);

	for (int i = 0; i < count; ++i)
	{
		//bestOrderには、opponentsの何番目を担当するかが入っている。
		//実際の選手番号へ変換して保存する。
		m_markTargets[defenders[i]] =opponents[bestOrder[i]];
	}

}

void Meta::AssignChase(
	int teamNumber,
	BlackBoard& teamBB,
	const std::vector<std::unique_ptr<SoccerPlayer>>& players)
{
	//今回の状況で追跡不要となった場合に、前回お担当を残さない。
	teamBB.Set(PlayerKeys::FreeBallPlayerIndex, -1);

	const int ownerIndex =teamBB.Get<int>(BallKeys::OwnerIndex).value_or(-1);

	const int passTarget =
		teamBB.Get<int>(BallKeys::PassTarget).value_or(-1);
	//保持中、または受け手が決まっているパス中は追跡担当を付けない。
	if (ownerIndex >= 0 || passTarget >= 0)
	{
		return;
	}

	//チームＢＢにない場合は、親の共有BBからボールの位置を取得する。
	const auto ballPos =teamBB.Get<DirectX::XMFLOAT3>(BallKeys::Position);

	if (!ballPos)
	{
		return;
	}

	//このチームから、ボールに最も近い選手を1人選ぶ。
	const int bestIndex =FindNearest(players, teamNumber, *ballPos);
	// 候補がいなければ、FindNearestが返す-1を登録する。
	teamBB.Set(PlayerKeys::FreeBallPlayerIndex, bestIndex);

}

void Meta::Reset(int PlayerCount)
{
	//確認中だったPressの交代候補とタイマーを解除する。
	m_pressStates[0] = {};
	m_pressStates[1] = {};
	//全選手のマーク対象を-1に戻す。
	//assignは、既存の要素も含めて指定した値で埋めなおす。
	m_markTargets.assign(PlayerCount, -1);
	//チームごとの選手一覧は、次のAssignMarksで作り直す。
	m_markPlayers[0] = {};
	m_markPlayers[1] = {};
	//交代確認時間や変更コストなど、調整した設定値は維持する。
}

void Meta::DrawImGui(
	const BlackBoard& allyTeamBB,
	const BlackBoard& enemyTeamBB)
{
#ifdef USE_IMGUI
	if (!ImGui::CollapsingHeader(
		u8"チーム全体の判断（Meta）###Meta AI"))
	{
		return;
	}

	ImGui::PushID(u8"チーム全体の判断（Meta）###Meta AI");

	ImGui::SliderFloat(
		u8"プレス担当の交代確認時間（秒）###Switch confirmation (s)",
		&m_PressSwitchTimer,
		0.0f,
		5.0f,
		"%.2f");



	ImGui::TextDisabled(u8"-1は担当なし");

	for (int teamNumber = 0; teamNumber < 2; ++teamNumber)
	{
		const char* teamLabel =
			teamNumber == 0 ? "Team 0" : "Team 1";

		if (!ImGui::TreeNode(
			teamLabel))
		{
			continue;
		}

		const BlackBoard& teamBB =
			teamNumber == 0 ? allyTeamBB : enemyTeamBB;

		const int ownerIndex =
			teamBB.Get<int>(BallKeys::OwnerIndex).value_or(-1);

		const int supportIndex =
			teamBB.Get<int>(PlayerKeys::AttackSupportPlayerIndex).value_or(-1);

		const int wideIndex =
			teamBB.Get<int>(PlayerKeys::AttackWidePlayerIndex).value_or(-1);

		ImGui::Text(u8"ボール保持者：%d", ownerIndex);
		ImGui::Text(u8"パスを受ける支援担当：%d", supportIndex);
		ImGui::Text(u8"横幅を取る担当：%d", wideIndex);
		ImGui::Separator();

		const PressAssignmentState& state =
			m_pressStates[teamNumber];

		const bool isAttacking =
			teamBB.Get<bool>(TeamKeys::IsAttacking).value_or(false);

		const bool isDefending =
			teamBB.Get<bool>(TeamKeys::IsDefending).value_or(false);

		const int pressIndex =
			teamBB.Get<int>(PlayerKeys::PressPlayerIndex).value_or(-1);

		const int targetIndex =
			teamBB.Get<int>(PlayerKeys::PressTargetIndex).value_or(-1);

		const bool hasAssignment =
			pressIndex >= 0 && targetIndex >= 0;

		const bool isChecking =
			isDefending &&
			hasAssignment &&
			state.candidateIndex >= 0;

		// チームの状態
		const char* teamState = u8"攻守未確定";

		if (isDefending)
		{
			teamState = u8"守備中";
		}
		else if (isAttacking)
		{
			teamState = u8"攻撃中";
		}

		// 現在の判断状態
		const char* decision = u8"現在の担当を維持";

		if (!isDefending)
		{
			decision = u8"守備中ではないため、プレス担当なし";
		}
		else if (!hasAssignment)
		{
			decision = u8"プレス担当が未決定";
		}
		else if (isChecking)
		{
			decision = u8"担当を交代するか確認中";
		}

		ImGui::Text(u8"チームの状態：%s", teamState);
		ImGui::Text(u8"プレス担当：%d", pressIndex);
		ImGui::Text(u8"プレス対象：%d", targetIndex);

		ImGui::Text(u8"次の担当候補：%d",isChecking ? state.candidateIndex : -1);

		ImGui::Text(
			u8"交代の確認時間：%.2f / %.2f 秒",
			isChecking ? state.timer : 0.0f,
			m_PressSwitchTimer);

		// 候補の確認時間をバーで表示
		float progress = 0.0f;

		if (isChecking)
		{
			progress = m_PressSwitchTimer > 0.0f? std::clamp(state.timer / m_PressSwitchTimer, 0.0f, 1.0f): 1.0f;
		}

		ImGui::ProgressBar(progress, ImVec2(-1.0f, 0.0f));
		ImGui::Text(u8"現在の判断：%s", decision);

		ImGui::TreePop();
	}

	if (ImGui::TreeNode(u8"誰が誰をマークするか###Mark assignments"))
	{
		for (int team = 0; team < 2; ++team)
		{
			ImGui::Text("Team %d", team);

			for (int playerIndex : m_markPlayers[team])
			{
				const int targetIndex = m_markTargets[playerIndex];

				ImGui::Text(
					u8"選手 %d → 相手選手 %d",
					playerIndex,
					targetIndex);
			}

			ImGui::Separator();
		}

		ImGui::TreePop();
	}

	ImGui::PopID();
#endif
}

void Meta::DrawDebug(
	PrimitiveRenderer& renderer,
	const std::vector<std::unique_ptr<SoccerPlayer>>& players,
	const BlackBoard& allyTeamBB,
	const BlackBoard& enemyTeamBB) const
{
	// ２頂点を追加すると、１本の線になる
	auto DrawLine = [&renderer](
		const DirectX::XMFLOAT3& from,
		const DirectX::XMFLOAT3& to,
		const DirectX::XMFLOAT4& color)
		{
			renderer.AddVertex(from, color);
			renderer.AddVertex(to, color);
		};

	// 選手の位置を中心に、水平な円を描く
	auto DrawCircle = [&DrawLine](
		const DirectX::XMFLOAT3& center,
		const DirectX::XMFLOAT4& color)
		{
			constexpr int segments = 24;
			constexpr float radius = 0.25f;

			for (int s = 0; s < segments; ++s)
			{
				const float angle1 =
					DirectX::XM_2PI * s / segments;

				const float angle2 =
					DirectX::XM_2PI * (s + 1) / segments;

				DrawLine(
					{
						center.x + std::cos(angle1) * radius,
						center.y + 0.03f,
						center.z + std::sin(angle1) * radius
					},
				{
					center.x + std::cos(angle2) * radius,
					center.y + 0.03f,
					center.z + std::sin(angle2) * radius
				},
					color);
			}
		};

	const int playerCount = static_cast<int>(players.size());

	for (int team = 0; team < 2; ++team)
	{
		const BlackBoard& teamBB =
			team == 0 ? allyTeamBB : enemyTeamBB;

		const bool attacking =
			teamBB.Get<bool>(TeamKeys::IsAttacking).value_or(false);

		const bool defending =
			teamBB.Get<bool>(TeamKeys::IsDefending).value_or(false);

		const int owner =
			teamBB.Get<int>(BallKeys::OwnerIndex).value_or(-1);

		const int support =
			teamBB.Get<int>(
				PlayerKeys::AttackSupportPlayerIndex).value_or(-1);

		const int wide =
			teamBB.Get<int>(
				PlayerKeys::AttackWidePlayerIndex).value_or(-1);

		const int press =
			teamBB.Get<int>(
				PlayerKeys::PressPlayerIndex).value_or(-1);

		const int cover =
			teamBB.Get<int>(
				PlayerKeys::DefenceCoverIndex).value_or(-1);

		for (int i = 0; i < playerCount; ++i)
		{
			if (!players[i] ||
				players[i]->GetTeamNumber() != team)
			{
				continue;
			}

			// 個別の役割が付いていない選手は灰色
			DirectX::XMFLOAT4 color{ 0.7f, 0.7f, 0.7f, 1.0f };

			if (attacking)
			{
				if (i == owner)
				{
					color = { 1.0f, 0.9f, 0.1f, 1.0f };
				}
				else if (i == support)
				{
					color = { 0.2f, 1.0f, 0.3f, 1.0f };
				}
				else if (i == wide)
				{
					color = { 0.2f, 0.5f, 1.0f, 1.0f };
				}
			}
			else if (defending)
			{
				if (i == press)
				{
					color = { 1.0f, 0.2f, 0.2f, 1.0f };
				}
				else if (i == cover)
				{
					color = { 0.1f, 1.0f, 1.0f, 1.0f };
				}
			}

			auto position = players[i]->GetPosition();
			DrawCircle(position, color);

			// 守備中のマーク関係を表示する
			if (!defending ||
				i >= static_cast<int>(m_markTargets.size()))
			{
				continue;
			}

			const int targetIndex = m_markTargets[i];

			if (targetIndex < 0 ||
				targetIndex >= playerCount ||
				!players[targetIndex] ||
				players[targetIndex]->GetTeamNumber() == team)
			{
				continue;
			}

			auto targetPos = players[targetIndex]->GetPosition();

			position.y += 0.08f;
			targetPos.y += 0.08f;

			DrawLine(
				position,
				targetPos,
				{ 1.0f, 1.0f, 1.0f, 1.0f });
		}
	}
}

int Meta::GetReference(
	const BlackBoard& blackboard, 
	const std::vector<std::unique_ptr<SoccerPlayer>>& players) const
{
	//まずは保持者を取得
	int index = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);

	//保持者がいなければ、パスの受け手を使う
	if (index < 0)
	{
		index = blackboard.Get<int>(BallKeys::PassTarget).value_or(-1);
	}

	//有効な選手か確認
	if (index < 0 || index >= static_cast<int>(players.size()) || !players[index])
	{
		return -1;
	}

	return index;
}

int Meta::FindNearest(
	const std::vector<std::unique_ptr<SoccerPlayer>>& players, 
	int TeamNumber, 
	const DirectX::XMFLOAT3& targetPosition, 
	int excludeIndex, 
	int secondExcludeIndex) const
{
	int bestIndex = -1;

	float nearestDistanceSq = std::numeric_limits<float>::infinity();

	for (int i = 0; i < static_cast<int>(players.size()); ++i)
	{
		SoccerPlayer* player = players[i].get();

		//選手なし、別チーム、除外対象なら飛ばす
		if (!player || player->GetTeamNumber() != TeamNumber || i == excludeIndex || i == secondExcludeIndex)
		{
			continue;
		}

		const auto position = player->GetPosition();

		const float dx = targetPosition.x - position.x;
		const float dz = targetPosition.z - position.z;

		const float distanceSq = dx * dx + dz * dz;

		if (distanceSq < nearestDistanceSq)
		{
			nearestDistanceSq = distanceSq;
			bestIndex = i;
		}
	}
		return bestIndex;
}

std::vector<int> Meta::FindOrder(const std::vector<std::vector<float>>& costs) const
{
	const int count = static_cast<int>(costs.size());

	if (count == 0)
	{
		return{};
	}

	//最初の組み合わせを0・1・２の順にする
	std::vector<int> order(count);

	for (int i = 0; i < count; ++i)
	{
		order[i] = i;
	}

	std::vector<int> bestOrder = order;

	float bestCost = std::numeric_limits<float>::infinity();

	do
	{
		float totalCost = 0.0f;

		for (int i = 0; i < count; ++i)
		{
			totalCost += costs[i][order[i]];
		}

		if (totalCost < bestCost)
		{
			bestCost = totalCost;
			bestOrder = order;
		}
	} while (std::next_permutation(order.begin(), order.end()));
	//全パターン分作ってくれてる

	return bestOrder;
}


