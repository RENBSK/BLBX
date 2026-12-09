#pragma once

#include "Soccer/AI/Modules/Evaluation/DefenceEval.h"

#include <vector>
#include <memory>

class BlackBoard;
class SoccerPlayer;
class PrimitiveRenderer;

/**
 * @brief チーム全体の攻守状態を、各選手の担当を決める。
 * @details 担当情報を各チームのブラックボードへ登録する。
 *			個々の移動要求は各Moduleが作成する。
 */
class Meta
{
public:
	/**
	 * @brief 試合状況に合わせて、両チームの状態と担当を更新する。
	 * @param sharedBB 全チームで共有する試合情報
	 * @param allyTeamBB 味方チームの判断結果を登録するブラックボード。
	 * @param enemyTeamBB 敵チームの判断結果を登録するブラックボード。
	 * @param players 全選手の一覧
	 * @param elapsedTime 前フレームからの経過時間
	 */
	void Update(
		const BlackBoard& sharedBB, 
		BlackBoard& allyTeamBB,
		BlackBoard& enemyTeamBB,
		std::vector<std::unique_ptr<SoccerPlayer>>& players,
		float elapsedTime);
	/**
	 * @brief プレス担当と、その対象を決める。
	 * @details 交代候補の継続時間を確認し、頻繁な担当変更を抑える。
	 */
	void AssignPress(
		int teamNumber,
		BlackBoard& teamBB,
		std::vector < std::unique_ptr<SoccerPlayer>>& players,
		float elapsedTime);
	/**
	 * @brief プレス担当意外から、カバー担当を決める。
	 */
	void AssignCover(
		int teamNumber,
		BlackBoard& teamBB,
		std::vector < std::unique_ptr<SoccerPlayer>>& players);
	/**
	 * @brief 攻撃時のSupport担当とWide担当を決める。
	 */
	void AssignAttack(
		int teamNumber,
		BlackBoard& teamBB,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players);
	/**
	 * @brief 各選手がマークする相手を決める。
	 * @details 担当の組み合わせごとに負担を比較し、
	 *			結果をm_markTargetsへ保存する。
	 */
	void AssignMarks(
		int teamNumber,
		const BlackBoard& teamBB,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players);
	/**
	 * @brief 保持者のいないボールを追う選手を決める。
	 */
	void AssignChase(
		int teamNumber,
		BlackBoard& teamBB,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players);
	/**
	 * @brief 試合の再開に向けて、担当情報や判断中の状態をリセットする。
	 * @param PlayerCount 全選手の人数。
	 */
	void Reset(int PlayerCount);
	/** @brief チームの状態・担当・調整項目をImGuiに表示する。 */
	void DrawImGui(const BlackBoard& allyTeamBB, const BlackBoard& enemyTeamBB);
	/** @brief 担当関係などをコート上に描画する。 */
	void DrawDebug(
		PrimitiveRenderer& renderer,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players,
		const BlackBoard& allyTeamBB,
		const BlackBoard& enemyTeamBB) const;
	/**
	 * @brief 各選手のマーク対象一覧を取得する。
	 * @return 添字が自分の選手番号、値が相手の選手番号。
	 *         -1は担当なし。
	 */
	const std::vector<int>& GetMarkTargets() const
	{
		return m_markTargets;
	}
public:
	//担当を決める際に使用する共通処理

	/**
	 * @brief 判断の基準にする選手番号を取得する。
	 * @details 保持者を優先し。不在ならパスの受け手を調べる。
	 * @return 有効な選手番号。該当しなければ-1。
	 */
	int GetReference(
		const BlackBoard& blackboard,
		const std::vector<std::unique_ptr<SoccerPlayer>>& players) const;
	/**
	 * @brief 指定したチームから、目標位置に最も近い選手を探す。
	 * @param excludeIndex 探索から除外する選手番号。-1なら指定なし。
	 * @param secondExcludeIndex 追加で除外する選手番号。-1なら指定なし。
	 * @return 見つかった選手番号。該当しなければ-1。
	 */
	int FindNearest(
		const std::vector<std::unique_ptr<SoccerPlayer>>& players,
		int TeamNumber,
		const DirectX::XMFLOAT3& targetPosition,
		int excludeIndex = -1,
		int secondExcludeIndex = -1)const;
	/**
	 * @brief 合計コストが最も小さくなる割り当てを探す。
	 * @param costs 行が担当する側、列が担当される側のコスト表。
	 *				行数と列数が等しい表を渡す。
	 * @return 各行に割り当てる列番号の一覧
	 */
	std::vector<int>FindOrder(const std::vector<std::vector<float>>& costs) const;
private:
	/**
	 * @brief プレス担当の交代候補と、その継続時間。
	 */
	struct PressAssignmentState
	{
		//次のプレス担当候補。-1なら候補なし。
		int candidateIndex = -1;
		//同じ候補が継続している時間[秒]
		float timer = 0.0f;
	};
	//チームごとのプレス担当の選手状態。添字はチーム番号
	PressAssignmentState m_pressStates[2];
	//守備の危険度と、マーク担当の負担を計算する
	DefenceEval m_defenderEval;
	// 担当の交代を確定するまでに必要な候補継続時間［秒］
	float m_PressSwitchTimer = 0.3f;
	// 添字：自分の選手番号、値：マークする相手の選手番号
	std::vector<int> m_markTargets;
	// チームごとの選手番号一覧。担当の選考とImGui表示に使用
	std::vector<int> m_markPlayers[2];
	// マーク対象を変更する際に加えるコスト。
	// 大きいほど現在の担当を維持しやすい
	float m_markSwitchCost = 0.25f;

	
};
