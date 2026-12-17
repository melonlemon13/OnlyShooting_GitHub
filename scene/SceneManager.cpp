#include "SceneManager.h"

#include"TitleScene.h"
#include "WeaponTestScene.h"
#include "TrainingScene.h"

#include "../system/Inputmanager.h"
#include "../system/DebugUI.h"
#include "../gameobject/TargetBoard.h"
#include "../gameobject/EnemyBot.h"

#include <algorithm>

void SceneManager::Initialize(SceneType initialSceneType)
{
	// 初期化時点ではScene変更予約を持たない
	m_HasPendingSceneChange = false;

	// 最初のSceneは、真っ暗な画面から、明るくなって始まる
	m_FadeState = FadeState::FadeIn;
	m_FadeTimer = 0.0f;
	DebugUI::SetFadeAlpha(1.0f);

	// 指定されたSceneを生成し、現在のSceneとして所有する
	m_CurrentScene = CreateScene(initialSceneType);

	// Sceneの生成に失敗した場合は初期化しない
	if (m_CurrentScene == nullptr)
	{
		return;
	}

	// 生成したSceneの初期化処理を呼ぶ
	m_CurrentScene->SetISceneChanger(this);
	m_CurrentScene->Initialize();
}

void SceneManager::Prepare(SceneType sceneType)
{
	// 今のSceneが無い時や、すでに待たせている時は、何もしない
	if (m_CurrentScene == nullptr || m_PreparedScene != nullptr)
	{
		return;
	}

	std::unique_ptr<SceneBase> scene = CreateScene(sceneType);
	if (scene == nullptr)
	{
		return;
	}

	// 今のScene（タイトル）が共有の状態を持っているので、いったん取り出して、空にしてから、新しいSceneを初期化する
	StageCollider::Snapshot currentStage = StageCollider::Take();
	DebugUI::FunctionSet currentFunctions = DebugUI::TakeFunctions();
	std::vector<TargetBoard*> currentTargets = TargetBoard::TakeTargets();
	std::vector<EnemyBot*> currentEnemies = EnemyBot::TakeEnemies();

	scene->SetISceneChanger(this);
	scene->Initialize();

	// 新しいSceneの共有の状態を、取り出して退避し、今のSceneのものを戻す
	m_PreparedStage = StageCollider::Take();
	m_PreparedFunctions = DebugUI::TakeFunctions();
	m_PreparedTargets = TargetBoard::TakeTargets();
	m_PreparedEnemies = EnemyBot::TakeEnemies();
	StageCollider::Put(std::move(currentStage));
	DebugUI::PutFunctions(std::move(currentFunctions));
	TargetBoard::PutTargets(std::move(currentTargets));
	EnemyBot::PutEnemies(std::move(currentEnemies));

	m_PreparedScene = std::move(scene);
	m_PreparedType = sceneType;
}

void SceneManager::Update(uint64_t delta)
{
	// ---- デバッグ用：Shift+ESCでどのSceneからでもタイトルに戻れるようにする ----
	CInputManager& input = CInputManager::GetInstance();
	bool isShiftHeld = input.IsKeyPressed(DIK_LSHIFT) || input.IsKeyPressed(DIK_RSHIFT);
	if (isShiftHeld && input.IsKeyTriggered(DIK_ESCAPE))
	{
		ChangeScene(SceneType::Title);
	}

	// 現在のSceneが存在する場合は更新する
	if (m_CurrentScene != nullptr)
	{
		m_CurrentScene->Update(delta);
	}

	// 暗転を進める（Scene変更の予約があれば、暗くなり切った所で反映する）
	UpdateFade(delta);
}

void SceneManager::Draw(uint64_t delta)
{
	// 現在のSceneが存在しない場合は描画しない
	if (m_CurrentScene == nullptr)
	{
		return;
	}

	// 現在のSceneの描画処理を呼ぶ
	m_CurrentScene->Draw(delta);
}

void SceneManager::Finalize()
{
	// 現在のSceneが存在する場合は終了処理を呼ぶ
	if (m_CurrentScene != nullptr)
	{
		m_CurrentScene->Finalize();
	}

	// Sceneの所有権を破棄し、Scene本体を削除する
	m_CurrentScene.reset();

	// 先に作って待たせていたSceneがあれば、それも終わらせる
	// ※ 終了処理は、共有の状態（当たり判定・デバッグ表示）を消すので、待たせていた状態を戻してから呼ぶ（今のSceneは、もう終わっている）
	if (m_PreparedScene != nullptr)
	{
		StageCollider::Put(std::move(m_PreparedStage));
		DebugUI::PutFunctions(std::move(m_PreparedFunctions));
		TargetBoard::PutTargets(std::move(m_PreparedTargets));
		EnemyBot::PutEnemies(std::move(m_PreparedEnemies));
		m_PreparedScene->Finalize();
		m_PreparedScene.reset();
	}

	// 残っているScene変更予約を解除する
	m_HasPendingSceneChange = false;
}

void SceneManager::ChangeScene(SceneType sceneType)
{
	// 暗転の途中は、受け付けない（画面が暗くなっている間・明るくなっている間の、連打や二重の指示を防ぐ）
	if (m_FadeState != FadeState::Idle)
	{
		return;
	}

	// 次に変更するSceneの種類を保存する
	m_NextSceneType = sceneType;

	// Scene変更が予約されている状態にする
	m_HasPendingSceneChange = true;

	// 画面を暗くし始める（真っ暗になった所で、UpdateFade が、Sceneを切り替える）
	m_FadeState = FadeState::FadeOut;
	m_FadeTimer = 0.0f;
}

bool SceneManager::WantsMouseCursor() const
{
	return m_CurrentScene != nullptr && m_CurrentScene->WantsMouseCursor();
}

void SceneManager::UpdateFade(uint64_t delta)
{
	// 1フレームの進みは、上限を決めておく（長い読み込みの直後のフレームで、一気に進まないように）
	const float step = (std::min)(static_cast<float>(delta) / 1000000.0f, FADE_MAX_STEP_SECONDS);

	// 動きが、始めと終わりでゆるやかになるように、0〜1の値を、なめらかにする
	auto smooth = [](float t)
	{
		t = (std::max)(0.0f, (std::min)(1.0f, t));
		return t * t * (3.0f - 2.0f * t);
	};

	switch (m_FadeState)
	{
	case FadeState::Idle:
		// 予約が無い時は、何もしない
		break;

	case FadeState::FadeOut:
		m_FadeTimer += step;
		if (m_FadeTimer >= FADE_OUT_SECONDS)
		{
			// 真っ暗になった。ここで切り替える（長い初期化が入っても、黒い画面のまま）
			ApplySceneChange();
			m_FadeState = FadeState::FadeIn;
			m_FadeTimer = 0.0f;
			DebugUI::SetFadeAlpha(1.0f);
		}
		else
		{
			DebugUI::SetFadeAlpha(smooth(m_FadeTimer / FADE_OUT_SECONDS));
		}
		break;

	case FadeState::FadeIn:
		m_FadeTimer += step;
		if (m_FadeTimer >= FADE_IN_SECONDS)
		{
			m_FadeState = FadeState::Idle;
			DebugUI::SetFadeAlpha(0.0f);
		}
		else
		{
			DebugUI::SetFadeAlpha(1.0f - smooth(m_FadeTimer / FADE_IN_SECONDS));
		}
		break;
	}
}

std::unique_ptr<SceneBase> SceneManager::CreateScene(SceneType sceneType)
{
	// SceneTypeに対応するSceneを生成する
	switch (sceneType)
	{
	case SceneType::Title:
		// タイトル画面用のTitleSceneを生成する
		return std::make_unique<TitleScene>();
	case SceneType::WeaponTest:
		// 武器のオフセット・反動・拡散を確認するためのWeaponTestScene
		return std::make_unique<WeaponTestScene>();

	case SceneType::Training:
		// 射撃訓練場のTrainingScene
		return std::make_unique<TrainingScene>();

	default:
		// 対応していないSceneTypeの場合は生成しない
		return nullptr;
	}
}

void SceneManager::ApplySceneChange()
{
	// Scene変更が予約されていない場合は何もしない
	if (!m_HasPendingSceneChange)
	{
		return;
	}

	// 先に作って待たせていたSceneが、次のSceneなら、それを使う（作り直さない）
	const bool usePrepared = (m_PreparedScene != nullptr && m_PreparedType == m_NextSceneType);

	// 予約されている種類に対応した新しいSceneを生成する
	std::unique_ptr<SceneBase> nextScene = usePrepared ? std::move(m_PreparedScene) : CreateScene(m_NextSceneType);

	// Sceneの生成に失敗した場合は、現在のSceneを残す
	if (nextScene == nullptr)
	{
		// 失敗したScene変更予約を解除する
		m_HasPendingSceneChange = false;
		return;
	}

	// 現在のSceneが存在する場合は終了処理を呼ぶ
	if (m_CurrentScene != nullptr)
	{
		m_CurrentScene->Finalize();
	}

	// 新しいSceneへ所有権を移し、古いSceneを破棄する
	m_CurrentScene = std::move(nextScene);

	// 新しいSceneにシーン変更の窓口を設定する
	m_CurrentScene->SetISceneChanger(this);

	if (usePrepared)
	{
		// 待たせていたSceneは、初期化済み。退避していた共有の状態を戻すだけで、すぐ使える
		// ※ 前のScene（Finalize済み）が、共有の状態を消し終わっているので、戻すのはこの順
		StageCollider::Put(std::move(m_PreparedStage));
		DebugUI::PutFunctions(std::move(m_PreparedFunctions));
		TargetBoard::PutTargets(std::move(m_PreparedTargets));
		EnemyBot::PutEnemies(std::move(m_PreparedEnemies));
		m_PreparedStage = StageCollider::Snapshot();
		m_PreparedFunctions = DebugUI::FunctionSet();
		m_PreparedTargets.clear();
		m_PreparedEnemies.clear();
	}
	else
	{
		// 新しく設定したSceneを初期化する
		m_CurrentScene->Initialize();
	}

	// Scene変更の反映が完了したため予約を解除する
	m_HasPendingSceneChange = false;
}