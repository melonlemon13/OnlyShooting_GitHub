#pragma once

#include <cstdint>
#include <memory>

#include "../gameobject/ObjectManager.h"
#include "../system/ISceneChanger.h"

// 各Sceneに共通する処理をまとめる基底クラス
class SceneBase
{
private:
	// このSceneに存在するGameObjectを管理する
	ObjectManager m_ObjectManager;

	ISceneChanger* m_changer = nullptr;
	bool m_WorldPaused = false;	// true の間は、オブジェクトを更新しない
protected:
	// OnInitialize, OnUpdate, OnDraw, OnFinalizeは、派生Sceneで必ず実装する必要がある純粋仮想関数
	// 共通処理はSceneBase側で行い、派生Scene固有の処理はこれらの関数で実装
	// 派生Scene固有の初期化処理
	virtual void OnInitialize() = 0;

	// 派生Scene固有の更新処理
	virtual void OnUpdate(uint64_t delta) = 0;

	// 派生Scene固有の、GameObjectを描く前の処理（標準は、何もしない）
	// ※ 視点（ビュー・プロジェクション行列）の設定など、「全部のオブジェクトの描画より前に、済ませておきたいこと」に使う
	virtual void OnPreDraw(uint64_t delta) { (void)delta; }

	// 派生Scene固有の描画処理
	virtual void OnDraw(uint64_t delta) = 0;

	// 派生Scene固有の終了処理
	virtual void OnFinalize() = 0;

	// このSceneの、GameObject（プレイヤー・敵・弾・エフェクトなど）の時間の倍率（標準は 1.0＝等倍。12/11 追加）
	// 1.0 より小さいと、GameObject の更新・描画に渡す時間（delta）が縮み、スローモーションになる。
	// ※ OnUpdate・OnPreDraw・OnDraw に渡す delta は、そのまま（実時間）。Scene自身の進行（演出の時刻など）は、実時間で進む
	// ※ 派生Sceneが、必要な時だけ、1.0 以外を返す（今は、タイトル画面の、弾が飛び出す瞬間だけ）
	virtual float GetTimeScale() const { return 1.0f; }

	// このSceneへGameObjectを追加する
	// ObjectManagerのAddObjectを呼ぶだけのラッパー関数
	GameObject* AddObject(std::unique_ptr<GameObject> object);

	// このSceneのGameObjectのうち、predicate が true を返す物に、削除を予約する
	void DestroyObjectsIf(const std::function<bool(const GameObject&)>& predicate) { m_ObjectManager.DestroyIf(predicate); }


private:
	// GameObject へ渡す時間（delta）に、GetTimeScale() を掛ける
	uint64_t ScaleDelta(uint64_t delta) const;

public:
	SceneBase() = default;

	// SceneBaseのポインター経由で派生Sceneを安全に破棄する
	virtual ~SceneBase() = default;

	// Scene共通の初期化処理
	void Initialize();

	// Scene共通の更新処理
	void Update(uint64_t delta);

	// Scene共通の描画処理
	void Draw(uint64_t delta);

	// Scene共通の終了処理
	void Finalize();

	// このSceneで、マウスのカーソルを表示するか
	// 標準は false（FPSのプレイ中は、視点操作のため、カーソルを隠して、ウィンドウに閉じ込める）。
	// メニュー画面など、マウスで操作する画面だけが、派生Sceneで true を返す
	virtual bool WantsMouseCursor() const { return false; }

	// 世界を止める／動かす。止めている間は、オブジェクト（プレイヤー・敵・弾・エフェクトなど）を更新しない。
	// 描画は、続く（止まった絵が、見えたまま）。ポーズ画面や、結果の表示に使う
	void SetWorldPaused(bool paused) { m_WorldPaused = paused; }
	bool IsWorldPaused() const { return m_WorldPaused; }

	// Weapon等の外部クラスに、GameObject追加専用の窓口だけを渡す
	// ※ObjectManagerそのものではなく、AddObjectしか持たないIObjectSpawnerとして渡すことで、
	//   渡した相手が「追加する」以外の操作（Update/Draw/Finalize等）をできないようにしている
	IObjectSpawner* GetObjectSpawner() { return &m_ObjectManager; }

	// Scene側からシーン遷移を依頼するための窓口をセットする
	void SetISceneChanger(ISceneChanger* changer) { m_changer = changer; }

	ISceneChanger* GetISceneChanger() { return m_changer; }
};