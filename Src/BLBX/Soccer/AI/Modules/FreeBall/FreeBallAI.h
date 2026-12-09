#pragma once

#include "Soccer/AI/Core/SoccerAIModule.h"


class FreeBallAI : public SoccerAIModule
{
public:
	void Initialize() override;

	void SubmitRequests(
		const AIContext& context,
		AIMoveResolver& resolver,
		float elapsedTime) override;

	void DrawImGui() override;

	const char* GetName() const override { return "Free Ball AI"; }
};
