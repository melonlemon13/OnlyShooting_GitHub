#include "ObjectManager.h"
#include <utility>	// std::moveを使用するため
#include <algorithm>	// std::remove_ifを使用するため

void ObjectManager::Initialize()
{
	FlushSpawnQueue();
}

void ObjectManager::Update(uint64_t delta)
{
	// 現在管理しているGameObjectを順番に更新する
	for (std::unique_ptr<GameObject>& object : m_ActiveObjects)
	{
		// nullptrの場合は処理しない
		if (object == nullptr)
		{
			continue;
		}

		// 削除予約済みの場合は更新しない
		if (object->IsDestroyed())
		{
			continue;
		}

		// 非アクティブの場合は更新しない
		if (!object->IsActive())
		{
			continue;
		}

		// GameObject固有の更新処理を呼ぶ
		object->Update(delta);
	}

	// 更新中に削除予約されたGameObjectを削除する
	RemoveDestroyedObjects();

	// 更新中に生成予約されたGameObjectを正式に追加する
	FlushSpawnQueue();
}

void ObjectManager::Draw(uint64_t delta)
{
	// 現在管理しているGameObjectを順番に描画する
	for (std::unique_ptr<GameObject>& object : m_ActiveObjects)
	{
		// nullptrの場合は処理しない
		if (object == nullptr)
		{
			continue;
		}

		// 削除予約済みの場合は描画しない
		if (object->IsDestroyed())
		{
			continue;
		}

		// 非アクティブの場合は描画しない
		if (!object->IsActive())
		{
			continue;
		}

		// GameObject固有の描画処理を呼ぶ
		object->Draw(delta);
	}
}

void ObjectManager::DrawLate(uint64_t delta)
{
	// ステージ描画の後に、半透明エフェクトなどを描きたいGameObjectの遅延描画を順番に呼ぶ
	for (std::unique_ptr<GameObject>& object : m_ActiveObjects)
	{
		// nullptr・削除予約済み・非アクティブは、Draw()と同じく処理しない
		if (object == nullptr || object->IsDestroyed() || !object->IsActive())
		{
			continue;
		}

		object->DrawLate(delta);
	}
}

void ObjectManager::DrawViewModel(uint64_t delta)
{
	// 一人称の腕・銃などを描きたいGameObjectのビューモデル描画を順番に呼ぶ
	for (std::unique_ptr<GameObject>& object : m_ActiveObjects)
	{
		// nullptr・削除予約済み・非アクティブは、Draw()と同じく処理しない
		if (object == nullptr || object->IsDestroyed() || !object->IsActive())
		{
			continue;
		}

		object->DrawViewModel(delta);
	}
}

void ObjectManager::Finalize()
{
	// 初期化済みのGameObjectを順番に終了させる
	for (std::unique_ptr<GameObject>& object : m_ActiveObjects)
	{
		// nullptrの場合は処理しない
		if (object == nullptr)
		{
			continue;
		}

		// GameObject固有の終了処理を呼ぶ
		object->Finalize();
	}

	// 初期化済みのGameObjectをすべて破棄する
	m_ActiveObjects.clear();

	// 生成待ちのGameObjectは未初期化なので、
	// Finalizeを呼ばずにそのまま破棄する
	m_SpawnQueue.clear();
}

void ObjectManager::FlushSpawnQueue()
{
	// 現在の生成待ち一覧だけを、一時的な一覧へ移す
	// Initialize中にAddObjectされても、今回のループへ影響させない
	std::vector<std::unique_ptr<GameObject>> spawnObjects;
	spawnObjects.swap(m_SpawnQueue);
	// m_SpawnQueueを直接ループすると、内部のメモリ配置が変わり、ループ中の参照が無効になる可能性がある

	// 生成待ちのGameObjectを順番に初期化する
	for (std::unique_ptr<GameObject>& object : spawnObjects)
	{
		// nullptrの場合は処理しない
		if (object == nullptr)
		{
			continue;
		}

		// GameObject固有の初期化処理を呼ぶ
		object->Initialize();

		// 初期化中に削除要求された場合は、管理対象へ追加しない
		if (object->IsDestroyed())
		{
			object->Finalize();
			continue;
		}

		// 初期化が完了したGameObjectを、現在動いている一覧へ移す
		m_ActiveObjects.push_back(std::move(object));
	}
}

void ObjectManager::RemoveDestroyedObjects()
{
	// 削除せずに残す要素を前方へ詰め、
	// 削除対象になった範囲の先頭位置を取得する
	auto removeBegin = std::remove_if(
		m_ActiveObjects.begin(),
		m_ActiveObjects.end(),
		[](const std::unique_ptr<GameObject>& object)
		{
			// nullptrは削除対象にする
			if (object == nullptr)
			{
				return true;
			}

			// Destroyが呼ばれていないGameObjectは残す
			if (!object->IsDestroyed())
			{
				return false;
			}

			// 削除する前にGameObject固有の終了処理を呼ぶ
			object->Finalize();

			// trueを返したGameObjectを削除対象にする
			return true;
		}
	);

	// 削除対象として末尾へ移された要素を、vectorから実際に削除する
	m_ActiveObjects.erase(removeBegin, m_ActiveObjects.end());
}

GameObject* ObjectManager::AddObject(std::unique_ptr<GameObject> object)
{
	// nullptrが渡された場合は追加せず、nullptrを返す
	if (object == nullptr)
	{
		return nullptr;
	}

	// 所有権を移動する前に、GameObjectへの非所有ポインターを取得する
	GameObject* objectPtr = object.get();

	// GameObjectの所有権を生成待ちリストへ移動する
	m_SpawnQueue.push_back(std::move(object));

	// 初期設定などに使用するため、非所有ポインターを返す
	return objectPtr;
}

void ObjectManager::DestroyIf(const std::function<bool(const GameObject&)>& predicate)
{
	for (std::vector<std::unique_ptr<GameObject>>* list : { &m_ActiveObjects, &m_SpawnQueue })
	{
		for (std::unique_ptr<GameObject>& object : *list)
		{
			if (object != nullptr && predicate(*object))
			{
				object->Destroy();
			}
		}
	}
}

std::size_t ObjectManager::GetObjectCount() const
{
	// 現在正式に管理しているGameObjectの数を返す
	return m_ActiveObjects.size();
}