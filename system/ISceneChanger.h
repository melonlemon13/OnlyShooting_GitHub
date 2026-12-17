#pragma once

#include "../scene/SceneType.h"

// @class ISceneChanger
// ChangeSceneのみを公開するインターフェース

class ISceneChanger
{
public:
	virtual ~ISceneChanger() = default;

	// シーンを変更する
	virtual void ChangeScene(SceneType sceneType) = 0;
};
