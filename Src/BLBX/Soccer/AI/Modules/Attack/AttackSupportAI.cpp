#include "AttackSupportAI.h"

void AttackAupportAI::Initialize()
{
	//基準選手から見た、候補位置の前後・左右の距離
	m_forwardDistance = 5.0f;
	m_sideDistance = 3.0f;
	//Resolverへ要求する移動速度
	m_MoveSpeed = 5.0f;
	//未計算の状態に戻す。
	//optionalを空にして、計算結果の0.0と区別する。
	for (int i = 0; i < 2; ++i)
	{
		m_debugMinSideSlip[i] = {};
		m_debugRightMinSideSlip[i] = {};
		m_debugLeftMinSideSlip[i] = {};
	};
}

void AttackAupportAI::SubmitRequests(
	const AIContext& context,
	AIMoveResolver& resolver, 
	float elapsedTime)
{
	//共通の判断情報から、このModuleで使う情報を取り出す
	int TeamNumber = context.TeamNumber;
	const auto& blackboard = context.blackboard;
	auto& players = context.players;
	const auto& markTargets = context.markTargets;
	//今回要求を出せない場合、現在地の評価を前回のまま表示しない。
	m_debugMinSideSlip[TeamNumber].reset();

	int SupportIndex = blackboard.Get<int>(PlayerKeys::AttackSupportPlayerIndex).value_or(-1);
	//MetaからSupport担当が割り当てられていなければ要求しない。
	if (SupportIndex < 0)
	{
		return;
	}
	//通常は保持者を基準に、パスの受ける位置を考える。
	int referenceIndex = blackboard.Get<int>(BallKeys::OwnerIndex).value_or(-1);
	//パス中は、受け手を基準に次の攻撃位置を作る。
	//保持者がいなくなっても、味方の位置取りを継続できる。
	if (referenceIndex < 0 )
	{
		referenceIndex = blackboard.Get<int>(BallKeys::PassTarget).value_or(-1);
	}
	//基準選手の位置を安全に参照できるか確認する。
	if (referenceIndex < 0 ||
		referenceIndex >= static_cast<int>(players.size()) ||
		!players[referenceIndex])
	{
		return;
	}

	DirectX::XMFLOAT3 Position = players[SupportIndex]->GetPosition();
	DirectX::XMFLOAT3 referencePos = players[referenceIndex]->GetPosition();
	DirectX::XMFLOAT3 GoalPos =blackboard.Get<DirectX::XMFLOAT3>(TeamKeys::GoalPosition).value_or(DirectX::XMFLOAT3{});

	// 現在地へパスを出した場合の、敵との横方向の間隔を評価する。
	// 値が大きいほど、パスの直線から最寄りの敵が離れている。
	float minSideSlip = m_attackEval.CalcPassSpace(referencePos, Position, players, TeamNumber);

	m_debugMinSideSlip[TeamNumber] = minSideSlip;
	// 基準選手から、攻めるゴールへ向かう方向
	DirectX::XMFLOAT3 AttackDirection =
	{
		GoalPos.x - referencePos.x,
		0.0f,
		GoalPos.z - referencePos.z
	};
	// 長さを1にそろえる。
	// 掛ける距離が、そのまま候補位置までの前後の移動量になる。
	DirectX::XMVECTOR AttackVec = DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&AttackDirection));
	DirectX::XMFLOAT3 attackDir;
	DirectX::XMStoreFloat3(&attackDir, AttackVec);

	// 攻撃方向に対する右方向は { z, 0, -x }。
	// 前後の移動量と横の移動量を加えて、右側の候補位置を作る。
	// m_sideDistanceが負の場合は、左右が反転する。
	DirectX::XMFLOAT3 rightCandidatePos =
	{
		referencePos.x + attackDir.x * m_forwardDistance + attackDir.z * m_sideDistance,
		Position.y,
		referencePos.z + attackDir.z * m_forwardDistance - attackDir.x * m_sideDistance
	};
	//横の移動量だけ反転させ、反対側の候補位置を作る。
	DirectX::XMFLOAT3 leftCandidatePos =
	{
		referencePos.x + attackDir.x * m_forwardDistance + attackDir.z * -m_sideDistance,
		Position.y,
		referencePos.z + attackDir.z * m_forwardDistance - attackDir.x * -m_sideDistance
	};
	//コート内に補正した位置を評価する。
	//評価した候補位置と、実際の移動先を一致させるため。
	rightCandidatePos = m_attackEval.ClampToPitch(rightCandidatePos);
	leftCandidatePos = m_attackEval.ClampToPitch(leftCandidatePos);
	//基準選手から右候補へ向かうパスコースを評価
	float rightMinSideSlip = m_attackEval.CalcPassSpace(referencePos, rightCandidatePos, players, TeamNumber);

	m_debugRightMinSideSlip[TeamNumber] = rightMinSideSlip;

	float LeftMinSideSlip = m_attackEval.CalcPassSpace(referencePos, leftCandidatePos, players, TeamNumber);
	
	m_debugLeftMinSideSlip[TeamNumber] = LeftMinSideSlip;
	//チームごとの選択状態を参照で取得する。
	//ここで変更した結果を、次フレームにも引き継ぐ。
	bool& useLeft = m_useLeft[TeamNumber];
	//わずかな評価差で左右を往復する動きを加える。
	if (useLeft)
	{
		if (rightMinSideSlip > LeftMinSideSlip + 0.5f)
		{
			useLeft = false;
		}
	}
	else
	{
		if (LeftMinSideSlip > rightMinSideSlip + 0.5f)
		{
			useLeft = true;
		}
	}

	//保存した選択状態に応じて、今回の移動先を決める。
	DirectX::XMFLOAT3 targetPos = rightCandidatePos;
	if (useLeft)
	{
		targetPos = leftCandidatePos;
	}
	//Support担当の基本的な位置取りとして要求を出す。
	AIMoveRequest request;
	request.active = true;

	request.type = AIMoveRequestType::Base;
	request.reason = AIMoveReason::Support;
	//目標位置へ到着したら停止する移動
	request.mode = AIMoveMode::Arrive;

	request.priority = 45;
	request.utility = 0.5;
	request.urgency = 0.3;

	request.targetPosition = targetPos;
	request.moveSpeed = m_MoveSpeed;
	//目標からこの距離以内に入れば、到着として扱う。
	request.stopDistance = 0.2f;
	//移動はここで直接実行せず、Resolverへ提出する。
	resolver.Submit(SupportIndex, request);
}

void AttackAupportAI::Reset()
{
	// 前後・左右の距離や移動速度など、調整した設定値は維持する。
	// 試合中に変化した選択状態と表示用の結果だけを戻す。
	for (int i = 0; i < 2; ++i)
	{
		//falseに戻し、初期の選択を右側にする。
		m_useLeft[i]={};

		m_debugMinSideSlip[i] = {};
		m_debugRightMinSideSlip[i] = {};
		m_debugLeftMinSideSlip[i] = {};
	}
}

void AttackAupportAI::DrawImGui()
{
#ifdef USE_IMGUI
		ImGui::SliderFloat(u8"基準選手から前後に取る距離###Forward distance", &m_forwardDistance, -8.0f,8.0f, "%.2f");

		ImGui::SliderFloat(u8"左右に取る距離###Side distance", &m_sideDistance, -6.0f, 6.0f, "%.2f");

		ImGui::SliderFloat(u8"要求する移動速度###Move Speed", &m_MoveSpeed, 0.1f, 12.0f, "%.2f");

		auto DrawSideSlip = [](
			const char* label,
			const std::optional<float>& value)
			{
				if (!value)
				{
					ImGui::TextDisabled(u8"%s：未計算", label);
				}
				else if (std::isinf(*value))
				{
					ImGui::Text(u8"%s：比較対象の敵なし", label);
				}
				else
				{
					ImGui::Text(u8"%s：横の空き %.2f", label, *value);
				}
			};

		for (int team = 0; team < 2; ++team)
		{
			ImGui::Text("Team %d", team);

			DrawSideSlip(u8"現在位置へのパスコース", m_debugMinSideSlip[team]);
			DrawSideSlip(u8"右候補へのパスコース", m_debugRightMinSideSlip[team]);
			DrawSideSlip(u8"左候補へのパスコース", m_debugLeftMinSideSlip[team]);

			ImGui::Separator();
		}
#endif
}

