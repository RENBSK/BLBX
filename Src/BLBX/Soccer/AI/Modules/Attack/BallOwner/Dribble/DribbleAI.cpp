#include "DribbleAI.h"

void DribbleAI::Initialize()
{
	m_moveSpeed = 5.0f;
}

void DribbleAI::SubmitRequests(
	const AIContext& context,
	AIMoveResolver& resolver,
	float elapsedTime)
{
	//共通の判断情報から、このModuleで使う情報を取り出す
	int TeamNumber = context.TeamNumber;
	const auto& blackboard = context.blackboard;
	auto& players = context.players;
	//Auto操作ではないならreturn
	bool autoPlay = blackboard.Get<bool>(PlayerKeys::AutoPlay).value_or(false);

	if (!autoPlay)
	{
		return;
	}

	int OwnerIndex = blackboard.Get<int>(PlayerKeys::ControlledIndex).value_or(-1);
	int PressIndex = blackboard.Get<int>(PlayerKeys::PressPlayerIndex).value_or(-1);
	
	if (OwnerIndex < 0 || PressIndex < 0)
	{
		return;
	}

	DirectX::XMFLOAT3 PressPos = players[PressIndex]->GetPosition();

	DirectX::XMFLOAT3 targetPos =
	{
		PressPos.x + 4.0f,
		PressPos.y,
		PressPos.z
	};

	//要求位置をコート何に収める
	targetPos = m_attackEval.ClampToPitch(targetPos);

	//Support担当の基本的な位置取りとして要求を出す。
	AIMoveRequest request;
	request.active = true;

	request.type = AIMoveRequestType::Action;
	request.reason = AIMoveReason::BallOwner;
	//目標位置へ到着したら停止する移動
	request.mode = AIMoveMode::Arrive;

	request.priority = 45;
	request.utility = 0.5;
	request.urgency = 0.3;

	//行動に採用するまで確認する時間
	request.confirmationTime = 0.20f;
	//採用後に最低限維持する時間
	request.minCommitmentTime = 0.50f;

	request.targetPosition = targetPos;
	request.moveSpeed = m_moveSpeed;
	//目標からこの距離以内に入れば、到着として扱う。
	request.stopDistance = 0.2f;
	//移動はここで直接実行せず、Resolverへ提出する。
	resolver.Submit(OwnerIndex, request);
}

void DribbleAI::DrawImGui()
{
	ImGui::SliderFloat(u8"走る速さ###MoveSpeed", &m_moveSpeed, 0.01f, 15.0f);;
}

void DribbleAI::Reset()
{
}
