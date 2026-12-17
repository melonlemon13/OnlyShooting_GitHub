#pragma once

#include	<cstdint>

#include	"GameObject.h"
#include	"../system/FPSCamera.h"
#include	"../system/MoveController.h"
#include	"../system/collision.h"
#include	"../system/IObjectSpawner.h"
#include "../system/HUD.h"
#include "../system/IWeapon.h"
#include <memory>
#include <vector>
#include "../system/ViewModel.h"
#include "Arms.h"
#include "../system/C3DShape.h"
#include "../system/CSprite.h"

class Pistol;

/**
 * @class FPSPlayer
 * @brief FPS操作を行うプレイヤー本体
 */
class Player : public GameObject
{
public:
	Player() = default;
	~Player() override = default;

	void Initialize() override;
	void Update(uint64_t delta) override;
	void Draw(uint64_t delta) override;
	// 視点（ビュー・プロジェクション行列）を、今のカメラの状態で、Rendererへ設定する
	// ※ 的のように、プレイヤーより先に登録された物は、プレイヤーより先に描かれるので、そのままだと、1フレーム前の視点で描かれてしまう。
	//   シーンが、全部のオブジェクトを描く前に、これを呼んでおく（Draw() の中でも呼ぶ。2回呼んでも、同じ結果）
	void ApplyCamera();
	// ビューモデル（腕・銃・スコープ）とマズルフラッシュを、シーンの描画の一番最後に描く
	// （深度をクリアして描くため、他のエフェクトのDrawLate()より後に呼ばれる）
	void DrawViewModel(uint64_t delta) override;
	void Finalize() override;

	// GameScene側から、Bulletを生成するための窓口を渡してもらう
	void SetObjectSpawner(IObjectSpawner* spawner) { m_Spawner = spawner; }

	// 仮実装：シーンに1個だけ置く前提のグローバルアクセス（Botがプレイヤー位置を参照するため）
	static Player* GetInstance() { return s_Instance; }

	HUD& GetHUD() { return m_Hud; }

	// シーン側から、メニューを操作したクリックを、発射として扱わせないようにするために呼ぶ
	void SuppressFireOnce() { m_SuppressFireOnce = true; }

	// Bot を倒した時に、シーンが呼ぶ。撃破ボーナス（リロードと移動が、しばらくの間、速くなる）を始める。
	// ※ すでにボーナス中なら、残り時間を、最初の長さに戻す（効果は、重ならない）
	void OnEnemyKilled();

	// 歩ける範囲（原点を中心にした長方形。X方向・Z方向の、それぞれの半分の長さ）。広場の大きさに合わせて、シーン側が決める（呼ばなければ 12m × 12m）
	// ※ ArenaStage の大きさ（GetHalfWidth / GetHalfDepth）と、同じ値を渡すこと
	void SetMovementBounds(float halfWidth, float halfDepth)
	{
		m_MovementBoundsHalfWidth = halfWidth;
		m_MovementBoundsHalfDepth = halfDepth;
	}

	// 通り抜けられない、動かない物（台など）の、判定の箱の一覧。広場の壁の外へ出さない範囲とは別に、プレイヤーを押し戻す
	// ※ ArenaStage::GetObstacles() の値を、そのまま渡す。的と敵は、渡さなくてよい（毎フレーム、Player が自分で集める）
	void SetObstacles(const std::vector<GM31::GE::Collision::BoundingBoxAABB>& obstacles) { m_Obstacles = obstacles; }

	// 指定の場所へ移して、向きを変える（落下の勢いと ADS は、解く）。チャレンジの開始・終了で使う
	void Teleport(const Vector3& position, float yaw, float pitch);

	// 出られない範囲（プレイエリア。X・Z の端）。ClearPlayArea まで、体が、この外へ出ないようにする
	void SetPlayArea(float minX, float maxX, float minZ, float maxZ)
	{
		m_HasPlayArea = true;
		m_PlayAreaMinX = minX;
		m_PlayAreaMaxX = maxX;
		m_PlayAreaMinZ = minZ;
		m_PlayAreaMaxZ = maxZ;
	}
	void ClearPlayArea() { m_HasPlayArea = false; }

	// 開始位置。シーン側が決める（呼ばなければ、(0, 3, 0)。y=3 は、床へ落ちて始まる高さ）
	// ※ AddObject()でこのPlayerをシーンに登録する前（Initialize()が呼ばれる前）に呼ぶこと。Initialize() が、この値を位置にする
	void SetSpawnPosition(const Vector3& position) { m_SpawnPosition = position; }

	// シーン側から、持たせる武器を渡してもらう。最初に足した武器が、装備中になる
	// ※AddObject()でこのPlayerをシーンに登録する前（Initialize()が呼ばれる前）に呼ぶこと
	void AddWeapon(std::unique_ptr<IWeapon> weapon);

	// 武器を1丁だけ持たせる時の窓口（AddWeapon と同じ）
	void SetWeapon(std::unique_ptr<IWeapon> weapon) { AddWeapon(std::move(weapon)); }

	// 装備する武器を、番号（AddWeapon した順）で切り替える。範囲外か、今と同じ番号なら何もしない
	// ※ 外す武器のリロード等は中断し、ADS・反動・拡散などをリセットして、取り出しの動きから始める
	void EquipWeapon(int index);

	// チャレンジ用：専用の銃に持ち替えて（弾は満タン）、UnlockWeapon まで、持ち替えできなくする
	void LockToWeapon(int index);
	// 持ち替えを戻して、LockToWeapon の前に持っていた銃に持ち替える
	void UnlockWeapon();
	// AddWeapon した順の番号の武器（範囲外なら nullptr）。台の上に、専用の銃を描くのに使う
	IWeapon* GetWeaponAt(int index) const
	{
		return (index >= 0 && index < static_cast<int>(m_Weapons.size())) ? m_Weapons[index].get() : nullptr;
	}

	// ---- 動作確認用：検証カメラ（WeaponTestScene の周回カメラ）連携 ----
	// ON の間はマウスルックを止める。描画差し替えはシーン側が GetCamera() 経由で行う
	void SetInspectMode(bool on) { m_InspectMode = on; }
	bool IsInspectMode() const { return m_InspectMode; }

	// カメラへの参照（検証カメラの描画差し替えや、注視点の算出にシーンから使う）
	FPSCamera& GetCamera() { return m_Camera; }

private:
	// DrawLate()から呼ぶ、マズルフラッシュ（3Dビルボード）の描画
	void DrawMuzzleFlash();

	FPSCamera m_Camera;
	MoveController m_MoveController;

	static Player* s_Instance;

	// 目の高さ（プレイヤーの立ち位置=SRT.posから、どれだけ上に視点を置くか）
	// → GlobalTuning::Get().eyeHeightStand（初期値 1.6f。調整パネルの「全体設定」で変えられる）

	// しゃがみ切った時の、目の高さ。しゃがみの度合い（MoveController::GetCrouchAmount）に応じて、eyeHeightStand との間を動く
	// → GlobalTuning::Get().eyeHeightCrouch（初期値 1.1f。調整パネルの「全体設定」で変えられる）

	// しゃがみ切った時の、腰撃ちの拡散の倍率。1.0（立っている）との間を、しゃがみの度合いに応じて動く。ADSは、もともと拡散がない
	// → GlobalTuning::Get().crouchSpreadMultiplier（初期値 0.6f。調整パネルの「全体設定」で変えられる）

	// 今の目の高さ（しゃがみの度合いを反映した値）
	float GetCurrentEyeHeight() const;

	// しゃがみと、空中（ジャンプ中）を反映した、今の拡散（弾の向きのずれと、十字線の開きに使う）。内部の値（m_CcurrentDiffusion）は変えない
	// ※ 空中の分は、武器の diffusionAir に、空中の度合い（m_AirAmount）をなめらかにした値を掛けて、上限で丸めたあとの値に足したもの。ADS中は、溜まった拡散を使わず、空中の分だけ
	float GetEffectiveDiffusion() const;

	// ---- 移動時の揺れ（ヘッドボブ）のうち、全武器共通の値 ----
	// 武器ごとの値（振れ幅・周期・ADS中の倍率）は、WeaponBobProfile（IWeapon::GetBobProfile）にある
	// → GlobalTuning::Get().bobReferenceSpeed（初期値 3.0f。調整パネルの「全体設定」で変えられる）	// 揺れの基準にする移動の速さ(m/s)。歩行速度と同じ値
	// → GlobalTuning::Get().bobMaxSpeedRatio（初期値 1.6f。調整パネルの「全体設定」で変えられる）	// 基準に対する速さの比率の上限（スプリント時の倍率と同じ）
	// → GlobalTuning::Get().bobFadeSpeed（初期値 20.0f。調整パネルの「全体設定」で変えられる）		// 揺れの強さが、目標の値へ近づく速さ(1/s)。大きいほど、すぐ揺れ始め、すぐ止まる

	// ---- 呼吸の揺れのうち、全武器共通の値 ----
	// 武器ごとの値（大きさ・間隔・長さ）は、WeaponBobProfile にある
	// → GlobalTuning::Get().breathMoveSpeedLimit（初期値 0.1f。調整パネルの「全体設定」で変えられる）			// この速さ(m/s)以下なら「移動していない」とみなす
	// → GlobalTuning::Get().breathRecoilPosLimit（初期値 0.0005f。調整パネルの「全体設定」で変えられる）		// 銃の反動の位置が、この値(m)以下なら「収まった」とみなす
	// → GlobalTuning::Get().breathRecoilAngleLimit（初期値 0.0005f。調整パネルの「全体設定」で変えられる）	// 銃の反動の角度が、この値(rad)以下なら「収まった」とみなす
	// → GlobalTuning::Get().breathRecoilVelLimit（初期値 0.01f。調整パネルの「全体設定」で変えられる）		// 銃の反動の速さが、この値以下なら「収まった」とみなす

	float m_BreathTimer = 0.0f;			// 揺れが出る条件を満たし続けている時間（秒）。条件が外れると0に戻る
	float m_BreathSwayTime = -1.0f;		// 今の1回の揺れの経過時間（秒）。負の値なら、揺れていない
	Vector2 m_BreathDir{ 1.0f, 0.0f };	// 今の揺れの向き（x=右、y=上の単位ベクトル）。1回ごとにランダムに決める

	// 呼吸の揺れを更新して、視点の向きのずれ（x=横方向のyaw、y=縦方向のpitch、単位ラジアン）を返す
	//   conditionsMet : 揺れが出る条件（移動なし・マウス入力なし・反動なし）をすべて満たしているか
	Vector2 UpdateBreath(float deltaSeconds, bool conditionsMet);

	float m_BobPhase = 0.0f;			// 揺れの位相（ラジアン）。歩いている間だけ進む
	float m_BobAmount = 0.0f;			// 今の揺れの強さ（0〜）。目標の値へ、なめらかに近づく
	Vector2 m_GunBobOffset{ 0.0f, 0.0f };	// 銃（腕・銃・スコープ）の揺れ。x=右方向、y=上方向（m）。Draw()でワールドの位置に直して使う

	// 移動の速さと状態から、揺れの強さと位相を更新する
	// 戻り値は、目の位置（カメラ）に足すずれ（ワールド座標）。銃の揺れは、m_GunBobOffsetに入れる
	//   horizontalSpeed : 実際に動いた水平方向の速さ(m/s)
	//   grounded        : 接地しているか（空中では揺れない）
	//   fireHeld        : 発射ボタンを押している間はtrue（ヘッドボブを止める）。ADS中も、ヘッドボブは出さない
	Vector3 UpdateHeadBob(float deltaSeconds, float horizontalSpeed, bool grounded, bool fireHeld);

	// マウス感度（マウスのDelta1あたりの回転量[ラジアン]）
	// ※ APEX LEGENDS（Source系エンジン）と同じ計算：1カウントあたり 0.022° × ゲーム内感度。
	//   「800DPI・ゲーム内感度1.2」のAPEXと同じ感度にするため、1.2にしている（マウスのDPIが800の前提）。
	//   縦も横も、同じ値を使う
	// → GlobalTuning::Get().mouseDegPerCount（初期値 0.022f。調整パネルの「全体設定」で変えられる）		// 1カウントあたりの回転量[度]（感度1.0の時）
	// → GlobalTuning::Get().mouseGameSensitivity（初期値 1.2f。調整パネルの「全体設定」で変えられる）		// ゲーム内感度
	// → GlobalTuning::Get().MouseSensitivity()（計算値：1カウントの回転量 × ゲーム内感度 × π/180）

	// ---- 壁との当たり判定 ----
	// → GlobalTuning::Get().playerRadius（初期値 0.5f。調整パネルの「全体設定」で変えられる）
	// → GlobalTuning::Get().playerHeight（初期値 1.8f。調整パネルの「全体設定」で変えられる）

	// ---- 床との当たり判定 ----
	// → GlobalTuning::Get().groundY（初期値 0.0f。調整パネルの「全体設定」で変えられる）

	// 持っている武器の一覧（AddWeapon した順）と、装備中の武器
	// ※ m_Weapon は、一覧のうち装備中の1丁を指すだけ（所有はしない）。以降のコードは、m_Weapon-> をそのまま使う
	std::vector<std::unique_ptr<IWeapon>> m_Weapons;
	IWeapon* m_Weapon = nullptr;
	int m_WeaponIndex = 0;
	int m_PendingEquipIndex = -1;	// 調整パネルで選ばれた、切り替え先の番号（-1 = なし）。次の Update の頭で EquipWeapon に渡す

	bool m_WeaponLocked = false;		// true の間は、持ち替えできない（チャレンジ中）
	int m_WeaponIndexBeforeLock = 0;	// 固定する前に持っていた武器の番号

	// 持つ武器を index にして、状態をリセットし、取り出しから始める（今と同じ番号でもよい）
	void SwitchWeapon(int index);

	// ---- 持っていない武器の自動リロード ----
	// 持っていない武器は、弾が減っていれば、手放してから「自動リロードまでの時間」（GlobalTuning の autoReloadDelay。初期値 4秒）がたつと、自動でリロードされる。
	// 途中でその武器に持ち替えたら、中断する（弾数は、リロード前のまま）。手に持っている武器は、対象外（R キーの手動リロードのまま）
	std::vector<float> m_UnequippedTimes;	// 武器ごと（m_Weapons と同じ並び）の、手放してからの時間（秒）。装備中の武器と、満タンの武器は 0

	// 持っていない武器の自動リロードを進める（毎フレーム、Update から呼ぶ）
	void UpdateAutoReload(uint64_t delta, float deltaSeconds);

	// ---- 撃破ボーナス ----
	// Bot を倒すと、GlobalTuning の killBonusDuration（初期値 4秒）の間、リロードが killBonusReloadSpeedPercent（30%）、
	// 移動が killBonusMoveSpeedPercent（15%）速くなる。倒すたびに、残り時間を戻す。ポーズ中は、Update が呼ばれないので、残り時間も止まる
	float m_KillBonusTimer = 0.0f;	// ボーナスの残り時間（秒）。0 なら、ボーナスなし

	// ---- 取り出し（装備した直後に、腕・銃・スコープを下から持ち上げる動き）----
	// 長さは装備中の武器から取る（IWeapon::GetDrawDuration）。取り出し中は、発射・リロード・ADS をしない
	float m_DrawTimer = 0.0f;			// 取り出しの残り時間（秒）。0 なら取り出し中ではない
	float m_DrawTotalTime = 0.0f;		// 今の取り出しの全体の長さ（秒）
	// → GlobalTuning::Get().drawDrop（初期値 0.30f。調整パネルの「全体設定」で変えられる）				// 取り出しの開始時に、下へずらす量(m)。時間とともに 0 へ戻る
	// → GlobalTuning::Get().drawPitch（初期値 -0.70f。調整パネルの「全体設定」で変えられる）				// 取り出しの開始時の、銃口の傾き(rad。約-40°)。マイナスで銃口を下げる。時間とともに 0 へ戻る

	// 取り出しを始める（装備中の武器の取り出し時間で、残り時間をセットする）
	void StartDraw();

	// Bulletを生成するための窓口
	IObjectSpawner* m_Spawner = nullptr;

	HUD m_Hud;

	// ※ 腕モデル（メッシュ・アニメーション状態）は、武器ごとに持つ（IWeapon::GetArms）。
	//   描画はViewModel::DrawArms()に、装備中の武器の腕を渡して行う

	// ---- ADS（照準器を覗く動作）----
	bool m_IsAiming = false;	// true: ADS中 / false: 腰撃ち中
	bool m_AdsQueued = false;	// リロード中にADS入力があった（リロードが終わったら、すぐADSにする）。もう一度押すと解除

	// ---- ビューモデル反動（腕・銃・スコープの見た目の跳ね。着弾には影響しない）----
	// 撃った瞬間に「1発ぶんのインパルス」を位置・回転へ即加算し（＝ポンとジャンプ）、
	// 毎フレーム減衰バネで 0 へ戻す。連射しても vmRecoilStackMax 倍までしか溜まらない。
	// 跳ね量は装備中の武器のプロファイル（腰撃ち用・ADS用それぞれ3値）から、撃った瞬間のスタンスで取る。
	Vector3 m_VmRecoilPos{ 0.0f, 0.0f, 0.0f };	// y=上, z=後ろ(カメラへ)。x は未使用
	Vector3 m_VmRecoilVel{ 0.0f, 0.0f, 0.0f };	// 上記のバネ速度
	float   m_VmRecoilPitch    = 0.0f;			// 銃口の跳ね上げ角(rad, + でノーズアップ)
	float   m_VmRecoilPitchVel = 0.0f;

	// → GlobalTuning::Get().vmRecoilStiffness（初期値 1100.0f。調整パネルの「全体設定」で変えられる）	// バネの硬さ(1/s^2)。固有角振動数 ω=√k
	// → GlobalTuning::Get().vmRecoilDamping（初期値 40.0f。調整パネルの「全体設定」で変えられる）		// 減衰係数。ζ = c/(2√k) ≈ 0.6（軽く1回オーバーシュート）
	// → GlobalTuning::Get().vmRecoilPivotDist（初期値 0.2f。調整パネルの「全体設定」で変えられる）		// 跳ね上げ回転の軸を目からどれだけ前に置くか(m)
	// → GlobalTuning::Get().vmRecoilStackMax（初期値 3.0f。調整パネルの「全体設定」で変えられる）		// 連射で溜まる上限（1発ぶんの何倍まで）

	// スコープを、後退するスライドにどれだけ追従させるか。
	// 腰撃ちはリアルに一緒に動かし、ADS中は照準の基準がブレないよう固定する（＝従来どおり）。
	// → GlobalTuning::Get().slideScopeFollowHip（初期値 1.0f。調整パネルの「全体設定」で変えられる）
	// → GlobalTuning::Get().slideScopeFollowAds（初期値 0.0f。調整パネルの「全体設定」で変えられる）

	// ---- カメラ反動（スプレーパターン方式）----
	// カメラの跳ね量は装備中の武器（IWeapon::GetRecoilProfile()）のパターンから取る。
	// m_RecoilShotIndex で「今スプレーの何発目か」を管理し、撃つたびに進める。
	int   m_RecoilShotIndex = 0;			// パターン配列の添字（連射n発目）
	float m_RecoilStepBackTimer = 0.0f;		// 「n秒ごとにindexを1つ戻す」用のカウントダウン
	float m_CameraRecoilRecoveryTimer = 0.0f;	// カメラ反動の回復ディレイ（ビューモデル用タイマーとは別管理）

	// → GlobalTuning::Get().recoilStepBackInterval（初期値 0.05f。調整パネルの「全体設定」で変えられる）	// 秒。撃ち止め中、この間隔でパターンindexを1つずつ戻す
	// 秒。最後に撃ってからこの時間はカメラ反動を戻さない。
	// ※ Pistol::FIRE_INTERVAL(0.33秒)より確実に長くすること。同じ・近い値だと、最速連射時に
	//   フレームタイミングのズレで次弾の直前に回復処理が割り込み、パターンindexが
	//   「1つ戻ってすぐ1つ進む」で実質進まないことがある（余裕を持たせて確実に連射中は回復させない）
	// → GlobalTuning::Get().cameraRecoilRecoveryDelay（初期値 0.4f。調整パネルの「全体設定」で変えられる）
	// 戻りきるまでの時間は、反動の量で決まる（12/4。以前は一定の速さで、数フレームで戻りきってカクついた）
	// → GlobalTuning::Get().cameraRecoilRecoveryMinSeconds / MaxSeconds / FullAngleDeg（調整パネルの「全体設定」で変えられる）

	float m_DiffusionRecoveryTimer = 0.0f;
	// → GlobalTuning::Get().diffusionRecoveryDelay（初期値 0.4f。調整パネルの「全体設定」で変えられる）

	bool m_WasReloading = false;

	// 腰撃ち時の拡散
	// ※ 1発あたりの増加量(diffusionKick)・上限(diffusionMax)は武器のプロファイルから取る。
	//   下限と回復速度は全武器共通なのでここに残す。
	float m_CcurrentDiffusion = 0.0f;
	// 空中の度合い（0：地上、1：空中）。空中にいる間は 1 へ、地上にいる間は 0 へ、airDiffusionTransitionSeconds かけて、一定の速さで近づく
	// ※ 空中の拡散（武器の diffusionAir）は、この度合いをなめらかにした値（smoothstep）を掛けて足す。跳ぶ・着地する瞬間に、拡散が急に変わらないようにするため
	float m_AirAmount = 0.0f;
	// ※ 下限（基礎の拡散）は、武器のプロファイル（diffusionBase）から取る
	// → GlobalTuning::Get().diffusionRecoverySpeed（初期値 0.3f。調整パネルの「全体設定」で変えられる）

	// 動作確認用：直近のfireDirectionを記録する
	Vector3 m_debugFireDirection{};

	// マズルフラッシュを描く位置（ワールド座標）。Draw()で毎フレーム計算し、
	// 実際の描画はDebugUI経由の別ラムダ（Initialize()で登録）が使う。
	// ※ Draw()はImGuiのNewFrame/Renderの外側で呼ばれるため、Draw()の中で直接
	//   ImGuiへ描いても画面に反映されない。値だけここで受け渡す
	Vector3 m_MuzzleWorldPos{};

	// マズルフラッシュ画像専用の描画位置（ワールド座標）。m_MuzzleWorldPosとは別のオフセットから計算する
	Vector3 m_MuzzleFlashWorldPos{};

	// ビューモデル（腕・銃・スコープ）の実描画に使うワールド行列。Draw()で計算して控え、
	// ステージ（床・壁）を描き終わった後のDrawLate()で、深度クリア→描画→マズルフラッシュの順に使う。
	// ※ 銃とフラッシュを同じ投影行列のまま連続で描くことで、ADS中でも奥行きを正しく比べられる
	Matrix4x4 m_VmArmWorldMtx   = Matrix4x4::Identity;
	Matrix4x4 m_VmGunWorldMtx   = Matrix4x4::Identity;
	Matrix4x4 m_VmScopeWorldMtx = Matrix4x4::Identity;
	bool      m_VmDrawArms      = true;	// 腕を描くか（ADS中にm_HideArmInAdsで隠している時はfalse）

	// マズルフラッシュ用スプライト（Initialize()で一度だけ生成）。
	// ※ 3D空間内のビルボードとして描くことで、銃のバレルより奥にある時は自然に隠れるようにする
	// ※ 色の付いた画像を、時間で切り替えて、「オレンジ → 中間 → 白」に変える（11/24）。0番が発砲の直後、最後が消える直前
	static constexpr int MUZZLE_FLASH_STAGE_COUNT = 3;
	std::unique_ptr<CSprite> m_MuzzleFlashSprites[MUZZLE_FLASH_STAGE_COUNT];

	// 動作確認用：ADSの覗き穴のズレ／現在のADS腕オフセットを記録する(ImGuiで確認するため)
	Vector3 m_DebugAutoAdsOffset{};
	Vector3 m_DebugReticleDeltaFromEye{};
	Vector2 m_DebugScopeTiltDeg{};		// スコープの筒の向きの、視線からの傾き（度。右成分, 上成分）
	bool m_DebugScopeTiltValid = false;	// 傾きを測れているか（光軸を持つ武器で、ADS中のみ true）

	// 動作確認用：Scope Reticle Local が指しているワールド座標。
	// ADS中、これを画面へ投影して赤マーカーで描く（実際のスコープの穴に合わせるための目安）
	Vector3 m_DebugReticleWorldPos{};

	// 「Align sight to center」ボタンが押されたら true。次の Draw() で1回だけ、
	// 覗き穴が画面中央に来る左右・上下オフセットを計算して武器へ書き込み、false に戻す
	bool m_RequestAdsAlign = false;

	// 「Align axis (auto tilt)」ボタンが押されたら true（m_RequestAdsAlign も一緒に true になる）。
	// 次の Draw() の Align で、位置合わせの前に、スコープの筒の向きが視線と平行になるよう ADS Gun Rot も自動で合わせ、false に戻す。
	// ※ 通常の「Align sight to center」は位置だけを合わせる（銃の向きは、手で調整した値を保つ）
	bool m_RequestAdsAlignTilt = false;

	// ADS中の腕表示。通常は APEX と同じく ADS中も腕を描く。
	// ※ 調整中、スコープの位置合わせで腕が邪魔な時だけ一時的に隠すための逃げ道（デフォルトfalse＝表示）
	bool m_HideArmInAds = false;

	// ---- E-6：銃・スコープのオフセットをビューポートギズモ（ImGuizmo）で調整する ----
	// パネルのチェックでON。ゲーム中のキーとは衝突させず、パネル操作（ALT長押しでカーソル表示中）で使う。
	bool m_ShowOffsetGizmo = false;
	bool m_PanelShowsEffects = false;	// 調整パネルが、「射撃の演出」（マズルフラッシュ・弾道）を出している間 true
	bool m_PanelShowsBot = false;		// 調整パネルが、「Bot」（体力・動き・体力バー。EnemyBotTuning）を出している間 true（11/30）
	bool m_PanelShowsGlobal = false;	// 調整パネルが、武器の調整ではなく、「全体設定（移動・プレイヤー）」を出している間 true（保存はしない）
	bool m_PanelShowsChallenge = false;	// 調整パネルが、「チャレンジ」（ChallengeTuning）を出している間 true
	int  m_GizmoTarget = 0;	// 0 = Gun（GunOffsetPos/Rot） / 1 = Scope（ScopeOffsetPos/Rot） / 2 = Arm（Hipfire or ADS Arm Offset ＋ Arm Rot、ADS中は ADS Arm Rot） / 3 = Reticle（ScopeReticleLocalOffset） / 4 = Muzzle（MuzzleLocalOffset） / 5 = MuzzleFlash（MuzzleFlashLocalOffset）
	int  m_GizmoOp     = 0;	// 0 = Move（平行移動ハンドル） / 1 = Rotate（回転ハンドル） / 2 = Scale（拡大縮小ハンドル・Gun / Scope のみ）

	// Draw() の中で、ギズモが動かす「ローカルオフセット」の親（後ろに掛かる行列）を控えておく。
	// パネルの描画は Player::Draw() の後に走るので、そのフレームの値をそのまま使える。
	//  ・銃  ： gunBoneMtx * worldmtx * adsGunViewMtx
	//  ・スコープ： (gunLocalOffset * gunBoneMtx * worldmtx) * adsGunViewMtx
	//  ・腕  ： cameraTrackMtx（＝CreateWorld(viewModelPos, forward, up)）。
	//          腕だけは位置が視点空間(forward/right/up成分)なので、Move時は親の逆行列ではなく
	//          「ワールド原点 - 目の位置」を forward/right/up に分解して書き戻す
	//  ・銃口： gunMeshScaleFix * gunLocalOffset * gunBoneMtx * worldmtx * adsGunViewMtx
	//          （gunWorldMtxから反動vmRecoilMtxだけ除いたもの。編集中に反動でガタつかないようにする）
	Matrix4x4 m_GunGizmoParent    = Matrix4x4::Identity;
	Matrix4x4 m_ScopeGizmoParent  = Matrix4x4::Identity;
	Matrix4x4 m_ArmGizmoParent    = Matrix4x4::Identity;
	Matrix4x4 m_MuzzleGizmoParent = Matrix4x4::Identity;

	// ---- ステージの壁で行き止まりにするための簡易クランプ用（本格的な当たり判定ではない）----
	// 注意：ArenaStage の大きさと同じ値にしておくこと（共有の設定システムが無いため、シーンが、SetMovementBounds で合わせる）
	float m_MovementBoundsHalfWidth = 12.0f;	// X方向
	float m_MovementBoundsHalfDepth = 12.0f;	// Z方向

	// プレイエリア（SetPlayArea で決める。m_HasPlayArea の間だけ効く）
	bool m_HasPlayArea = false;
	float m_PlayAreaMinX = 0.0f;
	float m_PlayAreaMaxX = 0.0f;
	float m_PlayAreaMinZ = 0.0f;
	float m_PlayAreaMaxZ = 0.0f;

	// 通り抜けられない物の判定の箱（SetObstacles で、シーンが決める）
	std::vector<GM31::GE::Collision::BoundingBoxAABB> m_Obstacles;

	// 的と敵の判定の箱（毎フレーム、集め直す。確保した領域を使い回すため、メンバにしている）
	std::vector<GM31::GE::Collision::BoundingBoxAABB> m_DynamicSolids;

	// 開始位置（SetSpawnPosition で、シーンが決める）
	Vector3 m_SpawnPosition{ 0.0f, 3.0f, 0.0f };

	// ゲーム開始時のクリックの際に弾が発射されないようにするフラグ
	bool m_SuppressFireOnce = false;

	// 動作確認用：検証カメラ使用中か（ON でマウスルックを止める）
	bool m_InspectMode = false;

};