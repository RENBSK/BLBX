#pragma once

#include "Soccer/AI/Core/BlackBoard.h"
#include "Soccer/AI/Core/SoccerAIModule.h"
#include "Soccer/AI/Request/AIMoveResolver.h"
#include "Soccer/AI/Meta/Meta.h"
#include "Soccer/AI/Keys/BlackBoardKeys.h"

#include <vector>
#include <memory>

class SoccerPlayer;
class SoccerBall;
class PrimitiveRenderer;

class SoccerAISystem
{
public:
	// 選手数に合わせてResolverを準備し、各Moduleを登録する
	void Initialize(int playerCount);
	//更新
	void Update(
		std::vector<std::unique_ptr<SoccerPlayer>>& players,
		SoccerBall* ball,
		BlackBoard& sharedBB,
		float elapsedTime);
	//ImGui表示
	void DrawImGui();
public:
	// コート上に、マーク相手とのつながりなどを描画する
	void DrawDebug(
		PrimitiveRenderer& renderer,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players) const;
	// ゲーム画面に、役割名・移動先・要求の情報を重ねて表示する
	void DrawDebugOverlay(
		const std::vector<std::unique_ptr<SoccerPlayer>>& players) const;
	// 選手ごとの移動要求と、最終的に採用された結果を表示する
	void DrawRequestImGui();
	// 表示設定
	void DrawViewImGui();
	// 各AIの設定
	void DrawModulesImGui();
	// 選手の最終移動とAction状態
	void DrawMoveImGui(const AIPlayerMoveDebug& info,bool isManual);
	// 提出された要求の一覧表
	void DrawTableImGui(const AIPlayerMoveDebug& info);
	//リセット
	void Reset(int playerCount);

	bool IsBallOwnerMove(int playerIndex) const;
private:
	// ボール位置と保持チームを、現在のゲーム状態から共有BBへ反映する
	void UpdateSharedBlackBoard(
		const std::vector<std::unique_ptr<SoccerPlayer>>& players,
		const SoccerBall& ball,
		BlackBoard& sharedBB);
private:
	BlackBoard m_allyTeamBB;
	BlackBoard m_enemyTeamBB;
	// 複数のModuleが出した要求を評価・合成して、移動を実行する
	AIMoveResolver m_moveResolver;
	// 攻守の判定や、Press・Cover・マーク相手などの担当を決める
	Meta m_MetaAI;
	// マーク・カバー・攻撃支援などの行動を登録する
	std::vector<std::unique_ptr<SoccerAIModule>> m_modules;
	// コート上に役割名とマーク相手への矢印を表示するか
	bool m_showRoleLabels = true;
	//Resolverが決定した最終移動先を表示するか
	bool m_showMoveTargets = true;
	//合成前のBase・Softの移動先を表示するか
	bool m_showRequestTargets = false;

	bool m_showCoverCandidates = false;
	// 詳細を確認する選手の番号。-1なら全選手を対象にする
	int m_debugPlayerIndex = -1;
	// Metaによるチーム判断の更新を有効にするか
	bool m_enableMeta = true;
};
