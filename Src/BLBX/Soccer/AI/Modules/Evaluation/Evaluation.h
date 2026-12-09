#pragma once


#include <vector>
#include <memory>
#include <DirectXMath.h>

class SoccerPlayer;
class BlackBoard;

struct Evaluation
{
	// 計算の内訳
	float distance = 0.0f;
	float goalDistance = 0.0f;

	float nearScore = 0.0f;
	float nearGoal = 0.0f;
	float areaDanger = 0.0f;
	float danger = 0.0f;

	bool insideDangerArea = false;

	// リクエストに使う結果
	float utility = 0.0f;
	float urgency = 0.0f;
	float Movespeed = 0.0f;
};