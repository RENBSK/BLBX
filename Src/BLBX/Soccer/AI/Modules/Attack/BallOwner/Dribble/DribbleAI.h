#pragma once

#include"Soccer/AI/Core/SoccerAIModule.h"
#include "Soccer/AI/Modules/Evaluation/AttackEval.h"

/**
 * @brief BallPlayerがドリブルをするかのAI
 * @details 個人的優先度はパス？か敵の動きを見てから判断。どれ選ぶかはUtilityで
 */
class DribbleAI : public SoccerAIModule
{
public:
	/**
	 * @brief 初期パラメーターと表示用の情報を設定する。
	 */
	void Initialize() override;
	/**
	 * @brief Support担当の移動先を決め、Base要求を提出する。
	 * @param context チーム情報・選手一覧などの判断材料。
	 * @param resolver 移動要求の提出先。
	 * @param elapsedTime 前フレームからの経過時間［秒］。
	 */
	void SubmitRequests(
		const AIContext& context,
		AIMoveResolver& resolver,
		float elapsedTime) override;
	/**
	 * @brief 位置取りの設定と、各候補の評価結果を表示する。
	 */
	void DrawImGui() override;
	/**
	 * @brief 設定画面などに表示するModule名を返す。
	 */
	const char* GetName() const override { return "BallOwner Dribble AI"; }
	/**
	 * @brief 左右の選択と表示用の結果をリセットする。
	 * @details 調整した距離や移動速度は維持する。
	 */
	void Reset() override;

private:
	//パスコースの評価と、候補位置のコート内への補正
	AttackEval m_attackEval;

	float m_moveSpeed;
};