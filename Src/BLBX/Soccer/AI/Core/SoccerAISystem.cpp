#include "SoccerAISystem.h"

#include "Soccer/Ball/SoccerBall.h"
#include "Soccer/Player/SoccerPlayer.h"

#include "Soccer/AI/Modules/Defense/DefenderAI.h"
#include "Soccer/AI/Modules/Defense/CoverAI.h"
#include "Soccer/AI/Modules/Attack/AttackSupportAI.h"
#include "Soccer/AI/Modules/Attack/AttackWideAI.h"
#include "Soccer/AI/Modules/FreeBall/FreeBallAI.h"
#include "Soccer/AI/Modules/Attack/BallOwner/Dribble/DribbleAI.h"
#include "Graphics/Camera/Camera.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#ifdef USE_IMGUI
#include <imgui.h>
#endif

void SoccerAISystem::Initialize(int playerCount)
{
	//前のModulesを消す
	m_modules.clear();
	//前回のチーム情報を初期化
	m_allyTeamBB = BlackBoard{};
	m_enemyTeamBB = BlackBoard{};
	//それぞれのゴール位置
	const DirectX::XMFLOAT3 team0Goal{ 0.0f, 0.0f, 10.45f };
	const DirectX::XMFLOAT3 team1Goal{ 0.0f, 0.0f, -10.7f };
	// チーム0
	m_allyTeamBB.Set(TeamKeys::GoalPosition, team0Goal);
	m_allyTeamBB.Set(TeamKeys::DefendGoalPosition, team1Goal);
	// チーム1
	m_enemyTeamBB.Set(TeamKeys::GoalPosition, team1Goal);
	m_enemyTeamBB.Set(TeamKeys::DefendGoalPosition, team0Goal);
	//選手ごとの要求・行動状態を用意
	m_moveResolver.Initialize(playerCount);
	//Module1に登録
	m_modules.emplace_back(std::make_unique<DefenderAI>());
	m_modules.emplace_back(std::make_unique<CoverAI>());
	m_modules.emplace_back(std::make_unique<AttackAupportAI>());
	m_modules.emplace_back(std::make_unique<AttackWideAI>());
	m_modules.emplace_back(std::make_unique<FreeBallAI>());
	m_modules.emplace_back(std::make_unique<DribbleAI>());
	//登録したModulesの初期化
	for (auto& module : m_modules)
	{
		if (!module)
		{
			continue;
		}
		module->Initialize();
	}
}

void SoccerAISystem::Reset(int playerCount)
{
	//前回のチーム情報を初期化
	m_allyTeamBB = BlackBoard{};
	m_enemyTeamBB = BlackBoard{};
	//それぞれのゴール位置
	const DirectX::XMFLOAT3 team0Goal{ 0.0f, 0.0f, 10.45f };
	const DirectX::XMFLOAT3 team1Goal{ 0.0f, 0.0f, -10.7f };
	// チーム0
	m_allyTeamBB.Set(TeamKeys::GoalPosition, team0Goal);
	m_allyTeamBB.Set(TeamKeys::DefendGoalPosition, team1Goal);
	// チーム1
	m_enemyTeamBB.Set(TeamKeys::GoalPosition, team1Goal);
	m_enemyTeamBB.Set(TeamKeys::DefendGoalPosition, team0Goal);
	//選手ごとの要求・行動状態を用意
	m_moveResolver.Initialize(playerCount);
	//渡されていた役割をリセット
	m_MetaAI.Reset(playerCount);
	//登録したModulesの初期化
	for (auto& module : m_modules)
	{
		if (!module)
		{
			continue;
		}
		module->Reset();
	}
}

bool SoccerAISystem::IsBallOwnerMove(int playerIndex) const
{
	const auto& infos = m_moveResolver.GetDebugInfos();

	if (playerIndex < 0 || playerIndex >= static_cast<int>(infos.size()))
	{
		return false;
	}

	const auto& move = infos[playerIndex];
	return move.hasFinalMove && move.finalReason == AIMoveReason::BallOwner;
}

void SoccerAISystem::Update(
	std::vector<std::unique_ptr<SoccerPlayer>>& players, 
	SoccerBall* ball, 
	BlackBoard& sharedBB, 
	float elapsedTime)
{
	if (!ball)
	{
		return;
	}
	//前のデータを消す。
	m_moveResolver.Clear();
	//チームBBからの共有情報の読めるようにする
	m_allyTeamBB.SetParent(&sharedBB);
	m_enemyTeamBB.SetParent(&sharedBB);
	//現在の状況を更新
	UpdateSharedBlackBoard(players, *ball, sharedBB);
	//チーム方針を更新
	if (m_enableMeta)
	{
		m_MetaAI.Update(sharedBB, m_allyTeamBB, m_enemyTeamBB, players, elapsedTime);
	
	}
	//両チームについて、各Moduleから要求する
	for (int teamNumber = 0; teamNumber < 2; ++teamNumber)
	{
		//チームナンバーで渡すブラックボードを変える
		const BlackBoard& teamBB = teamNumber == 0 ? m_allyTeamBB : m_enemyTeamBB;
		
		const AIContext context
		{
			teamNumber,
			teamBB,
			players,
			m_MetaAI.GetMarkTargets(),
			ball->GetPitchBounds()
		};

		for (auto& module : m_modules)
		{
			if (!module || !module->isEnabled())
			{
				continue;
			}
			//それぞれのAIモジュールの関数を呼ぶ
			module->SubmitRequests(context, m_moveResolver, elapsedTime);
		}
	}
	//操作プレイヤーを取得
	const int controlledIndex = sharedBB.Get<int>(PlayerKeys::ControlledIndex).value_or(-1);
	//要求を選択して移動を実行
	//操作対象の番号も渡して、二重更新を防ぐ
	bool autoPlay = sharedBB.Get<bool>(PlayerKeys::AutoPlay).value_or(false);
	m_moveResolver.ResolveAndExecute(players, controlledIndex, autoPlay, elapsedTime);
}

void SoccerAISystem::UpdateSharedBlackBoard(const std::vector<std::unique_ptr<SoccerPlayer>>& players, const SoccerBall& ball, BlackBoard& sharedBB)
{
	//AIが参照するボール位置を更新
	sharedBB.Set(BallKeys::Position, ball.GetPosition());
	//既に登録されている保持者番号を取得
	const int ownerIndex = sharedBB.Get<int>(BallKeys::OwnerIndex).value_or(-1);
	//保持者がなければ、保持チームなし
	int ownerTeam = -1;
	//保持者が存在する場合、その選手のチームを取得
	if (ownerIndex >= 0 && ownerIndex < static_cast<int>(players.size()) && players[ownerIndex])
	{
		ownerTeam = players[ownerIndex]->GetTeamNumber();
	}
	//取得したチーム番号を共有
	sharedBB.Set(BallKeys::OwnerTeam, ownerTeam);
}

void SoccerAISystem::DrawImGui()
{
#ifdef USE_IMGUI
	DrawViewImGui();

	ImGui::Separator();

	if (!ImGui::BeginTabBar("AIDebugTabs"))
	{
		return;
	}

	if (ImGui::BeginTabItem(u8"チームの役割分担###Team"))
	{
		ImGui::PushID("Team");

		m_MetaAI.DrawImGui(
			m_allyTeamBB,
			m_enemyTeamBB);

		ImGui::PopID();
		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem(u8"各AIの動き・設定###Modules"))
	{
		ImGui::PushID("Modules");
		DrawModulesImGui();
		ImGui::PopID();

		ImGui::EndTabItem();
	}

	if (ImGui::BeginTabItem(u8"移動要求の確認###Requests"))
	{
		ImGui::PushID("Requests");
		DrawRequestImGui();
		ImGui::PopID();

		ImGui::EndTabItem();
	}

	ImGui::EndTabBar();
#endif
}

void SoccerAISystem::DrawDebug(
	PrimitiveRenderer& renderer,
	const std::vector<std::unique_ptr<SoccerPlayer>>& players) const
{
	m_MetaAI.DrawDebug(
		renderer,
		players,
		m_allyTeamBB,
		m_enemyTeamBB);
}

void SoccerAISystem::DrawDebugOverlay(
	const std::vector<std::unique_ptr<SoccerPlayer>>& players) const
{
#ifdef USE_IMGUI
	if (!m_showRoleLabels &&
		!m_showMoveTargets &&
		!m_showRequestTargets &&
		!m_showCoverCandidates)
	{
		return;
	}

	const auto& camera = Camera::Instance();

	const DirectX::XMMATRIX viewProjection =
		DirectX::XMLoadFloat4x4(&camera.GetView()) *
		DirectX::XMLoadFloat4x4(&camera.GetProjection());

	ImGuiViewport* viewport = ImGui::GetMainViewport();

	// ImGuiのウィンドウより後ろ、ゲーム画面の上へ描く
	ImDrawList* draw =
		ImGui::GetBackgroundDrawList(viewport);

	// ワールド座標を画面座標へ変換する
	auto ToScreen = [&](const DirectX::XMFLOAT3& world, ImVec2& screen)
		{
			DirectX::XMFLOAT4 clip;

			DirectX::XMStoreFloat4(
				&clip,
				DirectX::XMVector4Transform(
					DirectX::XMVectorSet(
						world.x, world.y, world.z, 1.0f),
					viewProjection));

			if (!std::isfinite(clip.w) || clip.w <= 0.00001f)
			{
				return false;
			}

			const float x = clip.x / clip.w;
			const float y = clip.y / clip.w;
			const float z = clip.z / clip.w;

			if (!std::isfinite(x) ||
				!std::isfinite(y) ||
				!std::isfinite(z))
			{
				return false;
			}

			if (x < -1.0f || x > 1.0f ||
				y < -1.0f || y > 1.0f ||
				z < 0.0f || z > 1.0f)
			{
				return false;
			}

			screen.x =
				viewport->Pos.x + (x + 1.0f) * 0.5f * viewport->Size.x;

			screen.y =
				viewport->Pos.y + (1.0f - y) * 0.5f * viewport->Size.y;

			return true;
		};

	if (m_showCoverCandidates)
	{
		for (const auto& module : m_modules)
		{
			const auto* coverAI = dynamic_cast<const CoverAI*>(module.get());
			if (!coverAI || !coverAI->isEnabled())
			{
				continue;
			}

			for (int team = 0; team < 2; ++team)
			{
				const auto& candidates = coverAI->GetCandidates(team);

				float bestUtility = 0.0f;
				for (const auto& candidate : candidates)
				{
					bestUtility = (std::max)(bestUtility, candidate.utility);
				}

				for (const auto& candidate : candidates)
				{
					ImVec2 screen;
					if (!ToScreen(candidate.position, screen))
					{
						continue;
					}

					ImU32 color = IM_COL32(150, 150, 150, 170);
					if (candidate.coverage >= 0.70f)
					{
						color = IM_COL32(190, 255, 70, 255);
					}
					else if (candidate.coverage >= 0.30f)
					{
						color = IM_COL32(80, 220, 255, 230);
					}

					draw->AddCircleFilled(screen, 4.0f, color);

					if (bestUtility > 0.0f && candidate.utility == bestUtility)
					{
						draw->AddCircle(screen, 7.0f, IM_COL32(255, 255, 255, 255), 16, 1.5f);
					}
				}
			}
		}
	}

	// 目標位置の円と、そこまでの線を描く
	auto DrawTarget = [&](
		const ImVec2& from,
		const DirectX::XMFLOAT3& worldTarget,
		const char* text,
		ImU32 color,
		bool finalTarget)
		{
			ImVec2 target;

			if (!ToScreen(worldTarget, target))
			{
				return;
			}

			if (finalTarget)
			{
				// 最終移動先は破線
				const float dx = target.x - from.x;
				const float dy = target.y - from.y;
				const float length = std::sqrt(dx * dx + dy * dy);

				if (length > 1.0f)
				{
					const float dirX = dx / length;
					const float dirY = dy / length;

					for (float start = 0.0f; start < length; start += 16.0f)
					{
						const float end =
							(std::min)(start + 9.0f, length);

						draw->AddLine(
							{
								from.x + dirX * start,
								from.y + dirY * start
							},
						{
							from.x + dirX * end,
							from.y + dirY * end
						},
							color,
							2.0f);
					}
				}
			}
			else
			{
				// 個別要求は細い実線
				draw->AddLine(from, target, color, 1.0f);
			}

			draw->AddCircle(
				target,
				finalTarget ? 7.0f : 4.0f,
				color,
				16,
				finalTarget ? 2.0f : 1.0f);

			draw->AddText(
				{ target.x + 9.0f, target.y - 7.0f },
				color,
				text);
		};

	const auto& marks = m_MetaAI.GetMarkTargets();
	const auto& moveInfos = m_moveResolver.GetDebugInfos();

	const int playerCount = static_cast<int>(players.size());

	const int controlledIndex =
		m_allyTeamBB.Get<int>(
			PlayerKeys::ControlledIndex).value_or(-1);

	for (int i = 0; i < playerCount; ++i)
	{
		if (!players[i])
		{
			continue;
		}

		const int team = players[i]->GetTeamNumber();

		if (team < 0 || team >= 2)
		{
			continue;
		}

		const BlackBoard& teamBB =
			team == 0 ? m_allyTeamBB : m_enemyTeamBB;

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

		const char* role = "NONE";
		ImU32 roleColor = IM_COL32(200, 200, 200, 255);

		if (attacking)
		{
			if (i == owner)
			{
				role = "OWNER";
				roleColor = IM_COL32(255, 230, 30, 255);
			}
			else if (i == support)
			{
				role = "SUPPORT";
				roleColor = IM_COL32(60, 255, 100, 255);
			}
			else if (i == wide)
			{
				role = "WIDE";
				roleColor = IM_COL32(90, 160, 255, 255);
			}
		}
		else if (defending)
		{
			role = "MARK";

			if (i == press)
			{
				role = "PRESS";
				roleColor = IM_COL32(255, 80, 80, 255);
			}
			else if (i == cover)
			{
				role = "COVER";
				roleColor = IM_COL32(40, 255, 255, 255);
			}
		}

		const auto position = players[i]->GetPosition();

		auto footPos = position;
		footPos.y += 0.08f;

		ImVec2 footScreen;
		const bool footVisible = ToScreen(footPos, footScreen);

		const AIPlayerMoveDebug* move = nullptr;

		if (i < static_cast<int>(moveInfos.size()))
		{
			move = &moveInfos[i];
		}

		const int markTarget =
			i < static_cast<int>(marks.size()) ? marks[i] : -1;

		const bool validMark =
			defending &&
			markTarget >= 0 &&
			markTarget < playerCount &&
			players[markTarget] != nullptr &&
			players[markTarget]->GetTeamNumber() != team;

		if (m_showRoleLabels)
		{
			std::string label =
				"T" + std::to_string(team) +
				" P" + std::to_string(i) + "  " + role;

			if (validMark)
			{
				label += "\nMark -> P" + std::to_string(markTarget);
			}

			if (i == controlledIndex)
			{
				label += "\nManual";
			}
			else if (move && move->hasFinalMove)
			{
				label += "\nMove: ";
				label += ToString(move->finalType);
				label += " / ";
				label += ToString(move->finalReason);
			}

			// 頭上ラベルの高さ。モデルに合わせて調整可能
			auto labelPos = position;
			labelPos.y += 1.0f;

			ImVec2 screen;

			if (ToScreen(labelPos, screen))
			{
				const ImVec2 size = ImGui::CalcTextSize(label.c_str());

				const ImVec2 topLeft
				{
					screen.x - size.x * 0.5f,
					screen.y - size.y
				};

				draw->AddRectFilled(
					{ topLeft.x - 5.0f, topLeft.y - 3.0f },
					{
						topLeft.x + size.x + 5.0f,
						topLeft.y + size.y + 3.0f
					},
					IM_COL32(0, 0, 0, 190),
					4.0f);

				draw->AddText(topLeft, roleColor, label.c_str());
			}

			// 既存のマーク線へ、方向を示す矢印の先端を加える
			if (validMark && footVisible)
			{
				auto targetPos = players[markTarget]->GetPosition();
				targetPos.y += 0.08f;

				ImVec2 targetScreen;

				if (ToScreen(targetPos, targetScreen))
				{
					const float dx = targetScreen.x - footScreen.x;
					const float dy = targetScreen.y - footScreen.y;
					const float length = std::sqrt(dx * dx + dy * dy);

					if (length > 20.0f)
					{
						const float dirX = dx / length;
						const float dirY = dy / length;

						const ImVec2 center
						{
							footScreen.x + dx * 0.8f,
							footScreen.y + dy * 0.8f
						};

						draw->AddTriangleFilled(
							{
								center.x + dirX * 7.0f,
								center.y + dirY * 7.0f
							},
							{
								center.x - dirX * 5.0f - dirY * 4.0f,
								center.y - dirY * 5.0f + dirX * 4.0f
							},
							{
								center.x - dirX * 5.0f + dirY * 4.0f,
								center.y - dirY * 5.0f - dirX * 4.0f
							},
							IM_COL32(255, 255, 255, 255));
					}
				}
			}
		}

		if (!move || !footVisible)
		{
			continue;
		}

		// Base・Softの詳細は、指定された選手だけ表示できる
		const bool showDetail =
			m_debugPlayerIndex < 0 || m_debugPlayerIndex == i;

		if (m_showRequestTargets && showDetail)
		{
			for (const auto& request : move->requests)
			{
				if (request.type != AIMoveRequestType::Base &&
					request.type != AIMoveRequestType::Soft)
				{
					continue;
				}

				auto target = request.targetPosition;

				// 実際の移動と同じXZ平面で表示する
				target.y = footPos.y;

				char text[96];

				if (request.type == AIMoveRequestType::Soft)
				{
					std::snprintf(
						text, sizeof(text),
						"Soft %s  w=%.2f",
						ToString(request.reason),
						request.weight);

					DrawTarget(
						footScreen, target, text,
						IM_COL32(60, 220, 255, 180), false);
				}
				else
				{
					std::snprintf(
						text, sizeof(text),
						"Base %s",
						ToString(request.reason));

					DrawTarget(
						footScreen, target, text,
						IM_COL32(130, 160, 255, 180), false);
				}
			}
		}

		if (m_showMoveTargets && move->hasFinalMove)
		{
			auto target = move->finalTarget;
			target.y = footPos.y;

			DrawTarget(
				footScreen,
				target,
				"Final",
				IM_COL32(255, 220, 40, 255),
				true);
		}
	}
#endif
}

void SoccerAISystem::DrawRequestImGui()
{
#ifdef USE_IMGUI
	if (!ImGui::CollapsingHeader(u8"選手ごとの移動要求###Move requests"))
	{
		return;
	}

	const auto& infos = m_moveResolver.GetDebugInfos();

	const int controlledIndex =
		m_allyTeamBB.Get<int>(
			PlayerKeys::ControlledIndex).value_or(-1);

	for (int i = 0; i < static_cast<int>(infos.size()); ++i)
	{
		// 指定した選手だけ表示。-1なら全選手
		if (m_debugPlayerIndex >= 0 &&
			m_debugPlayerIndex != i)
		{
			continue;
		}

		const auto& info = infos[i];

		ImGui::PushID(i);

		const ImGuiTreeNodeFlags flags =
			m_debugPlayerIndex >= 0
			? ImGuiTreeNodeFlags_DefaultOpen
			: 0;

		if (ImGui::TreeNodeEx(
			"PlayerRequests",
			flags,
			u8"選手 %d：要求 %d件",
			i,
			static_cast<int>(info.requests.size())))
		{
			DrawMoveImGui(info, i == controlledIndex);
			DrawTableImGui(info);

			ImGui::TreePop();
		}

		ImGui::PopID();
	}
#endif
}

void SoccerAISystem::DrawViewImGui()
{
#ifdef USE_IMGUI
	ImGui::Checkbox(
		u8"役割名と担当関係を表示###Role labels / arrows",
		&m_showRoleLabels);

	ImGui::Checkbox(
		u8"最終的な移動先を表示###Final move targets",
		&m_showMoveTargets);

	ImGui::Checkbox(
		u8"カバー候補地を表示###ShowCoverCandidates",
		&m_showCoverCandidates);

	ImGui::Checkbox(
		u8"基本位置と補正位置を表示###Base / Soft targets",
		&m_showRequestTargets);

	ImGui::InputInt(
		u8"確認する選手（-1は全員）###Detail player (-1 = all)",
		&m_debugPlayerIndex);



	const int lastIndex =
		static_cast<int>(
			m_moveResolver.GetDebugInfos().size()) - 1;

	m_debugPlayerIndex = std::clamp(
		m_debugPlayerIndex, -1, lastIndex);

	ImGui::Checkbox(
		u8"チームの役割判断を有効化###Enable Meta",
		&m_enableMeta);
#endif
}

void SoccerAISystem::DrawModulesImGui()
{
#ifdef USE_IMGUI
	for (auto& module : m_modules)
	{
		if (!module)
		{
			continue;
		}

		ImGui::PushID(module.get());

		bool enabled = module->isEnabled();

		if (ImGui::Checkbox("##Enabled", &enabled))
		{
			module->SetEnabled(enabled);
		}

		ImGui::SameLine();

		if (ImGui::CollapsingHeader(module->GetName()))
		{
			module->DrawImGui();
		}

		ImGui::PopID();
	}
#endif
}

void SoccerAISystem::DrawMoveImGui(const AIPlayerMoveDebug& info, bool isManual)
{
#ifdef USE_IMGUI
	const ImVec4 resultColor{
		1.0f, 0.9f, 0.2f, 1.0f
	};

	if (isManual)
	{
		ImGui::TextColored(
			resultColor,
			"Manual control");
	}
	else if (info.hasFinalMove)
	{
		ImGui::TextColored(
			resultColor,
			"Final: %s / %s",
			ToString(info.finalType),
			ToString(info.finalReason));

		ImGui::Text(
			"Target: (%.2f, %.2f, %.2f)",
			info.finalTarget.x,
			info.finalTarget.y,
			info.finalTarget.z);

		ImGui::Text(
			"Actual speed: %.2f",
			info.finalMoveSpeed);
	}
	else
	{
		ImGui::TextDisabled("No final move");
	}

	// 現在実行しているAction
	if (info.hasCurrentAction)
	{
		ImGui::Text(
			"Current Action: %s",
			ToString(info.currentActionReason));

		ImGui::Text(
			"Elapsed: %.2f / minimum %.2f s",
			info.currentActionElapsedTime,
			info.currentActionMinCommitmentTime);
	}

	// 次のActionへの切り替え確認
	if (info.hasCandidateAction)
	{
		ImGui::Text(
			"Checking: %s",
			ToString(info.candidateActionReason));

		ImGui::Text(
			"Confirmation: %.2f / %.2f s",
			info.candidateElapsedTime,
			info.candidateRequiredTime);

		const float progress =
			info.candidateRequiredTime > 0.0f
			? std::clamp(
				info.candidateElapsedTime /
				info.candidateRequiredTime,
				0.0f,
				1.0f)
			: 1.0f;

		ImGui::ProgressBar(
			progress,
			ImVec2(-1.0f, 0.0f));
	}
#endif
}

void SoccerAISystem::DrawTableImGui(const AIPlayerMoveDebug& info)
{
#ifdef USE_IMGUI
	if (info.requests.empty())
	{
		ImGui::TextDisabled("No requests submitted");
		return;
	}

	const float tableHeight =
		ImGui::GetTextLineHeightWithSpacing() *
		(static_cast<float>(info.requests.size()) + 2.0f)
		+ 32.0f;

	const ImGuiTableFlags flags =
		ImGuiTableFlags_Borders |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_Resizable |
		ImGuiTableFlags_ScrollX |
		ImGuiTableFlags_SizingFixedFit;

	if (!ImGui::BeginTable(
		"Requests",
		8,
		flags,
		ImVec2(0.0f, tableHeight)))
	{
		return;
	}

	ImGui::TableSetupColumn("Type");
	ImGui::TableSetupColumn("Reason");
	ImGui::TableSetupColumn("Priority");
	ImGui::TableSetupColumn("Utility");
	ImGui::TableSetupColumn("Urgency");
	ImGui::TableSetupColumn("Weight");
	ImGui::TableSetupColumn("Target X / Z");
	ImGui::TableSetupColumn("Req speed");

	ImGui::TableHeadersRow();

	for (const auto& request : info.requests)
	{
		ImGui::TableNextRow();

		ImGui::TableSetColumnIndex(0);
		ImGui::TextUnformatted(
			ToString(request.type));

		ImGui::TableSetColumnIndex(1);
		ImGui::TextUnformatted(
			ToString(request.reason));

		ImGui::TableSetColumnIndex(2);
		ImGui::Text("%d", request.priority);

		ImGui::TableSetColumnIndex(3);
		ImGui::Text("%.2f", request.utility);

		ImGui::TableSetColumnIndex(4);
		ImGui::Text("%.2f", request.urgency);

		ImGui::TableSetColumnIndex(5);
		ImGui::Text("%.2f", request.weight);

		ImGui::TableSetColumnIndex(6);
		ImGui::Text(
			"%.2f / %.2f",
			request.targetPosition.x,
			request.targetPosition.z);

		ImGui::TableSetColumnIndex(7);
		ImGui::Text("%.2f", request.moveSpeed);
	}

	ImGui::EndTable();
#endif
}



