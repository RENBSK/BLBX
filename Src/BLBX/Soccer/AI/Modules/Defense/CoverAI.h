#pragma once

#include "Soccer/AI/Core/SoccerAIModule.h"
#include "Soccer/AI/Modules/Evaluation/DefenceEval.h"
#include "Soccer/AI/Core/MoveCandidates.h"

/**
 * @brief 守備のカバー位置への移動と、突破された際の対応を要求するAI。
 * @details Press担当が進路を守れている度合いを評価し、
 *          カバー位置の維持と、前へ出る対応を切り替える。
 */
class CoverAI : public SoccerAIModule
{
public:
	/**
	 * @brief 初期位置パラメーターと対応状態を設定する。
	 */
	void Initialize() override;
	/**
	 * @brief 守備状況から、Cover担当の移動要求を作成する。
	 * @param context チーム情報・選手一覧などの判断材料。
	 * @param resolver 移動要求の提出先
	 * @param elapsedTime 前フレームからの経過時間
	 */
	void SubmitRequests(
		const AIContext& context,
		AIMoveResolver& resolver,
		float elapsedTime) override;
	/**
	@brief カバーの設定と、判断に使った評価結果を表示する。
	*/
	void DrawImGui() override;
	/**
	 * @brief 設定画面などに表示するModule名を返す。
	 */
	const char* GetName() const override { return "Cover AI"; }
	/**
	 * @brief 対応状態と表示用の評価結果をリセットする。
	 * @details 距離・速度・重みなど、調整した設定値は維持する。
	 */
	void Reset() override;

	struct CoverCandidate
	{
		DirectX::XMFLOAT3 position{};
		float coverage = 0.0f;
		float moveCost = 0.0f;
		float utility = 0.0f;
	};

	const std::vector<CoverCandidate>& GetCandidates(int team) const
	{
		return m_evaluationDebug[team].candidates;
	}
private:
	//通常のカバー位置を、守るゴールから離す距離
	float m_MarkDistance = 0.5f;
	//状況に応じた要求速度を計算する最の基準速度
	float m_MoveSpeed = 2.5f;
	/**
	 * @brief ImGuiで判断の内訳を確認するための情報。
	 */
	struct EvaluationDebug
	{
		//今回の更新で、有効な評価結果が得られたか
		bool active = false;
		//評価・移動要求の対象となったCover担当。-1は担当なし
		int playerIndex = -1;
		// Press担当が保持者からゴールへの進路を守れている度合い
		// 0＝守れていない、1＝進路を塞げている
		float coverScore = 0.0f;
		// 守備を補う必要度。1 - coverScoreで計算する
		float repositionNeed = 0.0f;
		// 危険度・要求速度など、今回の判断に使った評価結果
		Evaluation evaluation{};
		//候補位置の保存
		std::vector<CoverCandidate> candidates;
	};
	//チームごとの表示用情報。添字はチーム番号
	EvaluationDebug m_evaluationDebug[2]{};
	//危険度と、Press担当が進路を守れている度合を計算する
	DefenceEval m_defenceEval;
	//チームごとの対応状態
	//trueなら、通常のカバー位置から目へ出て対応する
	bool m_isSteppingIn[2]{};
	//Soft要求として、基本の位置取りへ加えるカバーの重み
	float m_coverWeight = 0.5f;

	MoveCandidates m_moveCandidates;

	//一辺のマスの目安
	float m_cellSize = 0.5f;
	//探索範囲
	float m_searchRange = 1.5f;
};
