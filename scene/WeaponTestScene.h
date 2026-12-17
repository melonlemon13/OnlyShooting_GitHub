#pragma once

#include <cstdint>

#include "SceneBase.h"
#include "../system/C3DShape.h"
#include "../system/DebugCamera.h"
#include "../system/PopupMenu.h"

class Player;

// 武器のオフセット・反動・拡散をリアルタイムに確認するための開発用Scene
// Bot・タイマー・キル数などのゲーム進行要素は持たず、Playerが武器を撃って感触を確認できるだけの場にする
class WeaponTestScene : public SceneBase
{
protected:
	// WeaponTestScene固有の初期化処理
	void OnInitialize() override;

	// WeaponTestScene固有の更新処理
	void OnUpdate(uint64_t delta) override;

	// WeaponTestScene固有の描画処理
	void OnDraw(uint64_t delta) override;

	// WeaponTestScene固有の終了処理
	void OnFinalize() override;

	// ---- 着弾位置の目安用：壁・床の仮描画（GameSceneの仮実装と同じ考え方）----
	Box m_wallBox{ 4.0f, 2.0f, 1.0f };		// 正面に置く壁。着弾エフェクトなどをここで確認する
	Box m_floorBox{ 50.0f, 0.2f, 50.0f };	// 見た目上の判定床

	// ---- 敵（EnemyBot）の配置と復活 ----
	// 撃破されたら、一定時間後に同じ位置へ出し直す（撃つ感触を、繰り返し確認できるようにするため）
	static constexpr float ENEMY_RESPAWN_DELAY = 3.0f;			// 撃破されてから、復活するまでの時間（秒）
	static constexpr float ENEMY_SPAWN_X = -4.0f;				// 敵の位置（足元）。壁の左手前に置く
	static constexpr float ENEMY_SPAWN_Z = 3.0f;
	float m_EnemyRespawnTimer = 0.0f;							// 撃破されてからの経過時間（秒）
	void SpawnEnemyBot();										// 敵を1体生成して、ObjectManagerに登録する

	// ---- 動作確認用：ビューモデルを別角度から見る周回カメラ ----
	// F1 でトグル。ON中はマウスで周回、ホイールで寄り引き、R でリセット、
	// ALT長押し中はカーソル操作優先で周回しない
	DebugCamera m_InspectCamera;
	bool m_InspectMode = false;

	// ---- ポーズ（訓練場と同じ。12/1）----
	// ESC で開く。開いている間は、世界を止める（Botの復活のタイマー・F1 の検証カメラの操作も止まる）
	Player* m_Player = nullptr;	// 再開した時に、メニューのクリックが発射にならないようにするため
	PopupMenu m_PauseMenu;		// 再開／タイトルへ／ゲームを終了
	PopupMenu m_QuitConfirm;	// 「ゲームを終了しますか？」
	void OpenPauseMenu();

public:
	// メニューを開いている間は、マウスのカーソルを出す
	bool WantsMouseCursor() const override { return m_PauseMenu.IsOpen() || m_QuitConfirm.IsOpen(); }

	WeaponTestScene() = default;
	~WeaponTestScene() override = default;
};