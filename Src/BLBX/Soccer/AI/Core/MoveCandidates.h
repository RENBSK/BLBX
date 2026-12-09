#pragma once

#include "Soccer/Ball/PitchBounds.h"

#include <DirectXMath.h>
#include <vector>

class MoveCandidates
{
public:
	/**
	 * @brief 選手がいるマスと、その周囲のマスの中心を移動候補として出す。
	 * @param playerPos 探索の基準になる選手の位置。候補の高さにも使う。
	 * @param pitchBounds マスを作るコートのX・Z範囲
	 * @param cellSize マスの一辺の目安。実際の幅と奥行きはコートの範囲に合わせる。
	 * @param searchRange 基準のマスからX・Z方向それぞれ片側に探索する距離
	 * @param outCandidates 前回の候補を消して、今回の候補座標を格納する。
	 */
	void MakeMoveCandidates(
		const DirectX::XMFLOAT3 playerPos,
		PitchBounds pitchBounds,
		float cellSize,
		float searchRange,
		std::vector<DirectX::XMFLOAT3>& outCandidates);

};
