#include "CoverAI.h"

void CoverAI::Initialize()
{
	// 通常のカバー位置を、守るゴールから離す距離
	m_MarkDistance = 0.5f;
	// 要求速度を計算する際の基準速度
	m_MoveSpeed = 2.5f;
	// 初期状態では、前へ出る対応を行わない。
	for (int i = 0; i < 2; ++i)
	{
		m_isSteppingIn[i] = false;
	}
}

void CoverAI::SubmitRequests(
const AIContext& context,
	AIMoveResolver& resolver, 
	float elapsedTime)
{
	int TeamNumber = context.TeamNumber;
	const auto& blackboard = context.blackboard;
	auto& players = context.players;
	const auto& markTargets = context.markTargets;
	// チーム番号を、配列の添字として使用できるか確認する。
	if (TeamNumber < 0 || TeamNumber >= 2)
	{
		return;
	}
	// 今回の更新で要求を出せなければ、前回の評価を表示しない。
	EvaluationDebug& debug = m_evaluationDebug[TeamNumber];
	debug = EvaluationDebug{};

	// 通常は相手の保持者を基準にする。
	int SupportIndex = blackboard.Get<int>(PlayerKeys::DefenceCoverIndex).value_or(-1);
	// パス中は受け手を基準にして、守備の配置を継続する。
	if (SupportIndex < 0)	
	{
		return;
	}

	DirectX::XMFLOAT3 GoalPosition =
		blackboard.Get<DirectX::XMFLOAT3>(TeamKeys::DefendGoalPosition).value_or(DirectX::XMFLOAT3{});
	//通常は相手の保持者を基準にする。
	int referenceIndex = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);
	//パス中は受け手を基準にして、守備の配置を継続する。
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
	// 守るゴールから、基準選手へ向かう方向
	DirectX::XMFLOAT3 GoalToPlayerVec =
	{
		referencePos.x - GoalPosition.x,
		0.0,
		referencePos.z - GoalPosition.z
	};

	DirectX::XMVECTOR targetVec = DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&GoalToPlayerVec));

	DirectX::XMFLOAT3 offset;

	DirectX::XMStoreFloat3(&offset, DirectX::XMVectorScale(targetVec, m_MarkDistance));
	// 通常のカバー目標。
	// ゴールから基準選手側へ、指定距離だけ離れた位置にする。
	DirectX::XMFLOAT3 target =
	{
		GoalPosition.x + offset.x,
		0.0f,
		GoalPosition.z + offset.z
	};
	// 距離やゴール前の危険度など、共通の状況評価を取得する。
	Evaluation evaluation = m_defenceEval.Calculation(
		blackboard,
		players,
		SupportIndex,
		elapsedTime);

	const int markIndex = blackboard.Get<int>(PlayerKeys::PressPlayerIndex).value_or(-1);
	// Press担当がいなければ、進路を守れていない状態として扱う。
	float markCoverage = 0.0f;

	if (markIndex >= 0 && players[markIndex])
	{
		// 基準選手からゴールへの進路を、
		// Press担当がどの程度塞いでいるか位置関係から評価する。
		markCoverage = m_defenceEval.CalculationCover(referencePos,players[markIndex]->GetPosition(),GoalPosition);
	}

	// 守れている度合いを反転させ、守備を補う必要度にする。
	const float repositionNeed = 1.0f - markCoverage;
	// 危険で、かつPress担当が守れていないほど緊急度を高くする。
	evaluation.urgency = evaluation.danger * repositionNeed;
	// 緊急度0～1に対して、基準速度の70～100％を要求する
	evaluation.Movespeed = m_MoveSpeed * (0.7f + 0.3f * evaluation.urgency);
	// 参照で取得し、対応状態を次フレームにも残す。
	bool& isSteppingIn = m_isSteppingIn[TeamNumber];
	// 出る条件と戻る条件を分け、境界付近での切り替えを抑える。
	// 0.3より大きく0.6未満の間は、現在の状態を維持する。
	if (!isSteppingIn)
	{
		// 通常時：Press担当が守れなくなったら前へ出る。
		if (markCoverage <= 0.3f)
		{
			isSteppingIn = true;
		}
	}
	else
	{
		// 対応中：Press担当が十分に守れる配置へ戻ったら解除する。
		if (markCoverage >= 0.6f)
		{
			isSteppingIn = false;
		}
	}

	if (isSteppingIn)
	{
		// 基準選手から、守るゴールへ向かう方向
		DirectX::XMFLOAT3 targetDirection =
		{
			GoalPosition.x - referencePos.x,
			0.0f,
			GoalPosition.z - referencePos.z
		};

		const DirectX::XMVECTOR targetVec = DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&targetDirection));
		DirectX::XMFLOAT3 markOffset;
		DirectX::XMStoreFloat3(&markOffset, DirectX::XMVectorScale(targetVec, 1.0f));

		// 通常のゴール前の目標を、
	   // 基準選手よりゴール側へ1.0離れた位置に変更する。
		target =
		{
			referencePos.x + markOffset.x,
			players[SupportIndex]->GetPosition().y,
			referencePos.z + markOffset.z
		};
	}

	// 今回の判断材料を、ImGuiで確認できるように保存する。
	{
		debug.active = true;
		debug.playerIndex = SupportIndex;
		debug.coverScore = markCoverage;
		debug.repositionNeed = repositionNeed;
		debug.evaluation = evaluation;
	}


	std::vector<DirectX::XMFLOAT3> positions;

	int OwnerIndex = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);

	if (OwnerIndex < 0)
	{
		return;
	}

	m_moveCandidates.MakeMoveCandidates(players[SupportIndex]->GetPosition(), context.pitchBounds, m_cellSize, m_searchRange, positions);
	float bestUtility = 0.0f;
	DirectX::XMFLOAT3 bestCoverPos{};
		for (const auto& position : positions)
		{
			const float coverage = m_defenceEval.CalculationCover(referencePos, position, GoalPosition);

			DirectX::XMFLOAT3 playerPos = players[SupportIndex]->GetPosition();

			//係数
			float	moveCostRate = 0.1f;

			const float dx = position.x - playerPos.x;
			const float dz = position.z - playerPos.z;

			//移動距離
			float distance = std::sqrt(dx * dx + dz * dz);
			//移動負担
			float moveCost = distance * moveCostRate;

			//現在値での進路評価
			float currentCoverage = m_defenceEval.CalculationCover(players[OwnerIndex]->GetPosition(), playerPos, GoalPosition);
			//候補位置でも進路評価
			float candidateCoverage = m_defenceEval.CalculationCover(players[OwnerIndex]->GetPosition(), position, GoalPosition);

			//候補位置へ移動するとどれだけ改善するか
			float coverageGain = candidateCoverage - currentCoverage;
			float utility = coverageGain - moveCost;

			debug.candidates.push_back({ position, coverage,moveCost,utility });

			if (utility > bestUtility)
			{
				bestUtility = utility;
				bestCoverPos = position;
			}
		}


	AIMoveRequest request;
	request.active = true;
	// 通常はSoftとして、基本のマーク位置を補正する。
	// 前へ出る対応中はActionとして提出する。
	request.type = isSteppingIn ? AIMoveRequestType::Action : AIMoveRequestType::Soft;

	request.reason = AIMoveReason::Cover;
	request.mode = AIMoveMode::Arrive;
	// Softとして合成する際の、カバー目標の影響度
	request.weight = m_coverWeight;

	if (request.type == AIMoveRequestType::Soft)
	{
		if (bestUtility <= 0.0f)
		{
			return;
		}

		request.targetPosition = bestCoverPos;
		request.utility = bestUtility;
	}

	request.priority = 45;
	request.utility = evaluation.utility;
	request.urgency = evaluation.urgency;

	request.targetPosition = target;

	request.moveSpeed = evaluation.Movespeed;

	request.stopDistance = 0.2f;

	resolver.Submit(SupportIndex, request);
}

void CoverAI::Reset()
{
	// 前の試合の評価結果を、画面に残さない。
	m_evaluationDebug[0] = {};
	m_evaluationDebug[1] = {};
	// 前へ出る対応を解除して、通常状態へ戻す。
	for (int i = 0; i < 2; ++i)
	{
		m_isSteppingIn[i] = false;
	}
	// 距離・速度・重みと、評価側の調整値は維持する。
}

void CoverAI::DrawImGui()
{
#ifdef USE_IMGUI

		ImGui::DragFloat(u8"ゴールからの待機距離###Mark distance", &m_MarkDistance, 0.1f, 0.1f,10.0f, "%.2f");
		ImGui::SliderFloat(u8"基準の要求速度###Move speed", &m_MoveSpeed, 0.0f, 10.0f, "%.2f");
		ImGui::SliderFloat(u8"カバー位置へ寄せる重み###Cover weight", &m_coverWeight, 0.0f, 5.0f, "%.2f");

		m_defenceEval.DrawImGui();

		if (ImGui::TreeNode(u8"カバー判断の内訳###Cover evaluation"))
		{
			ImGui::SliderFloat(u8"マス一辺の目安###cell Size", &m_cellSize, 0.1f, 2.5f);
			ImGui::SliderFloat(u8"探索する範囲###search SIze", &m_searchRange, 0.1f, 15.0f);

			for (int team = 0; team < 2; ++team)
			{
				ImGui::PushID(team);

				const EvaluationDebug& debug = m_evaluationDebug[team];

				ImGui::Text("Team %d", team);

				if (!debug.active)
				{
					ImGui::TextDisabled(u8"カバー要求はありません");
					ImGui::PopID();
					continue;
				}

				const Evaluation& e = debug.evaluation;

				ImGui::Text(u8"カバー担当の選手：%d", debug.playerIndex);

				ImGui::Text(u8"プレス担当が進路を守れている度合い：%.3f", debug.coverScore);
				ImGui::ProgressBar(debug.coverScore, ImVec2(-1.0f, 0.0f));

				ImGui::Text(u8"守備を補う必要度：%.3f", debug.repositionNeed);

				ImGui::Text(u8"ゴール前の危険度：%.3f", e.danger);
				ImGui::Text(u8"カバーの緊急度：%.3f", e.urgency);
				ImGui::Text(u8"要求した移動速度：%.3f", e.Movespeed);

				if (ImGui::BeginTable("CoverCandidateScores", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV))
				{
					ImGui::TableSetupColumn(u8"候補地 X / Z");
					ImGui::TableSetupColumn(u8"進路評価");
					ImGui::TableSetupColumn(u8"移動負担");
					ImGui::TableSetupColumn(u8"総合点");
					ImGui::TableHeadersRow();

					for (const auto& candidate : debug.candidates)
					{
						ImGui::TableNextRow();

						ImGui::TableNextColumn();
						ImGui::Text("%.2f / %.2f", candidate.position.x, candidate.position.z);

						ImGui::TableNextColumn();
						ImGui::Text("%.2f", candidate.coverage);

						ImGui::TableNextColumn();
						ImGui::Text("%.2f", candidate.moveCost);

						ImGui::TableNextColumn();
						ImGui::Text("%+.2f", candidate.utility);
					}

					ImGui::EndTable();
				}

				ImGui::Separator();
				ImGui::PopID();
			}

			ImGui::TreePop();
		}
#endif
}
