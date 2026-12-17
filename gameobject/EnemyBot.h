#pragma once

#include	<cstdint>
#include	<vector>

#include	"GameObject.h"
#include	"../system/IDamageable.h"
#include	"../system/IKillCounter.h"
#include	"../system/CAnimationMeshBlender.h"
#include	"../system/CAnimationData.h"
#include	"../system/CAnimationObject.h"
#include	"../system/collision.h"

class EnemyBot;

// 敵のどの部位に当たったか
enum class EnemyHitPart
{
	Head,	// 頭（ヘッドショット）
	Body,	// 胴（腕も含む）
	Legs	// 足
};

// 弾が敵に当たった時の結果
struct EnemyBotHit
{
	EnemyHitPart part = EnemyHitPart::Body;	// 当たった部位
	Vector3 position{ 0.0f, 0.0f, 0.0f };	// 当たった位置（ワールド座標。部位の表面）
	Vector3 normal{ 0.0f, 0.0f, 1.0f };		// 当たった面の向き（部位の表面から外向き、正規化済み）
	float   t = 0.0f;						// 線分上の位置（0=始点、1=終点）。複数の部位・敵から一番手前を選ぶために使う
};

/**
 * @class EnemyBot
 * @brief 対AIモードの敵。実モデル（akai）で表示し、プレイヤーを追いかけず、常にプレイヤーの方を向いたままストレイフする
 * @details
 *   旧Bot（球の仮実装）の置き換え。動きの設計は旧Botと同じ。
 *     ・FacePlayer：毎フレーム、Y軸回転のみプレイヤー方向へ向ける（距離は詰めない）
 *     ・StrafeController：プレイヤーの方を向いたまま、左右にストレイフ移動
 *         11/30：サイン波から、台形の動き（加速→一定の速さ→減速して止まる→反対へ）に変えた（切り返しを速くするため）。
 *         切り返す位置は、片道ごとにランダム（中心から左右「動ける範囲」の中で、中心の反対側から選ぶ）。
 *         値（HP・動ける範囲・速さ・加速と減速の時間・横歩きが合う速さ）は、調整パネルの対象「Bot」（EnemyBotTuning。11/30）
 *   【現時点(このステップ)でやっていること】
 *     ・モデル（Y Bot。assets/model/dummy/YBot.fbx）を、待機モーション（Warrior Idle.fbx）の最初のコマの姿勢で、止めて描画する（11/24 に、Akai から差し替え）。足元の中心が位置（pos）
 *     ・横歩き（11/30）：左右に動いている間は、横歩きの動き（Left/Right Strafe Walking.fbx）を、待機の姿勢と混ぜて再生する。
 *         混ぜる割合 ＝ 横に動く速さ ÷ 一定に進む間の速さ（一定の速さで進む間は横歩き 100%、切り返す瞬間は待機 100%）
 *         再生の速さ ＝ 横に動く速さ ÷ 横歩きの動きに合う速さ（約1.67m/秒）。足が地面を滑らないように合わせる（上限なし）
 *         左右が入れ替わるのは、速さが 0（待機 100%）の瞬間。入れ替えたら、横歩きを最初のコマから始める
 *         動かない Bot（射撃訓練場）は、今まで通り、待機の姿勢のまま
 *     ・被弾の反応（11/30）：弾が当たると、被弾の動き（Getting Hit.fbx の一部分。初期値 0.5〜1.1秒＝両腕が横へ跳ねる）を、
 *         待機・横歩きを混ぜた姿勢に、さらに体全体で混ぜる。割合は、混ぜ始めの時間で一番強くなり、最後の戻りの時間で 0 へ戻る。
 *         反応の間も、左右の動きは続ける。部位による違いは無い。戻り切るまでは、当たっても次の反応を始めない。どの場面の Bot も反応する。
 *         値は、調整パネルの対象「Bot」の「Bot - 被弾」
 *     ・倒れる動き（12/1）：HP が 0 になったら、その瞬間の姿勢を保存し、倒れる動き（Dying Backwards.fbx の一部分。初期値 0.5〜2.6秒）へ、
 *         短く混ぜて移る。倒れ終わったら、すぐ消える（Destroy）。倒れている間は、弾は当たらず、プレイヤーを押し戻さず、
 *         左右に動かず、向きも変えない。キル音・キル数・撃破ボーナスは、HP が 0 になった時（今まで通り）。
 *         値は、調整パネルの対象「Bot」の「Bot - 倒れる」
 *     ・部位ごとの当たり判定：頭（球）・胴・腕・足（カプセル。腕と足は関節で分けて、計10個）の見えない形で、弾の移動線分と交差判定する。
 *       12/1 から、形は、動きの骨に合わせて動く（横歩き・被弾・倒れる姿勢に付いていく）。太さは、調整パネル「Bot - 当たり判定」
 *     ・Submission構成（ENABLE_DEBUG_UI）では、判定の形を半透明の塗りつぶしで表示する
 *   【まだやっていないこと】
 *     ・被弾時のフラッシュ
 *
 *   【Playerの位置取得についての注意】
 *     シーンにPlayerが1体だけ存在する前提で、Player側のstaticインスタンスを参照する。
 */
class EnemyBot : public GameObject, public IDamageable
{
public:
	EnemyBot() = default;
	~EnemyBot() override = default;

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;
	void DrawLate(uint64_t delta) override;		// 判定の形の表示（Submission構成のみ。ステージを描いた後に呼ばれる）
	void Finalize() override;

	// IDamageable
	void TakeDamage(int amount, bool isHeadshot) override;

	// 弾の移動線分（from→to）が、この敵の頭・胴・足のどれかに当たったかを調べる。
	// 当たったらtrueを返し、outHitに一番手前の部位の結果を入れる
	bool Raycast(const Vector3& from, const Vector3& to, EnemyBotHit& outHit) const;

	// シーンにいる全ての敵から、線分（from→to）に一番手前で当たるものを探す
	// 当たったらtrueを返し、outHitに結果、outEnemyに当たった敵を入れる
	static bool RaycastAll(const Vector3& from, const Vector3& to, EnemyBotHit& outHit, EnemyBot** outEnemy);

	// プレイヤーが通り抜けないようにするための、敵の判定の箱（ワールド座標。軸に平行な、細長い箱。足元の中心が、敵の位置）
	// ※ 弾の当たり判定（Raycast。頭・胴・足）とは、別。こちらは、敵全体を、大まかに囲む
	GM31::GE::Collision::BoundingBoxAABB GetSolidAABB() const;

	// 今シーンにいる全ての敵の、判定の箱を、out の後ろに足す（撃破された敵は、一覧から外れているので、足されない）
	static void AppendSolidBoxes(std::vector<GM31::GE::Collision::BoundingBoxAABB>& out);

	// 今シーンにいる敵の数（倒れる動きの途中の敵も、数に入る。消えたら、数に入らない）
	static int GetEnemyCount() { return static_cast<int>(s_enemies.size()); }

	// 今シーンにいる全ての敵（体力バーで、ダメージを与えた敵を探すために使う。11/29）
	static const std::vector<EnemyBot*>& GetEnemies() { return s_enemies; }

	// 敵の一覧を、取り出して空にする／戻す（SceneManager::Prepare が、先に作っておいたシーンの敵を、いったん脇に置くために使う。12/9）
	static std::vector<EnemyBot*> TakeEnemies();
	static void PutEnemies(std::vector<EnemyBot*> enemies);

	void SetKillCounter(IKillCounter* killcounter) { m_killCounter = killcounter; }

	// ---- 体力バー用（EnemyHealthBar。11/24）----
	// まだ生きているか（HP が 0 になった敵は、次のフレームで一覧から外れるまでの間、false）
	bool IsAlive() const { return m_CurrentHP > MIN_HP; }
	// 体力の割合（0〜1。1 ＝ 満タン）
	float GetHealthRatio() const { return (m_MaxHP > 0) ? static_cast<float>(m_CurrentHP) / static_cast<float>(m_MaxHP) : 0.0f; }
	// 体力バーを出す位置（ワールド座標）：頭の上。aboveHead は、モデルの高さ（SOLID_HEIGHT）から、さらに上げる量（m）
	Vector3 GetHealthBarPosition(float aboveHead) const { return GetSRT().pos + Vector3(0.0f, SOLID_HEIGHT + aboveHead, 0.0f); }
	// 累計のダメージ（ダメージ数字。11/29）。最後に当ててから、一定の時間（調整パネル）がたつと 0 に戻る
	int GetDamageComboTotal() const { return m_damageComboTotal; }
	// 一番新しい命中がヘッドショットか（ダメージ数字の色に使う。12/5）
	bool IsLastHitHeadshot() const { return m_lastHitHeadshot; }
	// 胴の中心（ワールド座標）。体力バーの、壁越しかどうかの判定に使う（11/29）
	Vector3 GetBodyCenterPosition() const { return GetSRT().pos + Vector3(0.0f, (BODY_BOTTOM_HEIGHT + BODY_TOP_HEIGHT) * 0.5f, 0.0f); }

	// true なら、ストレイフ（左右の移動）をせず、置かれた位置から動かない（プレイヤーの方を向くのは、そのまま）。射撃訓練場で使う
	void SetStationary(bool stationary) { m_stationary = stationary; }

	// プレイヤーの代わりに、この位置の方を向く（Y軸回転のみ）。プレイヤーがいない・使えない場面（タイトル画面。12/9）で使う
	void SetLookTarget(const Vector3& position) { m_lookTarget = position; m_hasLookTarget = true; }

	// false なら、累計のダメージ（ダメージ数字）を数えない（＝数字が出ない）。タイトル画面の Bot 用（12/9）。
	// ダメージ数字の一覧は、全シーン共通なので、タイトルで出した数字が、訓練場へ残らないようにする
	void SetDamageNumberEnabled(bool enabled) { m_showDamageNumber = enabled; }

	// モデルとモーションを読み込む（staticにして、一度ロードしたものを全インスタンスで使いまわす）
	static void LoadModel();

private:
	// ---- 当たり判定（12/1。動きの骨に合わせて動く。前は、待機の姿勢で止まった固定の形だった）----
	// 形は 10 個：頭（球）、胴（腰→胸）、上腕（肩→肘）・前腕（肘→手首）・太もも（足の付け根→膝）・すね（膝→足首）の左右（カプセル）。
	// 各 Bot が、自分の姿勢を計算した直後に、骨の位置を保存し（CaptureHitBones）、弾の判定と、判定の表示は、それを使う。
	// 太さ（半径）は、調整パネルの「Bot - 当たり判定」（EnemyBotTuning）。腕は胴、太もも・すねは足の扱い
	// 頭の骨は、頭の付け根（待機で 1.56m）にあるので、球の中心は、首→頭の向きへ、この距離だけ先にする（前の固定の中心 1.63m と合う）
	static constexpr float HEAD_CENTER_OFFSET = 0.075f;

	// 判定に使う骨（並びは、CaptureHitBones の名前の表と同じ）
	enum HitBone
	{
		HB_Hips, HB_Spine2, HB_Neck, HB_Head,
		HB_LeftArm, HB_LeftForeArm, HB_LeftHand,
		HB_RightArm, HB_RightForeArm, HB_RightHand,
		HB_LeftUpLeg, HB_LeftLeg, HB_LeftFoot,
		HB_RightUpLeg, HB_RightLeg, HB_RightFoot,
		HB_Count
	};
	// 骨の位置（モデルの空間。単位は cm。Bot の位置・向き・拡大率は、含まない）。使う時に、今の位置・向きで、ワールドに直す
	Vector3 m_hitBoneLocal[HB_Count]{};
	// 姿勢を計算した直後に呼び、共有メッシュから、この Bot の骨の位置を写す
	void CaptureHitBones();

	// 判定の形（ワールド座標）
	struct HitCapsule
	{
		Vector3 a;					// 軸の端（骨の位置）
		Vector3 b;					// 軸のもう一方の端
		float radius = 0.0f;
		EnemyHitPart part = EnemyHitPart::Body;
	};
	static constexpr int HIT_CAPSULE_COUNT = 9;
	struct HitShapes
	{
		Vector3 headCenter;
		float headRadius = 0.0f;
		HitCapsule capsules[HIT_CAPSULE_COUNT];
	};
	// 保存した骨の位置と、今の位置・向き、パネルの太さから、判定の形を作る（弾の判定と、表示で、同じものを使う）
	void BuildHitShapes(HitShapes& out) const;

	// 胴の中心の高さ（体力バーの、壁越しかどうかの判定に使う。GetBodyCenterPosition）。
	// ※ 当たり判定は骨に合わせて動くが、これは固定の高さのまま（12/1、ユーザーの選択）。値は、待機の姿勢での、前の胴の判定の上下の端
	static constexpr float BODY_BOTTOM_HEIGHT = 0.98f;
	static constexpr float BODY_TOP_HEIGHT = 1.28f;

	// プレイヤーを押し戻す箱（GetSolidAABB）の大きさ。胴の太さ（0.22m）より、少し大きめ
	static constexpr float SOLID_HALF_WIDTH = 0.25f;	// 足元の中心から、X・Z方向の端まで
	static constexpr float SOLID_HEIGHT = 1.8f;			// 足元から、頭の上まで（モデルの高さ）

	// ※ ストレイフで動ける範囲（前の STRAFE_AMPLITUDE）・横歩きが合う速さ（前の STRAFE_ANIM_MATCH_SPEED）・最大 HP（前の MAX_HP）は、
	//   11/30 に、調整パネルの対象「Bot」（EnemyBotTuning）へ移した


	// ---- 見た目の設定値（仮の値。見ながら調整する）----
	static constexpr float MODEL_SCALE = 0.01f;			// モデルの拡大率。元はcm単位（高さ約179）なので、0.01でm（約1.8m）にする
	static constexpr float MODEL_YAW_OFFSET = 3.1415927f;	// モデルの正面の向きを合わせるための回転(ラジアン)。向きが逆なら0にする

	// HP
	static constexpr int MIN_HP = 0;
	int m_MaxHP = 200;			// 最大 HP（調整パネルの値を、整数に丸めたもの。パネルで変わったら、満タンに戻す）
	int m_CurrentHP = 200;

	// 調整パネルの最大 HP を、整数に丸める（1 以上）
	static int GetTunedMaxHp();

	Vector3 m_centerPos{ 0.0f, 0.0f, 0.0f };	// ストレイフの基準位置（ここから追いかけない）

	// ---- 左右の動き（11/30。台形の動き）----
	float m_strafeOffset = 0.0f;		// 中心（m_centerPos）から、右（rightAxis）への、今のずれ（m）。左はマイナス
	float m_strafeSpeed = 0.0f;			// 今の速さ（m/秒。0 以上）
	int m_strafeMoveDirection = 1;		// 今進んでいる向き（+1：右、-1：左）。最初は右
	float m_strafeTarget = 0.0f;		// 次に切り返す位置（中心からのずれ。m）

	// 左右の動きを進め、横に動く速さ（m/秒。＋は、Bot から見て右）を返す
	float UpdateStrafeMovement(float deltaSeconds);

	int m_hitCount = 0;
	int m_damageComboTotal = 0;			// 累計のダメージ（ダメージ数字に出す。実際に減った HP の合計）
	float m_damageComboTimer = 0.0f;	// 最後に当ててからの時間（秒）。一定の時間を超えたら、累計を 0 に戻す
	int m_headshotCount = 0;
	bool m_lastHitHeadshot = false;		// 一番新しい命中がヘッドショットか（ダメージ数字の色。12/5）

	// このインスタンス専用の、ボーン行列の計算・描画（メッシュとモーションは、下のstaticを全員で共有する）
	CAnimationObject m_AnimObject;

	// ---- 横歩きの状態（11/30。Bot ごとに持つ。メッシュは共有なので、姿勢を計算する直前に、メッシュへ設定する）----
	int m_strafeAnimDirection = 0;		// 今再生している横歩きの向き（+1：右、-1：左、0：まだ動いていない）
	float m_strafeAnimFrame = 0.0f;		// 横歩きの再生位置（動きのデータの時間の単位。tick）

	// ---- 被弾の反応の状態（11/30。Bot ごとに持つ）----
	float m_hitReactTime = -1.0f;		// 反応が始まってからの時間（秒）。反応していない時は -1

	// 横に動く速さ（m/秒。＋は、Bot から見て右）から、待機と横歩きを混ぜ、さらに被弾の反応を重ねた姿勢を計算し、
	// 横歩きの再生位置と、被弾の反応の時間を進める
	void UpdateAnimation(float deltaSeconds, float lateralVelocity);

	// 被弾の反応の、今の割合（0〜1）と、被弾の動きの再生位置（tick）を求める。反応していない時は false
	bool GetHitReaction(float& outRate, float& outFrame) const;

	// ---- 直前のフレームの姿勢の作り方（12/1。倒された瞬間の姿勢を、作り直すために覚える）----
	bool m_lastPoseMoving = false;		// 横歩きを混ぜていたか
	float m_lastStrafeRate = 0.0f;		// 横歩きを混ぜた割合
	float m_lastStrafeFrame = 0.0f;		// 横歩きの再生位置（tick）
	float m_lastHitRate = 0.0f;			// 被弾の反応を混ぜた割合
	float m_lastHitFrame = 0.0f;		// 被弾の動きの再生位置（tick）

	// ---- 倒れる動きの状態（12/1）----
	bool m_isDying = false;						// 倒れる動きの途中か（HP が 0 になってから、消えるまで）
	float m_deathTime = 0.0f;					// 倒れ始めてからの時間（秒）
	bool m_deathPoseCaptured = false;			// 倒された瞬間の姿勢を、もう保存したか
	CAnimationMeshBlender::LocalPose m_deathStartPose;	// 倒された瞬間の姿勢（骨ごと）。ここから、倒れる動きへ混ぜる

	// 倒れる動きを進める。倒れ終わったら、消える（Destroy）
	void UpdateDeath(float deltaSeconds);

	// モデルとモーションの使いまわし用
	static CAnimationMeshBlender s_Mesh;	// メッシュ本体＋ボーン構造
	static CAnimationData s_IdleData;		// 待機モーションの読込先
	static aiAnimation* s_IdleAnim;			// 待機モーション（最初のコマの姿勢だけを使い、再生は、進めない）
	// 横歩き（11/30）。※ CAnimationData は、1つで1ファイルしか持てない（読み込むと、前のファイルが消える）ので、左右で別にする
	static CAnimationData s_LeftStrafeData;		// 左への横歩きの読込先
	static CAnimationData s_RightStrafeData;	// 右への横歩きの読込先
	static aiAnimation* s_LeftStrafeAnim;		// 左への横歩き（In Place：その場で足踏みする形。位置は、ゲームが動かす）
	static aiAnimation* s_RightStrafeAnim;		// 右への横歩き
	static CAnimationData s_HitData;			// 被弾の動きの読込先（11/30）
	static aiAnimation* s_HitAnim;				// 被弾の動き（Getting Hit。一部分だけを使う）
	static CAnimationData s_DeathData;			// 倒れる動きの読込先（12/1）
	static aiAnimation* s_DeathAnim;			// 倒れる動き（Dying Backwards。一部分だけを使う）

	// シーンにいる全ての敵の一覧（Initializeで登録、Finalizeで外す）。弾が当たる敵を探すために使う
	static std::vector<EnemyBot*> s_enemies;

	IKillCounter* m_killCounter = nullptr;	// 撃破された時に呼ばれるKillCounter
	bool m_stationary = false;				// true: ストレイフせず、動かない（射撃訓練場用）
	Vector3 m_lookTarget{ 0.0f, 0.0f, 0.0f };	// プレイヤーの代わりに向く位置（SetLookTarget）
	bool m_hasLookTarget = false;			// true: プレイヤーでなく、m_lookTarget の方を向く
	bool m_showDamageNumber = true;			// false: 累計のダメージを数えない（SetDamageNumberEnabled）
};
