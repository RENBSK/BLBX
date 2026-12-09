#pragma once

#include <vector>
#include <memory>

#include "Soccer/Player/SoccerPlayer.h"

#include "Soccer/AI/Request/AIMoveResolver.h"

#include "Soccer/AI/Core/BlackBoard.h"
#include "Soccer/AI/Keys/BlackBoardKeys.h"
#include "Soccer/Ball/PitchBounds.h"


#ifdef USE_IMGUI
#include <imgui.h>
#endif

/**
 * @brief 各AIが判断に使う、現在のチームと選手の情報。
 * @details BB・選手一覧・マーク担当は、元のデータを参照する。
 */
struct AIContext
{
	//判断するチーム番号。0が味方、1が敵
	int TeamNumber;
	//チームの方針や担当、親の共有BBにあるボール情報を参照する
	const BlackBoard& blackboard;
	//両チームの選手一覧
	std::vector<std::unique_ptr<SoccerPlayer>>& players;
	//自分の選手番号→担当する相手番号。-1なら担当なし
	const std::vector<int>& markTargets;

	const PitchBounds& pitchBounds;
};
/**
 * @brief マーク・カバー・攻撃支援など、各AIに共通するインターフェース。
 * @details　各AIは移動要求を提出し、Resolverが最終的な移動を決定する。
 */
class SoccerAIModule
{
public:
	//親クラスのポインターから、派生クラスを正しく破棄する
	virtual ~SoccerAIModule() = default;
	/**
	 * @brief ゲーム開始時に、Modulesの初期設定を行う。
	 */
	virtual void Initialize() {};
	/**
	 * @brief 現状のチームから、このAIが希望する移動要求を提出する。
	 * @param context 判断するチームと、参照するゲーム情報。
	 * @param resolver 作成した移動要求の提出先
	 * @param elapsedTime 前回の更新からの経過時間
	 */
	virtual void SubmitRequests
	(
		const AIContext& context,
		AIMoveResolver& resolver,
		float elapsedTime
	) = 0;
	/**
	 * @brief このAIの調整項目と、判断結果をImGuiに表示する。
	 */
	virtual void DrawImGui() {};
	/**
	 * @brief ImGuiの見出しなどに使用するAI名を返す。
	 */
	virtual const char* GetName() const = 0;
	//このModulesによる要求提出が有効か
	bool isEnabled() const { return m_enabled; }
	//移動提出のON/OFFを切り替える
	void SetEnabled(bool enabled) { m_enabled = enabled; }
	/**
	 * @brief 保存した目標位置やタイマーなど、途中状態を解除する。
	 * @details　　調整値とON/OFF設定を維持する
	 */
	virtual void Reset() {};

private:
	//falseの場合、AISystemはこのModulesの移動要求を呼ばない
	bool m_enabled = true;
};