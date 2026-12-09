#include "MoveCandidates.h"
#include <cmath>

void MoveCandidates::MakeMoveCandidates(
	const DirectX::XMFLOAT3 playerPos,
	PitchBounds pitchBounds,
	float cellSize, 
	float searchRange, 
	std::vector<DirectX::XMFLOAT3>& outCandidates)
{
	//横幅
	const float pitchWidth = pitchBounds.maxX - pitchBounds.minX;
	//縦幅
	const float pitchDepth = pitchBounds.maxZ - pitchBounds.minZ;
	//横のマスの数
	int columnCount = static_cast<int>(std::ceil(pitchWidth / cellSize));
	//縦のマスの数
	int rowCount = static_cast<int>(std::ceil(pitchDepth / cellSize));
	//実際の一マスの横幅と奥行き
	const float cellWidth = pitchWidth / columnCount;
	const float cellDepth = pitchDepth / rowCount;
	//選手がいるマスを検索
	const int playerColumn =static_cast<int>((playerPos.x - pitchBounds.minX) / cellWidth);
	const int playerRow =static_cast<int>((playerPos.z - pitchBounds.minZ) / cellDepth);
	//何マス拾うか
	const int columnRadius = static_cast<int>(searchRange / cellWidth);
	const int rowRadius = static_cast<int>(searchRange / cellDepth);
	// 選手の列を基準に、左右へ columnRadius マスずつ探索する。
	// コートの左端・右端を超えないように範囲を収める。
	const int firsrColumn = std::max(0, playerColumn - columnRadius);
	const int lastColumn = std::min(columnCount - 1, playerColumn + columnRadius);
	// 選手の行を基準に、前後へ rowRadius マスずつ探索する。
	// コートの手前・奥を超えないように範囲を収める。
	const int firstRow = std::max(0, playerRow - rowRadius);
	const int lastRow = std::min(rowCount - 1, playerRow + rowRadius);

	outCandidates.clear();

	//中心座標の計算
	for (int column = firsrColumn; column <= lastColumn; ++column)
	{
		const float x = pitchBounds.minX + (column + 0.5f) * cellWidth;

		for (int row = firstRow; row <= lastRow; ++row)
		{
			const float z = pitchBounds.minZ + (row + 0.5f) * cellDepth;

			outCandidates.push_back({ x,playerPos.y,z });
		}
	}


}
