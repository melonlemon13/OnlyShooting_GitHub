#include "TrainingScene.h"

#include "SceneType.h"
#include "../system/ISceneChanger.h"
#include "../system/Inputmanager.h"
#include "../system/DebugUI.h"
#include "../system/StageCollider.h"
#include "../system/HUD.h"
#include "../system/MenuUI.h"
#include "../Application.h"
#include "../gameobject/player.h"
#include "../gameobject/EnemyBot.h"
#include "../gameobject/TargetBoard.h"
#include "../gameobject/Pistol.h"
#include "../gameobject/AssaultRifle.h"
#include "../gameobject/Bullet.h"
#include "../gameobject/BulletTracer.h"
#include "../gameobject/BulletDecal.h"
#include "../gameobject/ImpactEffect.h"
#include "../gameobject/BloodSplatter.h"
#include "../gameobject/EnemyHealthBar.h"
#include "../gameobject/ChallengeTuning.h"
#include "../system/imGui/ImGuizmo.h"

#include <memory>

namespace
{
	// 的・Botの置き場所（X, Z。足元）
	struct Place
	{
		float x;
		float z;
	};

	// 的の位置（Z）：射線（Z = -11.5）から、30m の線の上（Z = 18.5）。床の「30m」の線と、的の位置を、合わせる（11/24）
	//   ※ 射線の位置は、TrainingScene.h の SHOOTING_LINE_Z。OnInitialize の static_assert で、合っているかを確かめている
	constexpr float TARGET_LINE_Z = 18.5f;

	// 地面の的：真ん中の列の2枚（中央の Bot の左右）。奥の列（30m の線の上）は、下の台の上の的
	//   ユーザーの配置の絵（12/7）から測った位置
	constexpr Place TARGET_PLACES[] =
	{
		{ -8.0f, 13.0f },
		{  9.0f, 13.0f },
	};

	// 台の上の的：奥の列。台の位置（X, Z）と、高さ（床から、台の上面まで）。同じ列（Z = 30m の線の上）の、外側。外側ほど、高い
	// 位置は、ユーザーの絵（12/7）から測った値（左右は、少しずれている）。的は、台の中心の上に置く。的は、全部、同じ向き（南向き）のまま
	// ※ スタート地点から、正面を向いたまま、視野（縦90°、横は約106°）に、全部の的が入る範囲に、おさめている（一番外側は、正面から約46°）
	struct PlatformPlace
	{
		float x;
		float z;
		float height;
	};
	constexpr PlatformPlace PLATFORM_PLACES[] =
	{
		{ -17.0f, TARGET_LINE_Z, 1.5f },
		{  18.0f, TARGET_LINE_Z, 1.5f },
		{ -24.0f, TARGET_LINE_Z, 3.0f },
		{  23.0f, TARGET_LINE_Z, 3.0f },
		{ -32.0f, TARGET_LINE_Z, 5.0f },
		{  27.0f, TARGET_LINE_Z, 5.0f },
	};

	// Bot：左右の2体は、左右にストレイフする（動く幅・速さは、調整パネルの「Bot」）。中央の1体は、動かない
	//   位置は、ユーザーの絵（12/7）から測った値
	struct BotPlace
	{
		float x;
		float z;
		bool strafe;
	};
	constexpr BotPlace BOT_PLACES[] =
	{
		{ -27.0f,  8.0f, true },
		{   0.0f, 13.0f, false },
		{  22.0f,  8.0f, true },
	};
}

void TrainingScene::BotSlot::AddKillCount()
{
	owner->OnBotKilled(index);
}

void TrainingScene::OnInitialize()
{
	// 的の位置は、射線から30m（床の「30m」の線の上）であること
	static_assert(TARGET_LINE_Z == SHOOTING_LINE_Z + 30.0f, "的の列は、射線から30mの所に置く（床の30mの線と、合わせる）");

	// ---- ステージ（荒野の広場。横長の長方形）----
	m_Stage.Initialize(STAGE_HALF_WIDTH, STAGE_HALF_DEPTH);
	m_Stage.SetWallTexture("assets/stage/range_wall.png");	// 壁と台は、コンクリート（施設）
	m_Stage.SetEnclosed(true);								// 天井を張って、完全に囲う（11/24）

	// ---- 訓練施設の見た目（床の舗装・壁の帯と継ぎ目・射線と距離の線）----
	m_Facility.Initialize(STAGE_HALF_WIDTH, STAGE_HALF_DEPTH, ArenaStage::WALL_HEIGHT, true, SHOOTING_LINE_Z, true);

	// ---- 台（的を乗せるコンクリートの箱）と、上面の縁のオレンジの線 ----
	for (const PlatformPlace& place : PLATFORM_PLACES)
	{
		m_Stage.AddPlatform(place.x, place.z, PLATFORM_SIZE, PLATFORM_SIZE, place.height, GROUP_PRACTICE);
		m_Facility.AddPlatformTrim(place.x, place.z, PLATFORM_SIZE, PLATFORM_SIZE, place.height, GROUP_PRACTICE);
	}

	// ---- 左の壁ぎわ：フリックチャレンジの的の台と、始める・やめる台（同じ台）----
	// ※ 下で Player に障害物を渡すより前に置くこと
	m_Scout.BuildPlatforms(m_Stage, m_Facility, GROUP_SCOUT);
	m_Scout.BuildTable(m_Stage, m_Facility, GROUP_ALWAYS);	// 台は、いつも出す（チャレンジ中も、同じ台でやめる）

	// ---- 右の手前：動く的の台（今は台だけ。銃も置かず、E を押しても何も起きない）----
	{
		const Vector3 front(-1.0f, 0.0f, 0.0f);	// 台の正面は、中央（-X）を向く
		m_Stage.AddPlatform(MOVING_TABLE_X, MOVING_TABLE_Z, Challenge::GetTableSizeX(front), Challenge::GetTableSizeZ(front), Challenge::GetTableHeight(), GROUP_ALWAYS);
		m_Facility.AddPlatformTrim(MOVING_TABLE_X, MOVING_TABLE_Z, Challenge::GetTableSizeX(front), Challenge::GetTableSizeZ(front), Challenge::GetTableHeight(), GROUP_ALWAYS);
	}
	m_Stage.SetGroupVisible(GROUP_SCOUT, false);		// 的の台は、始めるまで出さない
	m_Facility.SetGroupVisible(GROUP_SCOUT, false);

	// ---- 画面上部の表示：撃った数・命中率・ヘッドショット率 ----
	// ※ ImGui::Begin()はDebugUI::Render()内のNewFrame()〜Render()の区間でのみ呼べるため、ここに登録する
	//   （このラムダはSceneBase::Finalize()でシーン終了時に解除される）
	// ポーズと、終了の確認の描画（ImGui の描画の枠の中でしか描けないため、ここに登録する。
	// プレイヤーの照準などより手前に出すため、最前面の表示関数として登録する）
	DebugUI::RedistOverlayFunction([this]()
		{
			m_Scout.DrawResult();
			m_PauseMenu.Draw();
			m_QuitConfirm.Draw();
		});

	DebugUI::RedistDebugFunction([this]()
		{
#ifdef ENABLE_DEBUG_UI
			DrawTableGizmo();	// 調整用：台を、ギズモで動かす
#endif
			// チャレンジの案内と、残り時間・点数。始めている間は、下の命中率などの表示と入れ替える
			m_Scout.DrawHud();
			if (m_Scout.IsActive())
			{
				return;
			}

			ImGuiIO& io = ImGui::GetIO();

			ImGuiWindowFlags flags =
				ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
				ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
				ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoInputs |
				ImGuiWindowFlags_AlwaysAutoResize;

			ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, 20.0f), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
			ImGui::SetNextWindowBgAlpha(0.35f);

			ImGui::Begin("TrainingScene UI", nullptr, flags);

			if (m_Player != nullptr)
			{
				const HUD& hud = m_Player->GetHUD();
				ImGui::SetWindowFontScale(1.5f);
				ImGui::Text("射撃数: %d    命中率: %.1f%%    ヘッドショット率: %.1f%%",
					hud.GetShotsFired(), hud.GetAccuracy(), hud.GetHeadshotAccuracy());
				ImGui::SetWindowFontScale(1.0f);
			}

			ImGui::End();
		});

	// ---- 的 ----
	for (const Place& place : TARGET_PLACES)
	{
		auto target = std::make_unique<TargetBoard>();
		target->SetPosition(Vector3(place.x, 0.0f, place.z));
		m_PracticeTargets.push_back(target.get());
		AddObject(std::move(target));
	}

	// ---- 台の上の的：台の上面の高さに、足元を合わせる ----
	for (const PlatformPlace& place : PLATFORM_PLACES)
	{
		auto target = std::make_unique<TargetBoard>();
		target->SetPosition(Vector3(place.x, place.height, place.z));
		m_PracticeTargets.push_back(target.get());
		AddObject(std::move(target));
	}

	// ---- フリックチャレンジの的 ----
	for (const ScoutChallenge::TargetPlace& place : m_Scout.GetTargetPlaces())
	{
		auto target = std::make_unique<TargetBoard>();
		SRT srt = target->GetSRT();
		srt.pos = Vector3(place.x, place.height, place.z);
		srt.rot.y = place.yaw;	// 立つ位置の方を向く
		target->SetSRT(srt);
		m_Scout.AddTarget(target.get());
		AddObject(std::move(target));
	}

	// ---- Bot（動かない）：置き場所を決めて、1体ずつ出す ----
	for (int i = 0; i < BOT_COUNT; ++i)
	{
		BotSlot& slot = m_BotSlots[i];
		slot.owner = this;
		slot.index = i;
		slot.x = BOT_PLACES[i].x;
		slot.z = BOT_PLACES[i].z;
		slot.strafe = BOT_PLACES[i].strafe;
		SpawnBot(i);
	}

	// ---- プレイヤー ----
	auto player = std::make_unique<Player>();
	player->SetObjectSpawner(GetObjectSpawner());

	// 歩ける範囲を、広場の大きさに合わせ、台は通り抜けないようにして、広場の南の端から始める
	player->SetMovementBounds(m_Stage.GetHalfWidth(), m_Stage.GetHalfDepth());
	player->SetObstacles(m_Stage.GetObstacles());
	player->SetSpawnPosition(Vector3(0.0f, PLAYER_SPAWN_HEIGHT, PLAYER_SPAWN_Z));

	// ピストルを持った状態で始まり、1・2キーでARに替えられる
	player->AddWeapon(std::make_unique<Pistol>());
	player->AddWeapon(std::make_unique<AssaultRifle>());

	m_Player = player.get();
	m_Scout.SetPlayer(m_Player);
	AddObject(std::move(player));
}

void TrainingScene::OpenPauseMenu()
{
	const char* items[3] = { MenuUI::TEXT_PAUSE_RESUME, MenuUI::TEXT_PAUSE_TO_TITLE, MenuUI::TEXT_PAUSE_QUIT };
	m_PauseMenu.Open(PopupMenu::Layout::Column, MenuUI::TEXT_PAUSE_HEADING, items, 3, MenuUI::TEXT_PAUSE_HINT);
	SetWorldPaused(true);
}

void TrainingScene::OnUpdate(uint64_t delta)
{
	const float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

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
			m_LeavingScene = true;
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

	// 調整値（パネル・ギズモ）で、チャレンジの台の位置が変わっていたら、台と、プレイヤーの障害物を、そろえる
	if (m_Scout.SyncTable(m_Stage, m_Facility) && m_Player != nullptr)
	{
		m_Player->SetObstacles(m_Stage.GetObstacles());
	}

	// 場面を移っている途中（ポーズから「タイトルへ」を選んだあと）は、何も進めない
	if (m_LeavingScene)
	{
		return;
	}

	const bool resultWasShowing = m_Scout.IsShowingResult();

	// ---- 倒されたBotは、置き場所ごとに、一定時間後に復活する（チャレンジ中は、Bot を出さない）----
	if (!m_InChallengeView)
	{
		for (int i = 0; i < BOT_COUNT; ++i)
		{
			BotSlot& slot = m_BotSlots[i];
			if (!slot.alive)
			{
				slot.respawnTimer -= deltaSeconds;
				if (slot.respawnTimer <= 0.0f)
				{
					SpawnBot(i);
				}
			}
		}
	}

	// ---- チャレンジ：E で開始・中止。結果は E（Enter・ESC でも）で閉じる ----
	const bool interactTriggered = input.IsKeyTriggered(DIK_E);
	const bool closeTriggered = input.IsKeyTriggered(DIK_E) || input.IsKeyTriggered(DIK_RETURN) || escTriggered;
	m_Scout.Update(deltaSeconds, interactTriggered, closeTriggered);

	if (m_Scout.IsActive() != m_InChallengeView)
	{
		ApplyChallengeView(m_Scout.IsActive());	// 始まった（終わった）その場で、切り替わる
	}
	SetWorldPaused(m_Scout.NeedsWorldPause());

	// 結果の表示中は、ポーズを開かない（結果を閉じた ESC で、ポーズが開かないように）
	if (resultWasShowing || m_Scout.IsShowingResult())
	{
		return;
	}

	// ---- ESC でポーズを開く ----
	if (escTriggered)
	{
		OpenPauseMenu();
	}
}

void TrainingScene::OnPreDraw(uint64_t delta)
{
	(void)delta;

	// 視点を、全部のオブジェクトを描く前に設定する。
	// ※ 的は、プレイヤーより先に登録してあるので、プレイヤーの Draw() で視点を設定していたのでは、的だけ1フレーム前の視点で描かれていた。
	//   視点を素早く動かすと、的が、床・壁・弾痕から遅れてずれ、弾痕が的の面から外れて、見え隠れしていた（12/7）
	if (m_Player != nullptr)
	{
		m_Player->ApplyCamera();
	}
}

void TrainingScene::OnDraw(uint64_t delta)
{
	(void)delta;

	m_Stage.Draw();
	m_Facility.Draw();	// 舗装面・線・奥の壁（砂の床・崖・台の上に、重ねる）
	m_Scout.DrawTableWeapon();	// 台の上の、チャレンジ専用の銃
}

#ifdef ENABLE_DEBUG_UI
void TrainingScene::DrawTableGizmo()
{
	if (m_Player == nullptr)
	{
		return;
	}

	ChallengeTuningValues& tuning = ChallengeTuning::Get();
	float& tableX = tuning.scoutTableX;
	float& tableZ = tuning.scoutTableZ;

	ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x - 20.0f, 20.0f), ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
	ImGui::Begin("チャレンジの台の調整");
	ImGui::Checkbox("ギズモで台を動かす", &m_ShowTableGizmo);
	ImGui::Text("位置：X %.2f　Z %.2f", tableX, tableZ);
	ImGui::TextDisabled("ALT を押している間、カーソルが出る。\n矢印か、四角をドラッグして動かす。\n数値は、パネルの「チャレンジ」ページに出る。");
	ImGui::End();

	if (!m_ShowTableGizmo || !Application::IsDebugCursorVisible())
	{
		return;
	}

	// 台の上面の中心にハンドルを出す。水平（X・Z）だけ動かせる
	Matrix4x4 gizmoMtx = Matrix4x4::CreateTranslation(tableX, Challenge::GetTableHeight(), tableZ);
	const Matrix4x4 view = m_Player->GetCamera().GetViewMatrix();
	const Matrix4x4 proj = m_Player->GetCamera().GetProjMatrix();

	ImGuizmo::SetOrthographic(false);
	ImGuizmo::SetDrawlist(ImGui::GetForegroundDrawList());
	ImGuizmo::SetRect(0.0f, 0.0f, static_cast<float>(Application::GetWidth()), static_cast<float>(Application::GetHeight()));
	ImGuizmo::Manipulate(
		reinterpret_cast<const float*>(&view),
		reinterpret_cast<const float*>(&proj),
		static_cast<ImGuizmo::OPERATION>(ImGuizmo::TRANSLATE_X | ImGuizmo::TRANSLATE_Z),
		ImGuizmo::WORLD,
		reinterpret_cast<float*>(&gizmoMtx));

	if (ImGuizmo::IsUsing())
	{
		tableX = gizmoMtx._41;
		tableZ = gizmoMtx._43;
	}
}
#endif

void TrainingScene::SetPlatformsVisible(bool inChallenge)
{
	m_Stage.SetGroupVisible(GROUP_PRACTICE, !inChallenge);
	m_Facility.SetGroupVisible(GROUP_PRACTICE, !inChallenge);
	m_Stage.SetGroupVisible(GROUP_SCOUT, inChallenge);
	m_Facility.SetGroupVisible(GROUP_SCOUT, inChallenge);
	if (m_Player != nullptr)
	{
		m_Player->SetObstacles(m_Stage.GetObstacles());
	}
}

void TrainingScene::ApplyChallengeView(bool inChallenge)
{
	m_InChallengeView = inChallenge;

	// 台・床の線・自由練習の的（チャレンジの的は、チャレンジ側が出し入れする）
	SetPlatformsVisible(inChallenge);
	m_Facility.SetLanesVisible(!inChallenge);
	for (TargetBoard* target : m_PracticeTargets)
	{
		target->SetEnabled(!inChallenge);
	}

	// 飛んでいる弾・弾道・弾痕・火花は、消す（消えた物の位置に残ったり、的に当たったりしないように）。Bot も、いったん消す
	DestroyObjectsIf([](const GameObject& object)
		{
			return dynamic_cast<const Bullet*>(&object) != nullptr
				|| dynamic_cast<const BulletTracer*>(&object) != nullptr
				|| dynamic_cast<const BulletDecal*>(&object) != nullptr
				|| dynamic_cast<const ImpactEffect*>(&object) != nullptr
				|| dynamic_cast<const BloodSplatter*>(&object) != nullptr
				|| dynamic_cast<const EnemyBot*>(&object) != nullptr;
		});
	EnemyHealthBar::Clear();	// 残っているダメージ数字も消す

	for (int i = 0; i < BOT_COUNT; ++i)
	{
		BotSlot& slot = m_BotSlots[i];
		slot.alive = false;
		slot.respawnTimer = 0.0f;
		if (!inChallenge)
		{
			SpawnBot(i);	// 戻った時は、3体とも、立った状態で始める
		}
	}
}

void TrainingScene::OnFinalize()
{
	// このシーンで登録したステージの当たり判定を消す
	StageCollider::Clear();
}

void TrainingScene::SpawnBot(int index)
{
	BotSlot& slot = m_BotSlots[index];

	auto bot = std::make_unique<EnemyBot>();
	bot->SetPosition(Vector3(slot.x, 0.0f, slot.z));
	bot->SetStationary(!slot.strafe);	// 動かない（プレイヤーの方を向くだけ）か、左右にストレイフする
	bot->SetKillCounter(&slot);		// 倒された時に、このスロットへ知らせる
	AddObject(std::move(bot));

	slot.alive = true;
}

void TrainingScene::OnBotKilled(int index)
{
	BotSlot& slot = m_BotSlots[index];
	slot.alive = false;
	slot.respawnTimer = BOT_RESPAWN_DELAY;

	// 撃破ボーナス（リロードと移動が、しばらくの間、速くなる）
	if (m_Player != nullptr)
	{
		m_Player->OnEnemyKilled();
	}
}
