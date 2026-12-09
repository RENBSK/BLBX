#pragma once

#include"Soccer/AI/Core/SoccerAIModule.h"
#include "Soccer/AI/Modules/Evaluation/AttackEval.h"

/**
 * @brief 攻撃時に横幅を取るための位置取りを要求するAI。
 * @details Wide担当の移動先を決め、Resolverへ要求を提出する。
 */
class AttackWideAI : public SoccerAIModule
{
public:
	/**
	 * @brief 攻撃の状況から、Wide担当の移動要求を作成する。
	 * @param context チーム情報・選手一覧などの判断材料。
	 * @param resolver 移動要求の提出先。
	 * @param elapsedTime 前フレームからの経過時間［秒］。
	 */
	void SubmitRequests(
		const AIContext& context,
		AIMoveResolver& resolver,
		float elapsedTime) override;
	/**
	 * @brief 位置取りの調整項目をImGuiに表示する。
	 */
	void DrawImGui() override;
	/**
	 * @brief 設定画面などに表示するModule名を返す。
	 */
	const char* GetName() const override { return "Attack Wide AI"; }
private:
	//パうコースの評価と、候補位置のコート内への補正
	AttackEval m_attackEval;
	//候補位置を作る際に使う、横方向の距離
	float m_WideDistance = 3.5f;
	//候補位置を作る際に使う、攻撃方向への距離
	float m_ForwardDistance = 2.0f;
};