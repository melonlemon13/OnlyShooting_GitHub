#pragma once

#include <cstdint>
#include <memory>

#include "SceneBase.h"
#include "ArenaStage.h"
#include "RangeFacility.h"
#include "../gameobject/BulletTrack.h"
#include "../system/camera.h"
#include "../system/PopupMenu.h"

class Bullet;
class MuzzleBarrel;
class TitleSmoke;

// タイトル画面
// 広場の中心線の上で、的を狙って弾を1発撃つ（ゆっくり飛ぶ弾）。カメラは、道筋の横にいて、弾に追い越され、首を振って弾を追う（12/11）。
// 的に当たったら、カメラは、的の手前の正面へ回り込んで、全身が入る位置で止まる。Bot が倒れて消えたら、当たった点から、ロゴが広がる。そのあと、「クリックでスタート」を出す（12/9。課題 GY31 No.08 用）
class TitleScene : public SceneBase
{
protected:
	// TitleScene固有の初期化処理
	void OnInitialize() override;

	// TitleScene固有の更新処理
	void OnUpdate(uint64_t delta) override;

	// 視点（カメラ）の設定。全オブジェクトの描画より前に、弾の今の位置を見て決める
	void OnPreDraw(uint64_t delta) override;

	// TitleScene固有の描画処理
	void OnDraw(uint64_t delta) override;

	// TitleScene固有の終了処理
	void OnFinalize() override;

public:
	TitleScene() = default;
	~TitleScene() override = default;

	// タイトルは、マウスで操作する（クリックで進む）ので、カーソルを表示する
	bool WantsMouseCursor() const override { return true; }

protected:
	// 弾が飛び出してから、最初の数メートルの間だけ、スローモーションにする（時間の倍率を返す。12/11）
	float GetTimeScale() const override;

private:
	// 射撃の演出の段階
	enum class ShotPhase
	{
		Waiting,	// 最初の一人称の画面（まだ撃たない。画面の左下に銃口）
		Flying,		// 弾が飛んでいる。最初の数メートルは一人称の画面のまま。そのあと、カメラは横にいて、弾に追い越される
		Settling,	// 的に当たった。カメラが、的の手前の正面へ回り込んで止まる。ロゴが広がる
	};

	// 弾を1発撃つ（実弾・光の筋・発砲音）
	void FireShot();

	// カメラの位置と注視点を、今の段階に合わせて進める
	void UpdateCamera(float deltaSeconds);

	// ロゴ・案内の描画（DebugUI::Render の中で呼ばれる。ImGui の描画は、その中でしか行えないため）
	void DrawTitleUI();

	float m_ElapsedTime = 0.0f;	// 演出の経過時間（弾を撃つ時刻と、ロゴのにじみ・「クリックでスタート」の点滅用）

	ArenaStage m_Stage;			// 背景の広場（訓練施設）
	RangeFacility m_Facility;	// 訓練施設の見た目（床の舗装・壁の帯と継ぎ目）
	PopupMenu m_QuitConfirm;	// ESC で出す「ゲームを終了しますか？」
	Camera m_Camera;			// 広場を映すカメラ（弾を追う）

	// ---- 射撃の演出 ----
	ShotPhase m_Phase = ShotPhase::Waiting;
	std::shared_ptr<BulletTrack> m_Track;			// 実弾と光の筋が共有する、弾の位置（当たったら ended になる）
	Vector3 m_ShooterPos{ 0.0f, 0.0f, 0.0f };		// 弾の出発点
	Vector3 m_FireDir{ 0.0f, 0.0f, 1.0f };			// 弾の向き（射手から的へ）
	Vector3 m_FirstPersonBasePos{ 0.0f, 0.0f, 0.0f };	// 一人称の画面の、カメラの最初の位置（発砲のあと、ここから前へ少し進む）
	Vector3 m_CameraPos{ 0.0f, 0.0f, 0.0f };		// カメラの位置
	Vector3 m_CameraLookat{ 0.0f, 0.0f, 0.0f };		// カメラの注視点
	Vector3 m_HitPos{ 0.0f, 0.0f, 0.0f };			// 弾が当たった位置（ロゴの中心になる）
	Vector3 m_SettleStartPos{ 0.0f, 0.0f, 0.0f };	// 当たった瞬間の、カメラの位置（ここから、的の手前へ寄る）
	float m_SettleTimer = 0.0f;						// 当たってから、カメラが寄っている時間（秒）
	const GameObject* m_Bot = nullptr;				// 的の Bot（住所の比較にだけ使う。中身は読まない。消えたあとに残っていても安全。所有はしない）
	bool m_BotPresent = false;						// 着弾のあと、Bot が、まだ（倒れている途中で）残っているか。残っている間は、スローモーション
	Bullet* m_Bullet = nullptr;						// 発砲した実弾（最初だけ遅く飛ばし、速くする瞬間まで覚える。速くしたら・当たって消えたら nullptr。所有はしない）
	MuzzleBarrel* m_Barrel = nullptr;				// 画面の左下に見える銃口（横のカメラへ切り替える時に、消して nullptr。所有はしない）
	bool m_FirstPerson = true;						// 一人称の画面か（最初の弾が BULLET_SLOW_DISTANCE 進むまで true。そのあと横のカメラ）
	float m_FlyTime = 0.0f;							// 発砲してからの時間（秒）。横のカメラの位置を決める
	TitleSmoke* m_Smoke = nullptr;					// 画面全体に漂う硝煙（所有はしない）
	float m_RevealTime = -1.0f;						// Bot が倒れて消えてからの時間（秒。Bot を使わない時は、当たってから）。それまでは -1（ロゴを出さない）
};
