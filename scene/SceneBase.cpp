#include "SceneBase.h"

#include <utility> // std::moveを使用するため
#include "../system/DebugUI.h"
#include "../system/LoadingScreen.h"

void SceneBase::Initialize()
{
	// 派生Scene固有の初期化処理を呼ぶ
	// この中でGameObjectを生成予約する
	OnInitialize();

	// 起動時のロード画面のバーを進める（シーンの組み立てが終わった）
	LoadingScreen::Advance(LoadingScreen::WEIGHT_SCENE_BUILD);

	// 生成予約されたGameObjectを初期化し、
	// 正式な管理対象へ追加する
	m_ObjectManager.Initialize();
}

uint64_t SceneBase::ScaleDelta(uint64_t delta) const
{
	const float scale = GetTimeScale();
	if (scale == 1.0f)
	{
		return delta;	// 等倍（ほとんどのScene）は、そのまま
	}
	return static_cast<uint64_t>(static_cast<double>(delta) * static_cast<double>((scale > 0.0f) ? scale : 0.0f));
}

void SceneBase::Update(uint64_t delta)
{
	// 派生Scene固有の更新処理を呼ぶ
	OnUpdate(delta);

	// Scene内で管理しているGameObjectを更新する（世界を止めている間は、更新しない）
	if (!m_WorldPaused)
	{
		m_ObjectManager.Update(ScaleDelta(delta));
	}
}

void SceneBase::Draw(uint64_t delta)
{
	// 派生Scene固有の、描画の前の処理（視点の設定など）。GameObjectの描画より前に呼ぶ
	OnPreDraw(delta);

	// Scene内で管理しているGameObjectを描画する
	m_ObjectManager.Draw(ScaleDelta(delta));

	// 派生Scene固有の描画処理を呼ぶ
	// UIなどをGameObjectより後に描画する
	OnDraw(delta);

	// ステージ（OnDrawで描く床・壁など）まで描き終わった後に、半透明エフェクトを描く。
	// ※ 半透明物は奥行きを書き込まないので、ステージより先に描くと上から上書きされて見えなくなる
	m_ObjectManager.DrawLate(ScaleDelta(delta));

	// 一人称の腕・銃（ビューモデル）は、深度をクリアして描くため、半透明エフェクトのDrawLate()より後の
	// 一番最後に描く（先に描くと、エフェクトがステージとの奥行き判定をできなくなる）
	m_ObjectManager.DrawViewModel(ScaleDelta(delta));
}

void SceneBase::Finalize()
{
	// Scene内で管理しているGameObjectを終了・破棄する
	m_ObjectManager.Finalize();

	// 派生Scene固有の終了処理を呼ぶ
	OnFinalize();

	// ---- 登録済みのデバッグ表示関数をすべて解除する ----
	// GameObjectやScene自身が破棄された後、DebugUI::RedistDebugFunction()で登録した
	// ラムダ（thisをキャプチャしている）が残り続けると、次のシーンで解放済みメモリを
	// 参照するダングリングポインタになってしまうため、ここで必ずクリアする
	DebugUI::ClearDebugFunctions();
}

GameObject* SceneBase::AddObject(std::unique_ptr<GameObject> object)
{
	// GameObjectの所有権をObjectManagerへ移し、
	// 初期設定などに使うための非所有ポインターを返す
	return m_ObjectManager.AddObject(std::move(object));
}