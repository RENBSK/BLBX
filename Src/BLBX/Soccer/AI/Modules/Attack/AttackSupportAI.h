#pragma once

#include"Soccer/AI/Core/SoccerAIModule.h"
#include "Soccer/AI/Modules/Evaluation/AttackEval.h"

/**
 * @brief パスを受けるための位置取りを要求するAI
 * @details 基準位置の左右に候補位置を作り、
 *			パスコースの評価と前回の選択から移動先を決める。
 */
class AttackAupportAI : public SoccerAIModule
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
	const char* GetName() const override { return "Attack Support AI"; }
	/**
	 * @brief 左右の選択と表示用の結果をリセットする。
	 * @details 調整した距離や移動速度は維持する。
	 */
	void Reset() override;
private:
	//パスコースの評価と、候補位置のコート内への補正
	AttackEval m_attackEval;
	//基準位置から攻撃方向へ取る距離、負なら後方
	float m_forwardDistance = 5.0f;
	//左右の候補をつくr横方向の距離。負なら左右が反転する
	float m_sideDistance = 3.0f;
	//Resolverへ要求する移動速度
	float m_MoveSpeed = 5.0f;
	//チームごとの候補選択。true=左、false=右
	//前回の選択を残し、小さな評価さでの往復を抑える
	bool m_useLeft[2]{};
	//表示用の評価結果。添字はチーム番号
	//空なら未計算。値が大きいほど、パスの直線から最寄りの敵が遠い

	// 現在のSupport位置へのパスコース
	std::optional<float> m_debugMinSideSlip[2];
	//右候補へのパスコース
	std::optional<float> m_debugRightMinSideSlip[2];
	//左候補へのパスコース
	std::optional<float> m_debugLeftMinSideSlip[2];

};