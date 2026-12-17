#pragma once
#include <memory>
#include <vector>
#include <cstddef>	// std::size_tを使用するため
#include <functional>
#include "GameObject.h"
#include "../system/IObjectSpawner.h"

// 各シーンで管理するGameObjectをまとめるクラス
class ObjectManager : public IObjectSpawner
{
private:

	// 現在動いているGameObject
	std::vector<std::unique_ptr<GameObject>> m_ActiveObjects;

	// これから追加するGameObject
	std::vector<std::unique_ptr<GameObject>> m_SpawnQueue;

	// 生成予約されたGameObjectを正式に追加する
	void FlushSpawnQueue();
	// 削除予約されたGameObjectを削除する
	void RemoveDestroyedObjects();

public:
	ObjectManager() = default;
	~ObjectManager() = default;

	void Initialize();
	void Update(uint64_t delta);
	void Draw(uint64_t delta);
	// 全オブジェクトのDrawLate()を呼ぶ（ステージ描画の後に呼ぶ想定。半透明エフェクト用）
	void DrawLate(uint64_t delta);
	// 全オブジェクトのDrawViewModel()を呼ぶ（DrawLate()の後、一番最後に呼ぶ想定。一人称の腕・銃用）
	void DrawViewModel(uint64_t delta);
	void Finalize();

	GameObject* AddObject(std::unique_ptr<GameObject> object) override;
	std::size_t GetObjectCount() const;

	// predicate が true を返すオブジェクトに、削除を予約する（追加待ちの物も含む）
	void DestroyIf(const std::function<bool(const GameObject&)>& predicate);
};