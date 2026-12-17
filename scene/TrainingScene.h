#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "SceneBase.h"
#include "ArenaStage.h"
#include "RangeFacility.h"
#include "ScoutChallenge.h"
#include "../system/IKillCounter.h"
#include "../system/PopupMenu.h"

class Player;
class TargetBoard;

/**
 * @class TrainingScene
 * @brief 射撃訓練場。的と、動かないBotを置いた広場で、自由に撃って、命中率とヘッドショット率を確かめる
 * @details
 *   ・的（TargetBoard）：奥の列（射線から30m）に、台の上の6枚（外側ほど高い台：1.5・3・5m）。真ん中の列に、地面の2枚。スタート地点から、正面を向いたまま、全部が視野に入る。壊れない。配置は、ユーザーの絵（12/7）から測った位置
 *   ・Bot（EnemyBot）：3体。左右の2体は左右にストレイフし、中央の1体は動かない。倒すと、1体ずつ、一定時間後に、同じ位置へ復活する
 *   ・画面上部に、撃った数・命中率・ヘッドショット率を出す（HUD の集計を、そのまま使う）。チャレンジ中は、残り時間・点数・自己ベストに替わる
 *   ・フリックチャレンジ（ScoutChallenge。元の名前は「スカウト」）。左（X=-7.7, Z=0。前後の壁の真ん中。調整値）の台の銃の近くで E を押すと、始まる（テレポートも暗転もしない。台の前に立ったまま、台の向こう、左の壁ぎわの的を撃つ）。やめるのも、同じ台。右（X=+7.7、Z=0）には、動く的の台（今は台だけ）。
 *     始めている間は、自由練習の的・Bot・距離の線・ほかの台を消し、チャレンジの的を出す（ApplyChallengeView）
 *   ・ESCでポーズ（再開／タイトルへ／ゲームを終了）を開く。ポーズ中は、世界（プレイヤー・Bot・Botの復活のタイマー）を止める
 */
class TrainingScene : public SceneBase
{
protected:
	void OnInitialize() override;
	void OnUpdate(uint64_t delta) override;
	void OnPreDraw(uint64_t delta) override;
	void OnDraw(uint64_t delta) override;
	void OnFinalize() override;

public:
	TrainingScene() = default;
	~TrainingScene() override = default;

	// ポーズ・終了の確認を開いている間は、メニューを、マウスで操作するので、カーソルを表示する
	bool WantsMouseCursor() const override { return m_PauseMenu.IsOpen() || m_QuitConfirm.IsOpen(); }

private:
	// ---- 広場とプレイヤーの開始位置 ----
	// 荒野の中の訓練施設（雰囲気は、11/23 に決めた）。床も壁も、全部、施設にした（砂・崖は、見えない）。広場は、横80m × 奥行き48m（12/5 に136mへ広げ、12/7 に、ユーザーの配置の絵に合わせて80mへ縮めた）の、横長の長方形（ArenaStage）。
	// 床の舗装・壁の帯と継ぎ目・射線・距離の線などの、施設の見た目（RangeFacility）を重ねる。壁は、コンクリートの画像
	// ※ 前後の壁の真ん中（Z = 0）の左右に、チャレンジの台（左：フリック X=-7.7、右：動く的 X=+7.7。台の正面は、中央を向く。右は台だけで、まだ何も起きない）。フリックの的は、左の壁ぎわに、台の向こう（-X の向き）へ並ぶ（12/7：ユーザーの絵。壁を基準に的の場所を決め、台は、その立つ位置の、すぐ前）
	// ※ 的の列は、射線（Z = -11.5）から30mの線の上（Z = 18.5）。スタート地点（Z = -12）からは、約30.5m
	static constexpr float STAGE_HALF_WIDTH = 40.0f;	// X方向の半分
	static constexpr float STAGE_HALF_DEPTH = 24.0f;	// Z方向の半分
	static constexpr float SHOOTING_LINE_Z = -11.5f;	// 射線（オレンジの線）の位置。距離の線は、ここから 10m・20m・30m
	// プレイヤーは、広場の手前寄り（射線の後ろ）から、+Z方向（奥）を向いて始まる。的は、奥の壁の手前に、横一列に並ぶ
	static constexpr float PLAYER_SPAWN_Z = -12.0f;
	// チャレンジ（12/7）：的は、左の壁ぎわに並ぶ（一番奥の列が、壁の 2.5m 手前）。立つ位置は、そこから逆算する（-6.5）。向きは、-X（左の壁の方）
	static constexpr float CHALLENGE_FAR_MARGIN = 2.5f;		// 一番奥の的の列から、左の壁まで
	static constexpr float CHALLENGE_STAND_Z = 0.0f;			// 立つ位置の Z（前後の壁の真ん中）
	static constexpr float MOVING_TABLE_X = 7.7f;				// 動く的の台（今は台だけ）。フリックの台（-7.7）と左右対称。正面は -X（中央）を向く
	static constexpr float MOVING_TABLE_Z = 0.0f;

	// 台（的を乗せるコンクリートの箱）の大きさ（X方向・Z方向とも）
	static constexpr float PLATFORM_SIZE = 4.0f;
	static constexpr float PLAYER_SPAWN_HEIGHT = 3.0f;	// 床へ落ちて始まる高さ（Player の既定値と同じ）

	// ---- 配置（的・台・Botの位置は、TrainingScene.cpp の TARGET_PLACES / PLATFORM_PLACES / BOT_PLACES。y=0は床の高さ）----
	static constexpr int BOT_COUNT = 3;
	static constexpr float BOT_RESPAWN_DELAY = 3.0f;	// Botが倒されてから、復活するまでの時間（秒）

	// ステージの台の、まとまりの番号（0 は、いつも出ている台）
	static constexpr int GROUP_ALWAYS = 0;		// いつも出ている台（チャレンジの台）
	static constexpr int GROUP_PRACTICE = 1;	// 自由練習の台（チャレンジ中は隠す）
	static constexpr int GROUP_SCOUT = 2;		// フリックの的の台（チャレンジ中だけ出す）

	// 1体ぶんの Bot の置き場所。倒された時に、「どの置き場所のBotか」が分かるよう、置き場所ごとに通知役（IKillCounter）を持つ
	struct BotSlot : public IKillCounter
	{
		TrainingScene* owner = nullptr;	// このスロットを持つシーン
		int index = 0;					// m_BotSlots の中の番号
		float x = 0.0f;					// Botを置く位置（足元）
		float z = 0.0f;
		bool strafe = false;				// 左右にストレイフするか（false：動かない）
		bool alive = false;				// 今、このスロットのBotが生きているか
		float respawnTimer = 0.0f;		// 倒されてからの残り時間（秒）。0 以下で復活する

		// Botが倒された時に、EnemyBot から呼ばれる
		void AddKillCount() override;
	};

	// スロットの Bot を1体生成して、ObjectManagerに登録する
	void SpawnBot(int index);

	// スロットのBotが倒された時の処理（復活までの時間を数え始める）
	void OnBotKilled(int index);

	ArenaStage m_Stage;							// 荒野の広場（床・壁・天井。タイトルの背景と共通の部品）
	RangeFacility m_Facility;					// 訓練施設の部品（舗装面・線・奥の壁・台の縁）
	Player* m_Player = nullptr;					// 命中率の表示に使う
	std::array<BotSlot, BOT_COUNT> m_BotSlots;	// Botの置き場所

	// ---- チャレンジ ----
	ScoutChallenge m_Scout{ Vector3(-STAGE_HALF_WIDTH + CHALLENGE_FAR_MARGIN + ScoutChallenge::FAR_DISTANCE, 0.0f, CHALLENGE_STAND_Z), Vector3(-1.0f, 0.0f, 0.0f) };	// 台の位置は、調整値（ChallengeTuning）
	std::vector<TargetBoard*> m_PracticeTargets;	// 自由練習の的（チャレンジ中は隠す）
	bool m_InChallengeView = false;					// 今、チャレンジ用の表示にしているか

	// 調整用：チャレンジの台を、ギズモで動かす（ENABLE_DEBUG_UI の時だけ使う。動かすと、調整値が書き換わる）
	void DrawTableGizmo();
	bool m_ShowTableGizmo = false;

	// 自由練習の表示と、チャレンジ用の表示を、切り替える
	void ApplyChallengeView(bool inChallenge);
	// 台の出し入れ（ステージと、台の縁、プレイヤーの障害物を、そろえる）
	void SetPlatformsVisible(bool inChallenge);

	// ---- ポーズ ----
	PopupMenu m_PauseMenu;		// ESC で開く（再開／タイトルへ／ゲームを終了）
	PopupMenu m_QuitConfirm;	// 「ゲームを終了しますか？」
	bool m_LeavingScene = false;	// 「タイトルへ」を選んだあと（場面を移る間は、何も進めない）

	// ポーズを開く（世界を止める）
	void OpenPauseMenu();
};
