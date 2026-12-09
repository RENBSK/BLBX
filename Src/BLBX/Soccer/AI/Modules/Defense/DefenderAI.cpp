#include "DefenderAI.h"

#include <algorithm>
#include <cmath>

void DefenderAI::Initialize()
{
	//マーク位置と移動に使用する初期設定
	m_params.MarkDistance = 1.0f;
	m_params.PressDistance = 0.5f;
	m_params.PressAngle = 120.0f;
	m_params.MoveSpeed = 4.5;
	m_params.TargetUpdateInterval = 0.1f;
}

void DefenderAI::SubmitRequests(
	const AIContext& context,
	AIMoveResolver& resolver, 
	float elapsedTime)
{
	int TeamNumber = context.TeamNumber;
	const auto& blackboard = context.blackboard;
	auto& players = context.players;
	const auto& markTargets = context.markTargets;

	//チーム番号を配列の添字として使用できるか確認する。
	if (TeamNumber < 0 || TeamNumber >= 2)
	{
		return;
	}
	//今回評価しなかった場合、前回の結果は表示しない。
	EvaluationDebug& debug = m_evaluationDebug[TeamNumber];
	debug = EvaluationDebug{};

	const int playerCount = static_cast<int>(players.size());
	//通常は保持者を、守備の機銃となる相手にする。
	int referenceIndex = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);
	//パス中は、受け手を基準にして守備を継続する、
	if (referenceIndex < 0)
	{
		referenceIndex = blackboard.Get<int>(BallKeys::PassTarget).value_or(-1);
	}

	const int OwnerTeam = blackboard.Get<int>(BallKeys::OwnerTeam).value_or(-1);
	//パスの受け手が有効な場合でもtureになる。
	const bool hasOwner = referenceIndex >= 0 && referenceIndex < playerCount && players[referenceIndex] != nullptr;

	//守備する状況が終わったら、このチームの状態を解除
	if (!hasOwner || TeamNumber == OwnerTeam)
	{
		for (int i = 0; i < static_cast<int>(players.size()); ++i)
		{
			if (players[i] &&
				players[i]->GetTeamNumber() == TeamNumber)
			{
				m_states.erase(i);
			}
		}

		return;
	}
	const auto GoalPos = blackboard.Get<DirectX::XMFLOAT3>(TeamKeys::DefendGoalPosition);

	if (!GoalPos)
	{
		return;
	}

	//このチームの守備選手全員を調べる
	for (int playerIndex = 0; playerIndex < playerCount; ++playerIndex)
	{
		if (!players[playerIndex] || players[playerIndex]->GetTeamNumber() != TeamNumber)
		{
			continue;
		}

		if (playerIndex >= static_cast<int>(markTargets.size()))
		{
			m_states.erase(playerIndex);
			continue;
		}

		const int targetIndex = markTargets[playerIndex];

		// Metaから、有効な相手選手が割り当てられているか確認する。
		if (targetIndex < 0 ||
			targetIndex >= playerCount ||
			!players[targetIndex] ||
			players[targetIndex]->GetTeamNumber() == TeamNumber)
		{
			m_states.erase(playerIndex);
			continue;
		}
		//保持者、またはパスの受け手を担当しているか。
		//パス中も、守備の機銃んとなる相手には保持者用の処理を適応する。
		const bool targetHasBall = targetIndex == referenceIndex;
		//選手ごとの状態を参照で取得する。
		//未登録の選手なら、初期増対の要素で作られる。
		DefenderState& state = m_states[playerIndex];
		// 相手や保持判定が変わった場合、以前の目標を使い続けない。
		if (state.targetIndex != targetIndex || state.targetHasBall != targetHasBall)
		{
			state = DefenderState{};
		}

		state.timer += elapsedTime;
		//初回、担当変更時、または更新間隔が経過したときに再計算する。
		//それ以外のフレームは、保存済みの目標位置を使う。
		if (!state.hasTarget ||state.timer >= m_params.TargetUpdateInterval)
		{
			// 自分がマークする相手の位置
			const auto targetPos =players[targetIndex]->GetPosition();

			// マーク相手から、自分たちのゴールへの方向
			float dx = GoalPos->x - targetPos.x;
			float dz = GoalPos->z - targetPos.z;

			const float goalLength = std::sqrt(dx * dx + dz * dz);

			if (goalLength <= 0.00001f)
			{
				m_states.erase(playerIndex);
				continue;
			}

			dx /= goalLength;
			dz /= goalLength;

			// 全員共通の基本間合い
			float markDistance = m_params.MarkDistance;

			//守備の基準となる相手を担当している場合だけ、相手の向きに応じて、より近い間合いへ変更する。
			if (targetHasBall)
			{
				auto forward = players[targetIndex]->GetForward();

				const float forwardLength = std::sqrt(forward.x * forward.x + forward.z * forward.z);

				if (forwardLength > 0.00001f)
				{
					forward.x /= forwardLength;
					forward.z /= forwardLength;
					// 相手の向きと、自分たちのゴールへの方向の一致度。
					// 1ならゴール向き、-1ならゴールと反対向き。
					const float dot = std::clamp(
						forward.x * dx +
						forward.z * dz,
						-1.0f,
						1.0f);
					//角度をcosの値に変換し、内積を直接比較できるようにする。
					const float threshold = std::cos(DirectX::XMConvertToRadians(m_params.PressAngle));
					//向きの差が設定角度より大きければ、間合いを詰める。
					//初期値120度なら、相手がゴールに背を向けた状況で寄せる。
					if (dot < threshold)
					{
						markDistance = m_params.PressDistance;
					}
				}
			}
			// マーク相手から、守るゴール側へ間合い分だけ離す。
			// 自分の高さは維持し、XZ平面上の目標位置を作る。
			state.targetPosition =
			{
				targetPos.x + dx * markDistance,
				players[playerIndex]->GetPosition().y,
				targetPos.z + dz * markDistance
			};
			//次のフレームで、担当や保持判定の変化を検出するために保存する。
			state.targetIndex = targetIndex;
			state.targetHasBall = targetHasBall;
			//更新からの経過時間を戻し、計算済みの状態にする。
			state.timer = 0.0f;
			state.hasTarget = true;
		}

		float moveSpeed = m_params.MoveSpeed;
		Evaluation evaluation{};
		// 基準となる相手の担当には、共通の状況評価を適用する。
		// それ以外の相手へのマークは、基準速度のまま移動する。
		if (targetHasBall)
		{
			evaluation = m_defenceEval.Calculation(
				blackboard,
				players,
				playerIndex,
				elapsedTime);

			//緊急度0～1に対して、基準速度の60～100％を要求する。
			moveSpeed =m_params.MoveSpeed * (0.6f + 0.4f * evaluation.urgency);

			evaluation.Movespeed = moveSpeed;
			//表示用に保存する評価は、基準となる相手の担当分。
			debug.active = true;
			debug.playerIndex = playerIndex;
			debug.evaluation = evaluation;
		}
		//マーク移動を、基本の位置取りとして提出する。
		AIMoveRequest request{};
		request.active = true;

		request.type = AIMoveRequestType::Base;
		request.reason = AIMoveReason::Mark;
		request.mode = AIMoveMode::Arrive;

		request.priority = 30;
		request.utility = evaluation.utility;
		request.urgency = evaluation.urgency;

		request.targetPosition = state.targetPosition;
		request.moveSpeed = moveSpeed;
		// 保持者などの基準相手には細かく追従する。
		// それ以外は停止範囲を広げ、小さな位置変化で動き続けるのを抑える。
		request.stopDistance = targetHasBall ? 0.1f : 0.5f;

		resolver.Submit(playerIndex, request);
	}
}

void DefenderAI::Reset()
{
	// 選手ごとに保存した目標・担当情報・更新タイマーを解除する。
	m_states.clear();
	// 前の試合の評価結果を表示しない。
	m_evaluationDebug[0] = {};
	m_evaluationDebug[1] = {};
	// m_paramsと、評価側の調整値は維持する。
}

void DefenderAI::DrawImGui()
{
#ifdef USE_IMGUI
	ImGui::SliderFloat(u8"通常のマーク間合い###Mark distance",&m_params.MarkDistance,0.1f, 3.0f, "%.2f");

	ImGui::SliderFloat(u8"寄せるときの間合い###Press distance",&m_params.PressDistance,0.05f, 2.0f, "%.2f");

	ImGui::SliderFloat(u8"寄せ始める向きの差（度）###Press angle (deg)",&m_params.PressAngle,0.0f, 180.0f, "%.0f");

	ImGui::SliderFloat(u8"基準の要求速度###Move speed",&m_params.MoveSpeed,0.0f, 6.0f, "%.2f");

	ImGui::SliderFloat(u8"目標位置の更新間隔（秒）###Target update (s)",&m_params.TargetUpdateInterval,0.0f, 0.5f, "%.2f");


		ImGui::Separator();


		m_defenceEval.DrawImGui();

		if (ImGui::TreeNode(u8"判断に使った評価###Evaluation"))
		{
			// ラベルと棒グラフを横に並べる
			auto DrawScore = [](const char* label, float value)
				{
					ImGui::TableNextRow();

					ImGui::TableSetColumnIndex(0);
					ImGui::TextUnformatted(label);

					ImGui::TableSetColumnIndex(1);

					char text[32];
					std::snprintf(text, sizeof(text), "%.2f", value);

					ImGui::ProgressBar(
						std::clamp(value, 0.0f, 1.0f),
						ImVec2(-1.0f, 0.0f),
						text);
				};

			for (int team = 0; team < 2; ++team)
			{
				ImGui::PushID(team);

				const EvaluationDebug& debug = m_evaluationDebug[team];

				ImGui::Text("Team %d", team);

				if (!debug.active)
				{
					ImGui::TextDisabled(u8"保持者担当の評価はありません");
					ImGui::PopID();
					continue;
				}

				const Evaluation& e = debug.evaluation;

				ImGui::Text(u8"評価した守備選手：%d", debug.playerIndex);
				ImGui::Text(u8"保持者までの距離：%.2f", e.distance);
				ImGui::Text(u8"保持者からゴールまでの距離：%.2f", e.goalDistance);

				ImGui::TextColored(
					e.insideDangerArea
					? ImVec4(1.0f, 0.4f, 0.2f, 1.0f)
					: ImVec4(0.6f, 0.6f, 0.6f, 1.0f),
					"Danger area: %s",
					e.insideDangerArea ? "INSIDE" : "OUTSIDE");

				if (ImGui::BeginTable(
					"Scores",
					2,
					ImGuiTableFlags_BordersInnerV |
					ImGuiTableFlags_RowBg |
					ImGuiTableFlags_SizingStretchProp))
				{
					ImGui::TableSetupColumn(
						"Name",
						ImGuiTableColumnFlags_WidthFixed,
						150.0f);

					ImGui::TableSetupColumn("Value");

					DrawScore(u8"保持者への近さ", e.nearScore);
					DrawScore(u8"行動の有用度", e.utility);
					DrawScore(u8"行動の緊急度", e.urgency);

					ImGui::EndTable();
				}

				// テーブルの外で、危険度の内訳を表示する
				m_defenceEval.DrawDangerImGui(e);

				ImGui::Text(u8"要求した移動速度：%.2f", e.Movespeed);
				ImGui::Spacing();

				ImGui::PopID();
			}

			ImGui::TreePop();
		}

#endif
}
