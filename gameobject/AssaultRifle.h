#pragma once

#include "../system/IWeapon.h"
#include "../system/CStaticMesh.h"
#include "../system/CStaticMeshRenderer.h"
#include "../system/WeaponTuningIO.h"
#include "../system/WeaponTuningDesc.h"
#include "Arms.h"
#include "ReloadMagazine.h"

#include	<cmath>		// std::lround（マガジン弾数・ダメージの四捨五入）
#include	<cstdint>
#include	"../system/CommonTypes.h"

/**
 * @class AssaultRifle
 * @brief 2丁目の武器：アサルトライフル（フルオート）。数値は、APEX LEGENDS のフラットライン（VK-47）を参考にしている
 * @details
 *   【Pistol との違い】
 *     ・フルオート：発射ボタンを押している間、連射する（Pistol は、1クリックで1発）
 *     ・連射が速く（毎秒10発）、弾も速い。マガジンは30発
 *     ・腰撃ちは、撃ち始めから拡散がある（diffusionBase）。ADS で撃つ武器
 *     ・視点の反動パターンは30点（画像のフラットラインの軌跡から起こした叩き台）
 *     ・スライドの動きは、まだ無い
 *   【Pistol と同じ作り】
 *     ・調整できる値の表（BuildTuningDesc）を共通の調整パネル（WeaponTuningPanel）へ渡す
 *     ・腕は、武器ごとに持つ（ライフル用のアニメーション）
 */
class AssaultRifle : public IWeapon
{
public:
	// 反動・拡散プロファイル（m_RecoilProfile）の初期値をコンストラクタで詰めるため、
	// = default ではなく実体を用意している
	AssaultRifle();

	// 調整パネルの表（m_TuningDesc）が、自分のメンバへのポインタを持つので、コピー・ムーブはしない
	AssaultRifle(const AssaultRifle&) = delete;
	AssaultRifle& operator=(const AssaultRifle&) = delete;

	void LoadModel() override;

	Arms& GetArms() override { return m_Arms; }

	CStaticMeshRenderer& GetGunMeshRenderer() override { return m_GunMeshRenderer; }
	CStaticMeshRenderer* GetMagazineMeshRenderer() override { return &m_ReloadMagazine.GetRenderer(); }

	// 銃モデルを、腕のボーン（hand_item_r）に対してどれだけ位置・回転補正するかを取得する
	// ※ このライフルのグリップ形状に合わせた値。動作確認用に実行中は書き換え可能にしている
	Vector3 GetGunOffsetPos() const override { return m_GunOffsetPos; }
	Vector3 GetGunOffsetRot() const override { return m_GunOffsetRot; }

	// ビューポートギズモからの書き込み用。メンバへ代入するだけ（ini保存はしない）
	void SetGunOffsetPos(const Vector3& pos) override { m_GunOffsetPos = pos; }
	void SetGunOffsetRot(const Vector3& rot) override { m_GunOffsetRot = rot; }

	// 腕モデル自身の向き補正値。ビューポートギズモ（Arm 対象）からの書き込み用は、メンバへ代入するだけ（ini保存はしない）
	Vector3 GetArmRotationOffset() const override { return m_ArmRotOffset; }
	void SetArmRotationOffset(const Vector3& rot) override { m_ArmRotOffset = rot; }

	// 銃モデルの縮尺補正値（X/Y/Z 個別）
	Vector3 GetGunScale() const override { return m_GunScale; }
	void SetGunScale(const Vector3& scale) override { m_GunScale = scale; }

	// 腰撃ち時の、腕(ViewModel)全体の位置オフセット
	Vector3 GetHipfireOffset() const override { return m_HipfireOffset; }
	void SetHipfireOffset(const Vector3& offset) override { m_HipfireOffset = offset; }

	// ADS時の、腕(ViewModel)全体の位置オフセット
	// ※ Setはメンバ代入のみ（ini保存はしない。ギズモのMoveから毎フレーム呼ばれるため）
	Vector3 GetAdsArmOffset() const override { return m_AdsArmOffset; }
	void SetAdsArmOffset(const Vector3& offset) override { m_AdsArmOffset = offset; }
	Vector3 GetAdsArmRotationOffset() const override { return m_AdsArmRotOffset; }
	void SetAdsArmRotationOffset(const Vector3& rot) override { m_AdsArmRotOffset = rot; }

	// 「Align sight to center」ボタンで確定した値（ADS Arm Offset と ADS Gun Rot）を weapon_tuning.ini へ保存する
	void SaveAdsArmOffsetToFile() override;

	// ADS時だけ銃モデルに上乗せする位置・回転オフセット
	Vector3 GetAdsGunOffsetPos() const override { return m_AdsGunOffsetPos; }
	Vector3 GetAdsGunOffsetRot() const override { return m_AdsGunOffsetRot; }
	void SetAdsGunOffsetRot(const Vector3& rot) override { m_AdsGunOffsetRot = rot; }

	// スコープの光軸（覗く向き）：ホロサイト（Holo_baked.obj）は、モデルの Z 軸方向に覗く（窓のガラスは、X-Y 平面の板）
	Vector3 GetScopeOpticalAxisLocal() const override { return Vector3(0.0f, 0.0f, 1.0f); }

	// スコープモデル
	CStaticMeshRenderer& GetScopeMeshRenderer() override { return m_ScopeMeshRenderer; }
	Vector3 GetScopeOffsetPos() const override { return m_ScopeOffsetPos; }
	Vector3 GetScopeOffsetRot() const override { return m_ScopeOffsetRot; }
	void SetScopeOffsetPos(const Vector3& pos) override { m_ScopeOffsetPos = pos; }
	void SetScopeOffsetRot(const Vector3& rot) override { m_ScopeOffsetRot = rot; }
	Vector3 GetScopeScale() const override { return m_ScopeScale; }
	void SetScopeScale(const Vector3& scale) override { m_ScopeScale = scale; }
	Vector3 GetScopeReticleLocalOffset() const override { return m_ScopeReticleLocalOffset; }
	void SetScopeReticleLocalOffset(const Vector3& offset) override { m_ScopeReticleLocalOffset = offset; }

	// ADS時のズーム倍率（2倍。3倍だと高すぎたので変更）
	// ※ スコープのモデルは、拡大鏡型の「Scope」（Dries Deryckere）。画面の拡大は、ここで行っている
	float GetAdsZoomMultiplier() const override { return m_AdsZoomMultiplier; }

	// 持っている間の、移動速度の低下（%）。腰撃ち中と、ADS中で、別の値
	float GetMoveSpeedReductionPercent() const override { return m_MoveSpeedReduction; }
	float GetAdsMoveSpeedReductionPercent() const override { return m_AdsMoveSpeedReduction; }

	// 動作確認用：調整パネルに出す値の表を返す（描画・保存・読み込みは、共通の WeaponTuningPanel が行う）
	WeaponTuningDesc* GetTuningDesc() override { return &m_TuningDesc; }

	// マズルフラッシュの今の明るさ（0〜1）
	float GetMuzzleFlashAlpha() const override { return m_MuzzleFlashTimer / m_MuzzleFlashDuration; }

	// マズル（銃口）の位置（銃メッシュのローカル単位）
	Vector3 GetMuzzleLocalOffset() const override { return m_MuzzleLocalOffset; }
	void SetMuzzleLocalOffset(const Vector3& offset) override { m_MuzzleLocalOffset = offset; }

	// マズルフラッシュ（画面に貼るテクスチャ）専用の位置
	Vector3 GetMuzzleFlashLocalOffset() const override { return m_MuzzleFlashLocalOffset; }
	void SetMuzzleFlashLocalOffset(const Vector3& offset) override { m_MuzzleFlashLocalOffset = offset; }
	Vector3 GetMuzzleFlashLocalOffsetAds() const override { return m_MuzzleFlashLocalOffsetAds; }
	void SetMuzzleFlashLocalOffsetAds(const Vector3& offset) override { m_MuzzleFlashLocalOffsetAds = offset; }

	// マズルフラッシュ画像の最大サイズ（ワールド単位）
	float GetMuzzleFlashSize() const override { return m_MuzzleFlashSize; }
	float GetMuzzleFlashSizeAds() const override { return m_MuzzleFlashSizeAds; }

	// この武器の反動・拡散・揺れの個性
	const WeaponRecoilProfile& GetRecoilProfile() const override { return m_RecoilProfile; }
	const WeaponBobProfile& GetBobProfile() const override { return m_BobProfile; }

	void Update(uint64_t delta) override;

	// フルオート：press（押している間）で、連射間隔ごとに撃つ。trigger（押した瞬間）は使わない
	bool TryFire(const Vector3& origin, const Vector3& muzzleWorldPos, const Vector3& direction, IObjectSpawner* spawner, bool press, bool trigger, const FPSCamera* trackedCamera) override;

	// weapon_tuning.ini があれば読み込み、保存されている項目だけをメンバへ反映する
	// ※ BuildTuningDesc()（Resetの戻し先を控える）の「後」にコンストラクタから呼ぶこと
	void LoadTuningFromFile();

	void Reload() override;

	// リロードの速さの倍率（撃破ボーナス）。Reload() で、リロード時間を、この倍率で割る
	void SetReloadSpeedScale(float scale) override { m_ReloadSpeedScale = (scale > 0.01f) ? scale : 1.0f; }

	int  GetCurrentAmmo() const override { return m_currentAmmo; }
	int  GetMagazineCapacity() const override { return static_cast<int>(std::lround(m_MagazineCapacity)); }
	bool IsReloading() const override { return m_isReloading; }
	float GetReloadDuration() const override { return m_reloadDuration; }
	float GetDrawDuration() const override { return m_DrawDuration; }
	const char* GetDisplayName() const override { return "RIFLE"; }

	// 持ち替えで外す時：リロード・連射間隔・マズルフラッシュを止める（弾数はそのまま）
	void CancelActions() override;

	// リロードなどを止めて、弾を満タンにする
	void RefillAmmo() override { CancelActions(); m_currentAmmo = GetMagazineCapacity(); }

private:
	// ---- 数値（APEX LEGENDS のフラットライン。シーズン29の値）----
	float m_FireInterval = 0.1f;				// 秒。毎秒10発
	float m_BulletSpeed = 609.6f;				// m/s（24000 in/s）
	float m_NormalBulletDamage = 20.0f;				// 胴
	float m_HeadshotMultiplier = 1.3f;			// 頭：26
	float m_LegsMultiplier = 0.75f;				// 足：15
	float m_BulletLifetime = 5.0f;

	float m_MagazineCapacity = 30.0f;
	float m_ReloadTimeEmpty = 3.1f;			// 秒。空の時
	float m_ReloadTimeTactical = 2.4f;			// 秒。弾が残っている時（タクティカルリロード）

	float m_AdsZoomMultiplier = 2.0f;

	// 移動速度の低下（%）。0 ＝ 低下なし（ARは、ピストルより重いので、腰撃ちでも、少し遅い）
	float m_MoveSpeedReduction = 10.0f;
	// ADS中の移動速度の低下（%）。ADS中は、この値だけを使う（腰撃ちの値には、重ねない）
	float m_AdsMoveSpeedReduction = 35.0f;

	// ---- 銃モデルのグリップ位置・回転補正 ----
	// ※ 値は、仮。ギズモで合わせて、良い値を、この初期値に書き直すこと
	Vector3 m_GunOffsetPos{ -0.0000f, 0.0058f, -0.0019f };
	Vector3 m_GunOffsetRot{ 1.5551f, 0.8935f, 0.9086f };

	// ---- 腕モデル自身の向き補正（Pitch, Yaw, Roll。ラジアン）----
	// ※ 腕のアニメーションのFBXに焼き込まれた向きのズレを直す値。ギズモ（Arm 対象）かパネルで合わせて、良い値をこの初期値に書き直すこと
	Vector3 m_ArmRotOffset{ 0.0705f, 1.6124f, -0.0233f };

	// ---- 銃モデルの縮尺補正（X/Y/Z 個別）----
	Vector3 m_GunScale{ 0.0100f, 0.0100f, 0.0100f };

	// ---- 腰撃ち時の、腕全体の位置オフセット ----
	Vector3 m_HipfireOffset{ -0.0469f, 0.0529f, -0.0297f };

	// ---- ADS時の、腕全体の位置オフセット ----
	Vector3 m_AdsArmOffset{ -0.2660f, -0.1000f, 0.1404f };
	// ADS時の、腕モデル自身の向き補正値（Pitch, Yaw, Roll。ラジアン）。腰撃ちの m_ArmRotOffset とは別。ADS中は、こちらだけを使う
	// ※ 初期値は m_ArmRotOffset と同じ。ini に保存が無い時は、コンストラクタの LoadTuningFromFile() が、
	//   読み込んだ m_ArmRotOffset をコピーする（調整済みの腰撃ちの値と、見た目が変わらないように）
	Vector3 m_AdsArmRotOffset{ 0.0705f, 1.6124f, -0.1985f };

	// ---- ADS時だけ銃モデルに上乗せするオフセット（視点空間）----
	Vector3 m_AdsGunOffsetPos{ 0.0000f, -0.0270f, 0.0900f };
	Vector3 m_AdsGunOffsetRot{ -0.1461f, -0.0297f, -0.1536f };	// (Pitch, Yaw, Roll) ラジアン

	// ---- スコープモデルの取り付け位置・回転補正 ----
	// ※ 値は、仮（ホロサイト Holo_baked.obj 用）。前のスコープの取り付けの向きから計算した（前＝モデルの -Z 側）。
	//   ギズモで合わせて、良い値を、この初期値に書き直すこと。向きが逆なら、Rot の Yaw を 180° 回す
	Vector3 m_ScopeOffsetPos{ 0.1549f, 0.0011f, -0.1691f };
	Vector3 m_ScopeOffsetRot{ 0.0184f, -1.5325f, 1.5570f };

	// ---- スコープモデルの縮尺補正（X/Y/Z 個別）----
	// ※ ホロサイト（Holo_baked.obj）は、ミリ単位（幅64、高さ72、前後146）なので、0.001 から始める
	Vector3 m_ScopeScale{ 0.0009f, 0.0010f, 0.0010f };

	// ---- スコープのローカル空間内での、覗き穴(レティクル)の位置 ----
	// ※ ホロサイトの窓（ガラスの2枚の板の間の中央）。モデルのミリ単位の座標 ×0.001（X=0、Y=49.3、Z=35.3）
	Vector3 m_ScopeReticleLocalOffset{ 0.0006f, 0.0517f, 0.0353f };

	// ---- 調整パネルに出す値の表 ----
	// ※ コンストラクタで BuildTuningDesc() が作る。「Resetの戻し先」は、その時点の（ソースが持つ）初期値
	WeaponTuningDesc m_TuningDesc;
	void BuildTuningDesc();

	// ※ 調整値のファイルの入出力は、全武器で共有の WeaponTuningPanel::SharedIO() を使う

	// この武器の腕（ライフル用のアニメーション）
	Arms m_Arms;

	// リロードで動くマガジン（モデルと動きは、RetroWeaponPack の Rifle_01_AdditionalMeshes / Rifle_01_Reload）
	ReloadMagazine m_ReloadMagazine;

	// 銃本体の、どの部品（サブセット）を非表示にするか。ビットの i 番目が 1 なら、i 番目の部品を隠す（0 = 全部表示）。
	// ※ スコープ越しに覗く時に、アイアンサイトが邪魔になるので、隠すために使う
	// ※ 初期値は、調整済みの値（weapon_tuning.ini と同じ）。64 = 部品6（Sights_Mesh、アイアンサイト）を隠す。
	//   「Apply All To Source Code」は、整数の値を書き込まないため、ここは手で合わせてある。
	//   ini が無い環境（提出物など）でも、サイトが画面を塞がないようにするため
	int m_GunHiddenMask = 64;

	CStaticMesh m_ScopeMesh;
	CStaticMeshRenderer m_ScopeMeshRenderer;

	// スコープのどのサブセットを非表示にするか（-1 = なし）。LoadModel() で、レンズの部品を自動で選ぶ（ini に保存が無い時）
	// ※ 調整済みの値（weapon_tuning.ini の assaultRifle.holoHiddenSubset）は 0 = Lens。自動選択の結果と同じ
	int m_ScopeHiddenSubset = -1;

	// ---- 反動・拡散の個性 ----
	// ※ 初期値はコンストラクタ（AssaultRifle::AssaultRifle()）で詰めている
	WeaponRecoilProfile m_RecoilProfile;

	// 移動時の揺れ（ヘッドボブ）・呼吸の揺れの個性。値は、WeaponBobProfileの初期値（ピストルと同じ）のまま
	WeaponBobProfile m_BobProfile;

	// 反動パネルの右クリック Reset の戻し先
	WeaponRecoilProfile m_RecoilDefaults;

	// ---- マズルフラッシュ ----
	float m_MuzzleFlashDuration = 0.05f;			// 秒。連射が速いので、ピストルより短い
	float   m_MuzzleFlashTimer = 0.0f;
	Vector3 m_MuzzleLocalOffset{ 59.170f, 0.000f, -16.500f };			// 銃口の位置（銃メッシュのローカル単位。ギズモで合わせる）。初期値は、メッシュの先端（+X側）の頂点の重心から計算した推定値
	Vector3 m_MuzzleFlashLocalOffset{ 59.999f, -2.444f, -23.558f };		// マズルフラッシュ画像専用の位置（銃口の少し前。見ながら調整する）
	Vector3 m_MuzzleFlashLocalOffsetAds{ 60.000f, -0.000f, -20.490f };		// ADS中のマズルフラッシュ画像専用の位置（銃メッシュのローカル単位）。腰撃ちの m_MuzzleFlashLocalOffset とは別。ini に保存が無い時は、読み込んだ腰撃ちの値をコピーする
	float   m_MuzzleFlashSize = 0.300f ;								// マズルフラッシュ画像の最大サイズ（ワールド単位）
	float   m_MuzzleFlashSizeAds = 0.150f ;							// ADS中のマズルフラッシュの最大サイズ。ADSは2倍ズームで大きく見えるため、腰撃ちの半分（見た目の大きさが同じになる値）

	float m_fireTimer = 0.0f;
	int   m_currentAmmo = static_cast<int>(m_MagazineCapacity);

	bool  m_isReloading = false;
	float m_reloadTimer = 0.0f;
	float m_reloadDuration = 0.0f;	// 今のリロードの、全体の長さ（秒）。Reload() で決める
	float m_ReloadSpeedScale = 1.0f;	// リロードの速さの倍率（1.0 ＝ 通常）。Player が、撃破ボーナスの間だけ上げる

	// 取り出し（装備した直後に、腕・銃を持ち上げる動き）の長さ（秒）。調整パネルの Draw Time で調整する
	float m_DrawDuration = 0.6000f ;

	CStaticMesh m_GunMesh;
	CStaticMeshRenderer m_GunMeshRenderer;
};
