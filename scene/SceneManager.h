#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "SceneBase.h"
#include "SceneType.h"

#include "../system/ISceneChanger.h"
#include "../system/StageCollider.h"
#include "../system/DebugUI.h"

// 現在のSceneを管理し、Scene変更を行うクラス
class TargetBoard;
class EnemyBot;

class SceneManager : public ISceneChanger
{
private:
	// 現在動作しているScene
	std::unique_ptr<SceneBase> m_CurrentScene;

	// 次に変更するSceneの種類
	SceneType m_NextSceneType = SceneType::Title;

	// Scene変更が予約されているか
	bool m_HasPendingSceneChange = false;

	// ---- 暗転（Scene変更の前後で、画面を暗くして、また明るくする）----
	// Scene変更を予約すると、画面が暗くなり（FadeOut）、真っ暗になった所で切り替え、明るくなる（FadeIn）
	enum class FadeState
	{
		Idle,		// 暗転していない
		FadeOut,	// 暗くなっている途中（このあと、Sceneを切り替える）
		FadeIn,		// 明るくなっている途中
	};
	FadeState m_FadeState = FadeState::Idle;
	float m_FadeTimer = 0.0f;					// 今の段階が始まってからの経過秒数
	static constexpr float FADE_OUT_SECONDS = 0.30f;	// 暗くなるまでの時間
	static constexpr float FADE_IN_SECONDS = 0.40f;	// 明るくなるまでの時間
	// 暗転の進みを、1フレームで、これ以上は進めない（Sceneの初期化が長いと、そのフレームだけ、時間が大きくなる。
	// そのまま進めると、明るくなる動きが、一瞬で終わってしまうため）
	static constexpr float FADE_MAX_STEP_SECONDS = 0.05f;

	// ---- 先に作っておいたScene（起動時のロード画面の間に、訓練場を作っておく。12/7）----
	// タイトルを出している間は、出番を待たせておく。出番が来たら、初期化をやり直さずに、そのまま切り替える。
	// ※ Sceneが共有している状態（当たり判定の三角形、デバッグ表示の関数）は、2つのSceneが同時に持つと、
	//   お互いに消し合ってしまう。そのため、待たせている間は、ここに退避しておく
	std::unique_ptr<SceneBase> m_PreparedScene;
	SceneType m_PreparedType = SceneType::Title;
	StageCollider::Snapshot m_PreparedStage;
	DebugUI::FunctionSet m_PreparedFunctions;
	std::vector<TargetBoard*> m_PreparedTargets;	// 待たせているSceneの、的の一覧（弾が当たる的の一覧は、全Sceneで共有。12/9）
	std::vector<EnemyBot*> m_PreparedEnemies;		// 待たせているSceneの、敵の一覧（同上）

	// SceneTypeに対応するSceneを生成する
	std::unique_ptr<SceneBase> CreateScene(SceneType sceneType);

	// 予約されているScene変更を反映する
	void ApplySceneChange();

	// 暗転を進める。暗くなり切った所で、予約されているScene変更を反映する
	void UpdateFade(uint64_t delta);

public:
	SceneManager() = default;
	~SceneManager() = default;

	// 最初に使用するSceneを生成・初期化する
	void Initialize(SceneType initialSceneType);

	// 指定したSceneを、今のSceneの裏で、先に生成・初期化しておく（出番まで、待たせておく）。
	// 次にそのSceneへ変更する時は、作り直さずに、これを使う。最初のSceneを初期化したあとに、1回だけ呼ぶ
	// ※ 起動時のロード画面（LoadingScreen）を出している間に呼ぶ想定。2回目以降の入場は、今まで通り、その場で作る
	void Prepare(SceneType sceneType);

	// 現在のSceneを更新し、暗転を進める（Scene変更は、暗くなり切った所で反映される）
	void Update(uint64_t delta);

	// 現在のSceneを描画する
	void Draw(uint64_t delta);

	// 現在のSceneを終了・破棄する
	void Finalize();

	// 今のSceneが、マウスのカーソルの表示を求めているか（メニュー画面など）
	bool WantsMouseCursor() const;

	// 次に変更するSceneを予約する（暗転が始まる。暗転の途中に呼ばれた場合は、無視する）
	void ChangeScene(SceneType sceneType) override;
};