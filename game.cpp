#include <cstdint>

#include "system/renderer.h"
#include "system/DebugUI.h"
#include "system/CDirectInput.h"
#include "system/Inputmanager.h"
#include "fpscontrol.h"

#include "scene/SceneManager.h"
#include "system/SoundManager.h"
#include "system/LoadingScreen.h"
#include "gameobject/EnemyBot.h"

// game.cpp内で使用するSceneManager
namespace
{
	SceneManager g_SceneManager;
}

void gameinit()
{
	// レンダラの初期化
	Renderer::Init();

	// DirectInputの初期化
	CDirectInput::GetInstance().Init(
		Application::GetHInstance(),
		Application::GetWindow(),
		Application::GetWidth(),
		Application::GetHeight()
	);

	// デバッグUIの初期化
	DebugUI::Init(
		Renderer::GetDevice(),
		Renderer::GetDeviceContext()
	);

	// ---- 起動時のロード画面（黒い背景に、中央にタイトルロゴ、右下に「Loading」の文字と進行バー）----
	// ここから、タイトルと訓練場を作り終えるまでの間、読み込みの区切りごとに、バーを進めて、画面を1枚描く（12/7）
	LoadingScreen::Begin();

	// SoundManagerの初期化
	SoundManager::Init();
	LoadingScreen::Advance(LoadingScreen::WEIGHT_SOUND);

	// Bot のモデルと動き（待機・横歩き・被弾）を、起動時にまとめて読み込んでおく（11/30）
	// ※ 前は、最初の Bot を作る時に読み込んでいたので、スコアアタックを始めるクリックの瞬間に、読み込みで固まった（Debug で約1.4秒以上）。
	//   LoadModel は、2回目からは何もしないので、シーンが Bot を作る時は、読み込みは起きない
	EnemyBot::LoadModel();
	LoadingScreen::Advance(LoadingScreen::WEIGHT_BOT_MODEL);

	// 最初のSceneとして、タイトル画面（TitleScene）を生成・初期化する（タイトル → 射撃訓練場、の順に進む）
	g_SceneManager.Initialize(SceneType::Title);

	// 射撃訓練場も、いま作っておく（タイトルの「始める」を押した時に、読み込みで長く待たされないように）
	// ※ 訓練場には、銃のモデル・的のモデルなど、一番重い読み込みが入っている。出番まで、タイトルの裏で待たせておく
	g_SceneManager.Prepare(SceneType::Training);

	// ロード画面を終える（バーを 100% にして、1枚見せてから、タイトルへ）
	LoadingScreen::End();
}

void gameupdate(uint64_t deltatime)
{
	// 入力情報を更新する
	CInputManager::GetInstance().Update();

	// ALT長押し中、または、今のSceneがカーソルを求めている間（タイトル・ポーズ中）は、マウスカーソルを表示する。
	// ※ ALTは、ImGuiパネルの操作用。
	// 表示中は Player 側で視点操作・射撃入力を無視する（Application::IsDebugCursorVisible()を見る）
	{
		CInputManager& input = CInputManager::GetInstance();
		bool altHeld = input.IsKeyPressed(DIK_LMENU) || input.IsKeyPressed(DIK_RMENU);
		Application::SetDebugCursorVisible(altHeld || g_SceneManager.WantsMouseCursor());
	}

	// SoundManagerの更新
	SoundManager::Update();

	// 現在のSceneを更新する
	g_SceneManager.Update(deltatime);
}

void gamedraw(uint64_t deltatime)
{
	// レンダリング前処理
	Renderer::Begin();

	// 現在のSceneを描画する
	g_SceneManager.Draw(deltatime);

	// デバッグUIを描画する
	DebugUI::Render();

	// レンダリング後処理
	Renderer::End();
}

void gamedispose()
{
	// SceneとScene内のGameObjectを終了・破棄する
	g_SceneManager.Finalize();

	// デバッグUIの終了処理
	DebugUI::DisposeUI();

	// SoundManagerの終了処理
	SoundManager::Finalize();

	// レンダラの終了処理
	Renderer::Dispose();
}

void gameloop()
{
	uint64_t deltaTime = 0;

	// フレームの待ち時間を計算する
	static FPS fpsRate(60);

	// 前回実行されてからの経過時間を計算する
	deltaTime = fpsRate.BeginFrame();

	// 更新処理と描画処理を呼び出す
	gameupdate(deltaTime);
	gamedraw(deltaTime);

	// 規定時間まで待機する
	fpsRate.EndFrame();
}