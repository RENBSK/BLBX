#pragma once

#include "Soccer/AI/Core/SoccerAIModule.h"
#include "Soccer/AI/Modules/Evaluation/DefenceEval.h"

/**
 * @brief 各選手が担当する相手への、基本的なマーク移動を要求するAI。
 * @details マーク対象と守るゴールの位置から移動先を求める。
 *			目標位置は一定間隔で更新し、毎フレームの変化を抑える。
 */
class DefenderAI : public SoccerAIModule
{
public:
	/**
	 * @brief 初期パラメーターと判断状態を設定する。
	 */
	void Initialize() override;
	/**
	 * @brief マーク情報に応じた移動先を計算し、Base要求を提出する。
	 * @param context チーム情報・選手一覧・マーク対象などの判断材料。
	 * @param resolver 移動要求の提出先
	 * @param elapsedTime 前フレームからの経過時間[秒]。
	 */
	void SubmitRequests(
		const AIContext& context,
		AIMoveResolver& resolver,
		float elapsedTime) override;
	/**
	 * @brief マークの設定と、判断に使った評価結果を表示する。
	 */
	void DrawImGui() override;
	/**
	 * @brief 設定画面などに表示するModule名を返す。
	 * @return 
	 */
	const char* GetName() const override { return "Defender AI"; }
	/**
	 * @brief 選手ごとの判断状態を、表示用の評価結果にリセットする。
	 * @details 調整した設定値は維持する。
	 */
	void Reset() override;

private:
	/**
	 * @brief 各選手が前回の更新から引き継ぐ、マーク移動の状態。
	 */
	struct DefenderState
	{
		// 目標位置を更新してからの経過時間［秒］
		float timer = 0.0f;
		// 計算済みの目標位置があるか。到着したかどうかではない
		bool hasTarget = false;
		// 前回のマーク対象。-1は対象なし
		int targetIndex = -1;
		// 前回の対象の保持判定。
		// 判定の変化を検出し、目標位置の更新に使う
		bool targetHasBall = false;
		// 次の更新まで使用する、計算済みの目標位置
		DirectX::XMFLOAT3 targetPosition{};
	};
	/**
	 * @brief ImGUiで判断の内訳を確認するための情報・
	 */
	struct EvaluationDebug
	{
		// 今回の更新で、有効な評価結果が得られたか
		bool active = false;
		// 評価した守備選手の番号。-1は対象なし
		int playerIndex = -1;
		// 距離・危険度・要求速度などの評価結果
		Evaluation evaluation{};
	};
	//守備の危険度などを計算する
	DefenceEval m_defenceEval{};
	//チームごとの表示用情報。添字はチーム番号
	EvaluationDebug m_evaluationDebug[2]{};
	//キー:守備選手の番号、 値:その選手が引き継ぐ判断状態
	std::unordered_map<int, DefenderState> m_states;
	/**
	 * @brief マーク一と移動の調整パラメーター・
	 */
	struct DefenderParams
	{
		// 通常のマーク位置を、相手からゴール側へ離す距離
		float MarkDistance = 1.0f;
		// 寄せる場合に、相手からゴール側へ離す距離
		float PressDistance = 0.5f;
		// 相手の向きによって、寄せる距離を切り替える角度の閾値［度］
		float PressAngle = 120.0f;
		// 状況に応じた要求速度を計算する際の基準速度
		float MoveSpeed = 3.5f;
		// 目標位置を更新する間隔［秒］
		float TargetUpdateInterval = 0.5f;
	};
	// 試合のリセット後も維持する調整値
	DefenderParams m_params;
};