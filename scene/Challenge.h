#pragma once

#include "../system/CommonTypes.h"

class ArenaStage;
class RangeFacility;
class Player;

/**
 * @class Challenge
 * @brief 射撃訓練場のチャレンジの、共通の部分（台と専用の銃・時間・点数・自己ベスト・結果）
 * @details
 *   進み方：待機 →（台の近くで E）始める → 開始待ち →（最初の1発）計測中 →（時間切れ）結果 →（E）元に戻る
 *   ・12/7：テレポートも暗転も、プレイエリアの壁も、なくした。プレイヤーは、台の前に立ったまま、台の向こうの的を撃つ
 *   ・台は1つ。始める時も、やめる時も、同じ台（台の端から、操作できる距離より近い所で E）。やめる時は、開始待ちと計測中に押す（結果は出さず、自己ベストも保存しない）
 *   ・始めると、専用の銃に持ち替えて、弾を満タンにする。終わるまで、持ち替えはできない
 *   ・何を出して何を消すかは、シーンが決める（IsActive の切り替わりを見る）。世界を止めるのも、シーン（NeedsWorldPause）
 *   ・自己ベストは、challenge_best.ini に、チャレンジごとに保存する
 *   ・的の並べ方と、点数の数え方は、派生クラス（ScoutChallenge など）が決める
 */
class Challenge
{
public:
	enum class State
	{
		Idle,		// 待機（始めていない）
		Armed,		// 始めた。最初の1発を待っている
		Running,	// 計測中
		Result,		// 結果を表示中
	};

	virtual ~Challenge() = default;

	// 台を、ステージに足す（Player へ障害物を渡す前に呼ぶ）
	//   group：台のまとまりの番号（シーンが、出し入れする）
	void BuildTable(ArenaStage& stage, RangeFacility& facility, int group);

	// 台の位置が変わっていたら、見た目・弾と体の判定・銃の置き場所を、新しい位置にそろえる。変わったら true
	// （true の時は、Player::SetObstacles に、ArenaStage::GetObstacles() を、渡し直すこと）
	bool MoveTable(ArenaStage& stage, RangeFacility& facility, const Vector3& position);

	static constexpr float GetTableHeight() { return TABLE_HEIGHT; }
	// 台の箱の大きさ。台の正面（立つ側の面）が、X 方向（±X）を向いていれば、X が薄く（奥行き）、Z が長く（幅）なる
	static float GetTableSizeX(const Vector3& front) { return (front.x > 0.5f || front.x < -0.5f) ? TABLE_DEPTH : TABLE_WIDTH; }
	static float GetTableSizeZ(const Vector3& front) { return (front.x > 0.5f || front.x < -0.5f) ? TABLE_WIDTH : TABLE_DEPTH; }

	// 専用の銃を持たせる相手
	void SetPlayer(Player* player) { m_Player = player; }

	// 毎フレーム呼ぶ（ポーズ中は呼ばない）
	//   interactTriggered：台を操作する（E）が、このフレームで押された
	//   closeTriggered   ：結果を閉じる操作が、このフレームで押された
	void Update(float deltaSeconds, bool interactTriggered, bool closeTriggered);

	// 台の上の、専用の銃を描く（始めている間は、持って行ったので、描かない）
	void DrawTableWeapon();

	// 案内（台の近く）と、計測中の残り時間・点数を描く（ImGui の描画の枠の中で呼ぶ）
	void DrawHud() const;

	// 結果の箱を描く（ImGui の描画の枠の中で呼ぶ。結果を表示中でなければ、何もしない）
	void DrawResult() const;

	State GetState() const { return m_State; }
	// 始めている間（開始待ち・計測中・結果）
	bool IsActive() const { return m_State != State::Idle; }
	bool IsShowingResult() const { return m_State == State::Result; }
	// 世界（プレイヤーや弾）を止めておく時：結果の表示中
	bool NeedsWorldPause() const { return m_State == State::Result; }

protected:
	// name：画面に出す名前、saveKey：自己ベストの保存の名前、scoreLabel：点数の呼び方、
	// weaponIndex：専用の銃（Player に持たせた順の番号）、
	// tablePosition：台の位置、tableFront：台の正面（立つ側）の向き（軸に平行）
	// ※ 文字列は、プログラムの終わりまで残るものを渡すこと
	Challenge(const char* name, const char* saveKey, const char* scoreLabel, int weaponIndex,
		const Vector3& tablePosition, const Vector3& tableFront);

	// 始めた時：的を出して、チャレンジの状態にする
	virtual void OnStart() = 0;
	// 毎フレーム：前に呼ばれてから増えた点数を返し、次の的の用意をする
	virtual int CollectScore() = 0;
	// 終わった時（結果を閉じた時・やめた時）：的を片付ける
	virtual void OnEnd() = 0;

private:
	bool IsPlayerNearTable() const;
	void Start();
	void Finish();
	void Leave();

	const char* m_Name;
	const char* m_SaveKey;
	const char* m_ScoreLabel;
	int m_WeaponIndex;
	Vector3 m_TableFront;		// 台の正面（立つ側）の向き
	Vector3 m_TablePosition;	// 台
	int m_TablePlatform = -1;	// 台の、ArenaStage での番号
	int m_TableTrim = -1;		// 同じく、RangeFacility での番号

	Player* m_Player = nullptr;
	State m_State = State::Idle;
	float m_Remaining = 0.0f;		// 残り時間（秒）
	float m_ResultTime = 0.0f;		// 結果を出してからの時間（秒）
	int m_Score = 0;
	int m_BestScore = 0;
	bool m_IsNewBest = false;
	bool m_TableWeaponPrepared = false;	// 台の銃の、隠す部品の指定を、済ませたか

	// 始めた時の、撃った数・当てた数（結果の命中率を、チャレンジの間だけで計算するため）
	int m_StartShots = 0;
	int m_StartHits = 0;
	int m_StartHeadshots = 0;
	float m_Accuracy = 0.0f;
	float m_HeadshotRate = 0.0f;

	static constexpr float TABLE_WIDTH = 1.6f;		// 台の大きさ（X方向）
	static constexpr float TABLE_DEPTH = 0.7f;		// 台の大きさ（Z方向）
	static constexpr float TABLE_HEIGHT = 0.9f;		// 台の高さ
};
