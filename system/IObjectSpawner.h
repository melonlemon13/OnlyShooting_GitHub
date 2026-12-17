#pragma once

#include	<memory>

class GameObject;	// 前方宣言

/**
 * @class IObjectSpawner
 * @brief 「GameObjectを追加する」という操作だけを外部に公開するための最小インターフェース
 * @details
 *   ObjectManagerが持つUpdate/Draw/Finalize等をすべて公開してしまうと、
 *   Weaponのような「弾を生成したいだけ」のクラスにも、本来不要な操作まで
 *   できてしまう。これを避けるため、AddObjectだけを持つ最小限のインターフェースを
 *   用意し、ObjectManagerにこれを実装させる。
 *
 *   置き場所についての方針：
 *     scene/にもgameobject/にも属さない、両方から見える中立的な場所として
 *     system/に置いている（Collision・FPSCameraなど共通基盤と同じ扱い）。
 */
class IObjectSpawner
{
public:
	virtual ~IObjectSpawner() = default;

	// GameObjectを追加する
	virtual GameObject* AddObject(std::unique_ptr<GameObject> object) = 0;
};
