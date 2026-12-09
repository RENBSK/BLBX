#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "GameObject.h"

#include "Resource/Model/GltfModel.h"

class ModelObject : public GameObject
{
public:
	~ModelObject() override;

	void Finalize() override;
	void Render() override;

	GltfModel* GetModel() const
	{
		return m_model.get();
	}

	// アプリ終了時に共有モデルを解放
	static void ClearCache();

protected:
	void LoadModel(const char* filename, bool batching);

protected:
	std::shared_ptr<GltfModel> m_model;

private:
	inline static std::unordered_map<std::string,std::shared_ptr<GltfModel>> modelCache;
};