#include "WeaponTestScene.h"

#include "../gameobject/player.h"
#include "../gameobject/Pistol.h"
#include "../gameobject/AssaultRifle.h"
#include "../gameobject/TargetBoard.h"
#include "../gameobject/EnemyBot.h"
#include "../system/Inputmanager.h"
#include "../Application.h"
#include "../system/StageCollider.h"
#include "../system/DebugUI.h"
#include "../system/MenuUI.h"
#include "../system/ISceneChanger.h"
#include "SceneType.h"
#include <memory>

void WeaponTestScene::OnInitialize()
{
	// ---- ステージの当たり判定を登録する（弾が壁・床に当たったかを調べるため）----
	// ※ 位置・サイズはOnDraw()で描いている壁・床と同じ値を使い、見た目と当たり判定がずれないようにする
	StageCollider::Clear();	// 前に別のシーンが登録した物が残っていても消す
	StageCollider::AddBox(Vector3(0.0f, 1.0f, 5.0f), Vector3(4.0f, 2.0f, 1.0f));		// 正面の壁
	StageCollider::AddBox(Vector3(0.0f, -0.1f, 0.0f), Vector3(50.0f, 0.2f, 50.0f));	// 床

	// WeaponTestSceneで使用するGameObjectの生成をここでまとめて処理する
	// FPSPlayerを生成し、このSceneのObjectManagerへ登録する
	auto player = std::make_unique<Player>();
	player->SetObjectSpawner(GetObjectSpawner());

	// AddObject()（＝Initialize()の予約）より前にAddWeapon()を呼び、確認したい武器を積んでおく
	// 最初に足した武器（ピストル）を持った状態で始まる。武器の切り替えは、調整パネルの「Weapon」で行う
	// 別の武器を確認したい時は、ここへ足す（SMG/Shotgun など）
	player->AddWeapon(std::make_unique<Pistol>());
	player->AddWeapon(std::make_unique<AssaultRifle>());

	m_Player = player.get();
	AddObject(std::move(player));

	// 的を、正面の壁の右隣に1枚置く（壁はx=-2〜2、的の幅は約1.3mなので、重ならない位置）
	// ※ 今は見た目だけ。弾との当たり判定は、次のステップで作る
	auto targetBoard = std::make_unique<TargetBoard>();
	targetBoard->SetPosition(Vector3(3.5f, 0.0f, 5.0f));	// 足元の位置（y=0は床の高さ。板の下端が床に接する）
	AddObject(std::move(targetBoard));

	// 敵（EnemyBot）を、壁の左手前に1体置く
	SpawnEnemyBot();

	// ポーズと、終了の確認の描画（ImGui の描画の枠の中でしか描けないため、ここに登録する。
	// 照準などより手前に出すため、最前面の表示関数として登録する。訓練場と同じ）
	DebugUI::RedistOverlayFunction([this]()
		{
			m_PauseMenu.Draw();
			m_QuitConfirm.Draw();
		});
}

void WeaponTestScene::OpenPauseMenu()
{
	const char* items[3] = { MenuUI::TEXT_PAUSE_RESUME, MenuUI::TEXT_PAUSE_TO_TITLE, MenuUI::TEXT_PAUSE_QUIT };
	m_PauseMenu.Open(PopupMenu::Layout::Column, MenuUI::TEXT_PAUSE_HEADING, items, 3, MenuUI::TEXT_PAUSE_HINT);
	SetWorldPaused(true);
}

void WeaponTestScene::SpawnEnemyBot()
{
	auto enemy = std::make_unique<EnemyBot>();
	enemy->SetPosition(Vector3(ENEMY_SPAWN_X, 0.0f, ENEMY_SPAWN_Z));	// y=0は床の高さ（足元）
	AddObject(std::move(enemy));
}

void WeaponTestScene::OnUpdate(uint64_t delta)
{
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// ※ Shift+ESC は、どのシーンからでもタイトルへ戻る開発用の操作（SceneManager）なので、Shift を押している間の ESC は、ポーズには使わない
	CInputManager& input = CInputManager::GetInstance();
	const bool isShiftHeld = input.IsKeyPressed(DIK_LSHIFT) || input.IsKeyPressed(DIK_RSHIFT);
	const bool escTriggered = input.IsKeyTriggered(DIK_ESCAPE) && !isShiftHeld;

	// ---- 終了の確認（ポーズの上に出る）----
	if (m_QuitConfirm.IsOpen())
	{
		const int choice = m_QuitConfirm.TakeChoice();
		if (choice == 1)	// はい
		{
			Application::RequestQuit();
		}
		else if (choice == 0 || escTriggered)	// いいえ、または ESC：ポーズへ戻る
		{
			m_QuitConfirm.Close();
			OpenPauseMenu();
		}
		return;
	}

	// ---- ポーズ ----
	if (m_PauseMenu.IsOpen())
	{
		const int choice = m_PauseMenu.TakeChoice();
		if (choice == 0 || (choice < 0 && escTriggered))	// 再開（ESC でも）
		{
			m_PauseMenu.Close();
			SetWorldPaused(false);
			if (m_Player != nullptr)
			{
				m_Player->SuppressFireOnce();	// メニューを操作した時のクリックが、発射にならないように
			}
		}
		else if (choice == 1)	// タイトルへ（場面を移る間も、世界は、止めたまま）
		{
			m_PauseMenu.Close();
			GetISceneChanger()->ChangeScene(SceneType::Title);
		}
		else if (choice == 2)	// ゲームを終了（確認を出す）
		{
			m_PauseMenu.Close();
			const char* items[2] = { MenuUI::TEXT_QUIT_NO, MenuUI::TEXT_QUIT_YES };
			m_QuitConfirm.Open(PopupMenu::Layout::CenterDialog, MenuUI::TEXT_QUIT_CONFIRM, items, 2, MenuUI::TEXT_QUIT_HINT);
		}
		return;
	}

	// 場面を移っている途中（ポーズから「タイトルへ」を選んだあと）は、世界を止めたまま
	if (IsWorldPaused())
	{
		return;
	}

	// ---- ESC でポーズを開く（このフレームの残りの処理は、次に再開した時から）----
	if (escTriggered)
	{
		OpenPauseMenu();
		return;
	}

	// ---- 敵が撃破されて居なくなっていたら、一定時間後に同じ位置へ出し直す ----
	if (EnemyBot::GetEnemyCount() == 0)
	{
		m_EnemyRespawnTimer += deltaSeconds;
		if (m_EnemyRespawnTimer >= ENEMY_RESPAWN_DELAY)
		{
			SpawnEnemyBot();
			m_EnemyRespawnTimer = 0.0f;
		}
	}
	else
	{
		m_EnemyRespawnTimer = 0.0f;
	}

	Player* player = Player::GetInstance();
	if (player == nullptr)
	{
		return;
	}

	// ---- F1 で検証カメラのON/OFFを切り替える ----
	if (input.IsKeyTriggered(DIK_F1))
	{
		m_InspectMode = !m_InspectMode;
		player->SetInspectMode(m_InspectMode);

		if (m_InspectMode)
		{
			// 注視点をビューモデルのだいたいの位置（目の前方0.3m）に置き、角度・距離は初期へ
			FPSCamera& cam = player->GetCamera();
			m_InspectCamera.SetPivot(cam.GetEyePosition() + cam.GetForward() * 0.3f);
			m_InspectCamera.Reset();
		}
		else
		{
			player->GetCamera().ClearRenderOverride();
		}
	}

	// ---- 検証カメラON中の操作 ----
	if (m_InspectMode)
	{
		FPSCamera& cam = player->GetCamera();

		// 注視点は毎フレーム更新（プレイヤー視点は凍結されているので実質固定）
		m_InspectCamera.SetPivot(cam.GetEyePosition() + cam.GetForward() * 0.3f);

		// ALT長押し中（カーソル操作優先）は周回しない
		float dYaw = 0.0f, dPitch = 0.0f, dZoom = 0.0f;
		if (!Application::IsDebugCursorVisible())
		{
			dYaw   = static_cast<float>(input.GetMouseDeltaX()) * 0.005f;
			dPitch = static_cast<float>(input.GetMouseDeltaY()) * 0.005f;
			dZoom  = static_cast<float>(input.GetMouseDeltaZ()) * 0.0005f;	// ホイール1ノッチ=120
		}

		if (input.IsKeyTriggered(DIK_R))
		{
			m_InspectCamera.Reset();
		}

		m_InspectCamera.Update(dYaw, dPitch, dZoom);

		// FPSCamera の描画行列を周回カメラのものに差し替える（GetForward等は据え置き）
		cam.SetRenderOverride(m_InspectCamera.GetViewMatrix(), m_InspectCamera.GetProjMatrix());
	}
}

void WeaponTestScene::OnDraw(uint64_t delta)
{
	// 現時点ではdeltaを使用しない
	(void)delta;

	// ---- 着弾位置の目安用：壁を描画する ----
	SRT wallSrt{};
	wallSrt.pos = Vector3(0.0f, 1.0f, 5.0f);
	m_wallBox.Draw(wallSrt, Color(0.6f, 0.6f, 0.6f, 1.0f));

	// ---- 着弾位置の目安用：床を描画する ----
	SRT floorSrt{};
	floorSrt.pos = Vector3(0.0f, -0.1f, 0.0f);	// PlayerのGROUND_Y(0.0f)のやや下
	m_floorBox.Draw(floorSrt, Color(0.3f, 0.5f, 0.3f, 1.0f));
}

void WeaponTestScene::OnFinalize()
{
	// このシーンで登録したステージの当たり判定（三角形）を消す
	StageCollider::Clear();

	// 検証カメラONのままシーンを抜けた場合に備えて、描画差し替えを戻す
	if (Player* player = Player::GetInstance())
	{
		player->SetInspectMode(false);
		player->GetCamera().ClearRenderOverride();
	}
}