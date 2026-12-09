#pragma once

#include "Evaluation.h"

class DefenceEval
{
public:
	/**
	 * @brief 保持者との距離と、ゴール前の危険度を評価する。
	 * @param blackboard 保持者番号と、守るゴール位置を参照する。
	 * @param players 全選手の一覧
	 * @param playerIndex 評価する守備の選手の番号
	 * @param elapsedTime 現在の計算では未使用。
	 * @return 距離・危険度・有用度・緊急度をまとめた評価結果。
     *         保持者が未設定なら初期値を返す。
     * @pre playerIndexは有効な選手を指すこと。
     *      保持者が設定されている場合、その選手と守るゴール位置が有効なこと。
	 */
	Evaluation Calculation(
		const BlackBoard& blackboard,
		std::vector<std::unique_ptr<SoccerPlayer>>& players,
		int playerIndex,
		float elapsedTime);
	/**
	 * @brief 保持者からゴールへの進路を、守備選手が塞いでいる度合いを求める。
	 * @param ownerPos 保持者など、守備の基準となる相手の位置。
	 * @param playerPos 評価する守備選手の位置。
	 * @param goalPos 守るゴールの位置。
	 * @return 0～1の評価。ゴール側にいて、直線からの横ずれが小さいほど高い。
	 * @details ゴール方向への距離の大小や、ゴールより奥かどうかは評価しない。
	 */
	float CalculationCover(
		const DirectX::XMFLOAT3& ownerPos,
		const DirectX::XMFLOAT3& playerPos,
		const DirectX::XMFLOAT3& goalPos);
	/**
	 * @brief マーク対象となる相手選手の危険度を求める。
	 * @param opponentPos 相手選手の位置。
	 * @param goalPos 守るゴールの位置。
	 * @param hasBall 相手がボールを保持しているか。
	 * @return 保持者は1.0。非保持者はゴールとの距離に応じて0.15～0.85。
	 */
	float CalcMarkThreat(
		const DirectX::XMFLOAT3& opponentPos,
		const DirectX::XMFLOAT3& goalPos,
		bool hasBall);
	/**
	 * @brief 指定した相手を担当する場合のコストを求める。
	 * @param defenderPos 守備選手の位置。
	 * @param opponentPos 担当する相手の位置。
	 * @param goalPos 守るゴールの位置。
	 * @param threat 相手の危険度。コストへの重みとして使う。
	 * @return 小さいほど担当しやすいことを表す評価値。
	 * @details 対応の目安位置までの移動距離と、
	 *          相手よりゴール側にいるかを評価する。実際の疲労値ではない。
	 */
	float CalcMarkCost(
		const DirectX::XMFLOAT3& defenderPos,
		const DirectX::XMFLOAT3& opponentPos,
		const DirectX::XMFLOAT3& goalPos,
		float threat);
	/**
	@brief 距離・危険範囲・横ずれの評価設定をImGuiに表示する。
	*/
	void DrawImGui();
	/**
	 * @brief 計算済みの危険度を、距離評価とエリア加算に分けて表示する。
	 * @param evaluation 内訳を確認する評価結果。
	 */
	void DrawDangerImGui(const Evaluation& evaluation) const;

private:
	// 保持者への近さが0になり、移動距離コストが1になる基準距離
	float m_MaxReach = 10.0f;
	// ゴールとの距離による危険度が0になる距離
	float m_MaxDangerDistance = 5.0f;
	// ゴール前の危険範囲を表す半楕円の横半径。全幅はこの値の2倍
	float m_DangerHalfWidth = 3.7f;
	// 半楕円の、ゴールからピッチ内へ向かう奥行き
	float m_DangerDepth = 3.5f;
	// 危険範囲による加算の最大値。エリア評価に掛けて使用する
	float m_AreaDangerBoost = 0.3f;
	// 進路からの横ずれが、この距離以上ならカバー評価を0にする
	float m_MaxSideSlip = 1.75f;
};
