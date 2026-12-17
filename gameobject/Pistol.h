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
 *   【この時点(このステップ)でやっていること】
 *     ・TryFire()を呼ぶとBulletを1つ生成してIObjectSpawner経由で登録する
 *     ・連射間隔（m_FireInterval）により、射撃を制限
 *     ・マガジン内の弾を管理（マガジン内は有限、リロードで補充）
 *     ・予備弾数は無限（リロードは必ず発生するが、弾切れで詰むことはない）
 *     ・銃モデル（メッシュ・テクスチャ）の読み込みと、描画用レンダラーの保持
 *     ・腕のボーンに対する銃モデル自体の位置・回転補正値を保持
 *     ・腰撃ち／ADS時の、腕全体の位置オフセットを保持
 *     ・上記のオフセット値を、動作確認用にImGuiスライダーで調整できるようにする
 *       （良い値が見つかったら、下のデフォルト初期値をその数値に書き直す）
 *   【まだやれていないこと（次のステップ以降で追加）】
 *     ・自由に
 */
class Pistol : public IWeapon
{
public:
	// 反動・拡散プロファイル（m_RecoilProfile）の初期値をコンストラクタで詰めるため、
	// = default ではなく実体を用意している
	Pistol();

	// 調整パネルの表（m_TuningDesc）が、自分のメンバへのポインタを持つので、コピー・ムーブはしない
	Pistol(const Pistol&) = delete;
	Pistol& operator=(const Pistol&) = delete;

	void LoadModel() override;

	Arms& GetArms() override { return m_Arms; }

	CStaticMeshRenderer& GetGunMeshRenderer() override { return m_GunMeshRenderer; }
	CStaticMeshRenderer* GetMagazineMeshRenderer() override { return &m_ReloadMagazine.GetRenderer(); }

	// 銃モデルを、腕のボーン（hand_item_r）に対してどれだけ位置・回転補正するかを取得する
	// ※ このピストルのグリップ形状に合わせた値。動作確認用に実行中は書き換え可能にしている
	Vector3 GetGunOffsetPos() const override { return m_GunOffsetPos; }
	Vector3 GetGunOffsetRot() const override { return m_GunOffsetRot; }

	// E-6：ビューポートギズモからの書き込み用。メンバへ代入するだけ（ini保存はしない）
	void SetGunOffsetPos(const Vector3& pos) override { m_GunOffsetPos = pos; }
	void SetGunOffsetRot(const Vector3& rot) override { m_GunOffsetRot = rot; }

	// 腕モデル自身の向き補正値。ビューポートギズモ（Arm 対象）からの書き込み用は、メンバへ代入するだけ（ini保存はしない）
	Vector3 GetArmRotationOffset() const override { return m_ArmRotOffset; }
	void SetArmRotationOffset(const Vector3& rot) override { m_ArmRotOffset = rot; }

	// 銃モデルの縮尺補正値（X/Y/Z 個別）を取得・設定する
	// ※ 動作確認用に実行中は書き換え可能。Set はギズモの Scale ハンドル用（ini保存なし）
	Vector3 GetGunScale() const override { return m_GunScale; }
	void SetGunScale(const Vector3& scale) override { m_GunScale = scale; }

	// 腰撃ち時の、腕(ViewModel)全体の位置オフセットを取得する
	// ※ (forwardOffset, rightOffset, upOffset)をVector3にまとめている
	Vector3 GetHipfireOffset() const override { return m_HipfireOffset; }

	// E-6：ビューポートギズモ（Arm 対象）からの書き込み用。メンバへ代入するだけ（ini保存はしない）
	void SetHipfireOffset(const Vector3& offset) override { m_HipfireOffset = offset; }

	// ADS時の、腕(ViewModel)全体の位置オフセットを取得・設定する
	// ※ 動作確認用に実行中は書き換え可能。Setはメンバ代入のみ（ini保存はしない。ギズモのMoveから
	//   毎フレーム呼ばれるため、保存は別途SaveAdsArmOffsetToFile()で行う）
	Vector3 GetAdsArmOffset() const override { return m_AdsArmOffset; }
	void SetAdsArmOffset(const Vector3& offset) override { m_AdsArmOffset = offset; }
	Vector3 GetAdsArmRotationOffset() const override { return m_AdsArmRotOffset; }
	void SetAdsArmRotationOffset(const Vector3& rot) override { m_AdsArmRotOffset = rot; }

	// 「Align sight to center」ボタンで確定した値を weapon_tuning.ini へ保存する
	void SaveAdsArmOffsetToFile() override;

	// ADS時だけ銃モデルに上乗せする位置・回転オフセットを取得する
	// ※ 動作確認用に実行中は書き換え可能
	Vector3 GetAdsGunOffsetPos() const override { return m_AdsGunOffsetPos; }
	Vector3 GetAdsGunOffsetRot() const override { return m_AdsGunOffsetRot; }

	// スコープモデルの描画用レンダラーを取得する
	CStaticMeshRenderer& GetScopeMeshRenderer() override { return m_ScopeMeshRenderer; }

	// 銃本体に対する、スコープの取り付け位置・回転補正を取得する
	// ※ 動作確認用に実行中は書き換え可能にしている
	Vector3 GetScopeOffsetPos() const override { return m_ScopeOffsetPos; }
	Vector3 GetScopeOffsetRot() const override { return m_ScopeOffsetRot; }

	// E-6：ビューポートギズモからの書き込み用。メンバへ代入するだけ（ini保存はしない）
	void SetScopeOffsetPos(const Vector3& pos) override { m_ScopeOffsetPos = pos; }
	void SetScopeOffsetRot(const Vector3& rot) override { m_ScopeOffsetRot = rot; }

	// スコープモデルの縮尺補正値（X/Y/Z 個別）を取得する
	// ※ 動作確認用に実行中は書き換え可能にしている
	Vector3 GetScopeScale() const override { return m_ScopeScale; }

	// E-6：ビューポートギズモの Scale ハンドルからの書き込み用。メンバへ代入するだけ（ini保存はしない）
	void SetScopeScale(const Vector3& scale) override { m_ScopeScale = scale; }

	// スコープのローカル空間内で、実際に覗き穴(レティクル)がある位置を取得・設定する
	// ※ 動作確認用に実行中は書き換え可能。Set はギズモの Reticle ハンドル用（ini保存なし）
	Vector3 GetScopeReticleLocalOffset() const override { return m_ScopeReticleLocalOffset; }
	void SetScopeReticleLocalOffset(const Vector3& offset) override { m_ScopeReticleLocalOffset = offset; }

	// ADS時のズーム倍率を取得する
	// ※ ごく小さな倍率（APEX の1倍スコープのような、わずかに拡大する程度）。値は m_AdsZoomMultiplier で決める
	float GetAdsZoomMultiplier() const override { return m_AdsZoomMultiplier; }

	// 持っている間の、移動速度の低下（%）。腰撃ち中と、ADS中で、別の値
	float GetMoveSpeedReductionPercent() const override { return m_MoveSpeedReduction; }
	float GetAdsMoveSpeedReductionPercent() const override { return m_AdsMoveSpeedReduction; }

	// 動作確認用：調整パネルに出す値の表を返す（描画・保存・読み込みは、共通の WeaponTuningPanel が行う）
	WeaponTuningDesc* GetTuningDesc() override { return &m_TuningDesc; }

	// 発砲で後退中のスライドの、今フレームのローカルオフセット（銃メッシュのローカル単位）
	Vector3 GetSlideLocalOffset() const override { return m_SlideTravel * m_SlideCycle; }

	// マズルフラッシュの今の明るさ（0〜1）。m_MuzzleFlashTimerの残りをUpdate()で減衰させる
	float GetMuzzleFlashAlpha() const override { return m_MuzzleFlashTimer / m_MuzzleFlashDuration; }

	// マズル（銃口）の位置（銃メッシュのローカル単位。GetSlideLocalOffsetと同じ空間）
	Vector3 GetMuzzleLocalOffset() const override { return m_MuzzleLocalOffset; }

	// E-6：ビューポートギズモ（Muzzle対象）からの書き込み用。メンバへ代入するだけ（ini保存はしない）
	void SetMuzzleLocalOffset(const Vector3& offset) override { m_MuzzleLocalOffset = offset; }

	// マズルフラッシュ（画面に貼るテクスチャ）専用の位置（銃メッシュのローカル単位）
	Vector3 GetMuzzleFlashLocalOffset() const override { return m_MuzzleFlashLocalOffset; }

	// E-6：ビューポートギズモ（MuzzleFlash対象）からの書き込み用。メンバへ代入するだけ（ini保存はしない）
	void SetMuzzleFlashLocalOffset(const Vector3& offset) override { m_MuzzleFlashLocalOffset = offset; }
	Vector3 GetMuzzleFlashLocalOffsetAds() const override { return m_MuzzleFlashLocalOffsetAds; }
	void SetMuzzleFlashLocalOffsetAds(const Vector3& offset) override { m_MuzzleFlashLocalOffsetAds = offset; }

	// マズルフラッシュ画像の最大サイズ（ワールド単位）
	float GetMuzzleFlashSize() const override { return m_MuzzleFlashSize; }
	float GetMuzzleFlashSizeAds() const override { return m_MuzzleFlashSizeAds; }

	// この武器の反動・拡散の個性を取得する
	// ※ 実行中はImGuiスライダーで m_RecoilProfile を書き換えられるようにしている
	const WeaponRecoilProfile& GetRecoilProfile() const override { return m_RecoilProfile; }

	// この武器の、移動時の揺れ（ヘッドボブ）の個性を取得する
	const WeaponBobProfile& GetBobProfile() const override { return m_BobProfile; }

	void Update(uint64_t delta) override;

	bool TryFire(const Vector3& origin, const Vector3& muzzleWorldPos, const Vector3& direction, IObjectSpawner* spawner, bool press, bool trigger, const FPSCamera* trackedCamera) override;

	// weapon_tuning.ini があれば読み込み、保存されている項目だけをメンバへ反映する
	// ※ BuildTuningDesc()（Resetの戻し先を控える）の「後」にコンストラクタから呼ぶこと
	//   （Resetの戻し先はファイル値ではなくソース初期値にしたいため）
	void LoadTuningFromFile();

	void Reload() override;

	// リロードの速さの倍率（撃破ボーナス）。Reload() で、リロード時間を、この倍率で割る
	void SetReloadSpeedScale(float scale) override { m_ReloadSpeedScale = (scale > 0.01f) ? scale : 1.0f; }

	int  GetCurrentAmmo() const override { return m_currentAmmo; }
	int  GetMagazineCapacity() const override { return static_cast<int>(std::lround(m_MagazineCapacity)); }
	bool IsReloading() const override { return m_isReloading; }
	float GetReloadDuration() const override { return m_reloadDuration; }
	float GetDrawDuration() const override { return m_DrawDuration; }
	const char* GetDisplayName() const override { return "PISTOL"; }

	// 持ち替えで外す時：リロード・連射間隔・スライド・マズルフラッシュを止める（弾数はそのまま）
	void CancelActions() override;

	// リロードなどを止めて、弾を満タンにする
	void RefillAmmo() override { CancelActions(); m_currentAmmo = GetMagazineCapacity(); }

private:
	float m_FireInterval = 0.33f;
	float m_BulletSpeed = 250.0f;
	float m_NormalBulletDamage = 50.0f;
	float m_HeadshotMultiplier = 1.5f;	// ヘッドショットのダメージ倍率（通常ダメージに掛ける）
	float m_LegsMultiplier = 0.9f;		// 敵の足に当たった時のダメージ倍率（通常ダメージに掛ける）
	float m_BulletLifetime = 2.5f;

	float m_MagazineCapacity = 9.0f;

	// ADS時のズーム倍率。縦の視野角を、この値で割る（90° ÷ 1.2 ＝ 75°）。1.0 が等倍。
	// ※ AR（2.0）と同じ数え方。画面中央の、実際の拡大率は、1.1 → 約1.15倍、1.2 → 約1.30倍、1.3 → 約1.45倍
	// ※ ADS中のマウス感度は、この値で割って下げる（Player側）。ズームした分、画面が速く動いて見えないようにするため
	float m_AdsZoomMultiplier = 1.2f;

	// 移動速度の低下（%）。0 ＝ 低下なし（ピストルは、軽いので、腰撃ちは、低下なし）
	float m_MoveSpeedReduction = 0.0f;
	// ADS中の移動速度の低下（%）。ADS中は、この値だけを使う（腰撃ちの値には、重ねない）
	float m_AdsMoveSpeedReduction = 15.0f;

	float m_ReloadTime = 1.5f;

	float m_TacticalReloadBonus = 0.3f;

	// ---- 銃モデルのグリップ位置・回転補正 ----
	// ※動作確認用にImGuiスライダーで書き換えられるよう、constexprではなく通常メンバにしている。
	//   良い値が見つかったら、この初期値をその数値に書き直すこと
	Vector3 m_GunOffsetPos{ -0.0036f, -0.0020f, -0.0038f };
	Vector3 m_GunOffsetRot{ 1.4368f, 0.6384f, 0.7135f };

	// ---- 腕モデル自身の向き補正（Pitch, Yaw, Roll。ラジアン）----
	// ※ 腕のアニメーションのFBXに焼き込まれた向きのズレを直す値。ギズモ（Arm 対象）かパネルで合わせて、良い値をこの初期値に書き直すこと
	Vector3 m_ArmRotOffset{ 0.1700f, 1.6300f, -0.1620f };

	// ---- 銃モデルの縮尺補正（X/Y/Z 個別）----
	// ※ Pistol_01.fbx は cm 単位で巨大なので既定は 0.01 倍（旧 Player::UNIT_SCALE_FIX と同値）。
	//   X/Y/Z を別々にできるのは縦横比の調整用。良い値が見つかったらこの初期値を書き直すこと
	Vector3 m_GunScale{ 0.0100f, 0.0100f, 0.0100f };

	// ---- 腰撃ち時の、腕全体の位置オフセット ----
	// ※APEX LEGENDSのウィングマン(胸の高さ・やや右寄りに構える見た目)を参考に調整
	Vector3 m_HipfireOffset{ -0.0855f, -0.0351f, 0.0605f };

	// ---- ADS時の、腕全体の位置オフセット ----
	// ※ (前後, 左右, 上下)。ADS中は腕を非表示にしているので「銃・スコープの土台位置」として使う。
	//   左右・上下は「Align sight to center」ボタンで合わせてから手で微調整する
	Vector3 m_AdsArmOffset{ -0.2584f, -0.1186f, 0.1106f };
	// ADS時の、腕モデル自身の向き補正値（Pitch, Yaw, Roll。ラジアン）。腰撃ちの m_ArmRotOffset とは別。ADS中は、こちらだけを使う
	// ※ 初期値は m_ArmRotOffset と同じ。ini に保存が無い時は、コンストラクタの LoadTuningFromFile() が、
	//   読み込んだ m_ArmRotOffset をコピーする（調整済みの腰撃ちの値と、見た目が変わらないように）
	Vector3 m_AdsArmRotOffset{ 0.1700f, 1.6300f, -0.1620f };

	// ---- ADS時だけ銃モデルに上乗せするオフセット（視点空間）----
	// ※ Pos: X=右, Y=上, Z=前(顔から離れる)。Rot: Pitch=上下傾き, Yaw=左右振り, Roll=バンク。
	//   初期値ゼロ＝ADS中も銃はそのまま。実機で覗き込むポーズに調整する
	Vector3 m_AdsGunOffsetPos{ -0.0150f, -0.0020f, 0.0150f };
	Vector3 m_AdsGunOffsetRot{ 0.0000f, 0.0000f, 0.0000f };	// (Pitch, Yaw, Roll) ラジアン

	// ---- スコープモデルの取り付け位置・回転補正 ----
	// ※ 銃本体とは別素材(ダウンロードした汎用アセット)のため、縮尺・向きが銃と合わない可能性が高い。
	//   動作確認用にImGuiスライダーで書き換えられるよう、通常メンバにしている。
	//   回転の初期値は、素材のfbxがX軸-90度回転(Z-up→Y-up変換)をノード側に持っていたための推定値
	Vector3 m_ScopeOffsetPos{ 0.0234f, -0.0013f, -0.1248f };
	Vector3 m_ScopeOffsetRot{ -0.0552f, 0.0325f, 1.5478f };

	// ---- スコープモデルの縮尺補正（X/Y/Z 個別）----
	// ※ EOTech EXPS3-0 の fbx は Blender 単位で巨大なため、極端に小さい値になる。
	//   X/Y/Z を別々にできるのは、素材の縦横比が銃に合わない時に軸ごとに潰すため。
	//   実機で追い込んだら weapon_tuning.ini の値をここへ書き写すこと
	Vector3 m_ScopeScale{ 0.0007f, 0.0007f, 0.0007f };

	// ---- スコープのローカル空間内での、覗き穴(レティクル)の位置 ----
	// ※ 「Align sight to center」ボタンの基準点。今は画面中央に赤レティクルを直接描いているので
	//   出番は少ないが、Align を使いたい時のために残している
	Vector3 m_ScopeReticleLocalOffset{ -0.0006f, 0.0180f, -0.0205f };

	// ---- 調整パネルに出す値の表 ----
	// ※ コンストラクタで BuildTuningDesc() が作る。「Resetの戻し先」は、その時点の（ソースが持つ）初期値。
	//   ファイルから値を上書きしても、Resetの戻し先はソース値のまま
	WeaponTuningDesc m_TuningDesc;
	void BuildTuningDesc();

	// ---- 調整値の永続化（weapon_tuning.ini）----
	// 行ごとに右クリック > Save to file / Remove from file で編集する。
	// コンストラクタで Load し、共通の WeaponTuningPanel が Save/Remove を反映する
	// ※ 調整値のファイルの入出力は、全武器で共有の WeaponTuningPanel::SharedIO() を使う

	// この武器の腕（ピストル用のアニメーション）
	Arms m_Arms;

	// リロードで動くマガジン（モデルと動きは、RetroWeaponPack の Pistol_01_AdditionalMeshes / Pistol_01_Reload）
	ReloadMagazine m_ReloadMagazine;

	CStaticMesh m_ScopeMesh;
	CStaticMeshRenderer m_ScopeMeshRenderer;

	// スコープのどのサブセットを非表示にするか（-1 = なし）。
	// EOTech EXPS3-0 はガラス専用マテリアルが無く、サブセット2がレンズ相当だったので初期値2で隠す。
	// （別モデルに差し替えた時は実機で番号を探し直すこと）
	int m_ScopeHiddenSubset = 2;

	// ---- 反動・拡散の個性（連射パターン・キック量・拡散量）----
	// ※動作確認用にImGuiスライダーで書き換えられるよう、通常メンバにしている。
	//   初期値はコンストラクタ（Pistol::Pistol()）で詰めている。
	//   良い値が見つかったら、コンストラクタ内の数値をその値に書き直すこと
	WeaponRecoilProfile m_RecoilProfile;

	// 移動時の揺れ（ヘッドボブ）の個性。値は、WeaponBobProfileの初期値（ピストル用の値）のまま
	WeaponBobProfile m_BobProfile;

	// 反動パネルの右クリック Reset の戻し先。コンストラクタで、パターンを詰めた「直後」の
	// m_RecoilProfile を丸ごとコピーして控える（ファイルから上書きされる前のソース値）
	WeaponRecoilProfile m_RecoilDefaults;

	// ---- スライド（銃の上部が発砲で後退→前進する動き）----
	// ※ Pistol_01.fbx の "Slide_Mesh" サブセットだけを、銃モデルのローカル空間で後退させる。
	//   撃った瞬間に m_SlideCycle = 1（＝最大後退）、m_SlideReturnTime 秒で 0 へ戻す。
	int     m_SlideSubsetIndex = -1;					// LoadModel でメッシュ名から探す（-1 = 見つからず＝動かさない）
	float   m_SlideCycle = 0.0f;						// 0 = 前(静止) / 1 = 最大後退
	Vector3 m_SlideTravel{ -2.000f, 0.000f, 0.000f };		// 最大後退時のオフセット（銃メッシュのローカル単位。実機で向き・量を合わせる）
	float   m_SlideReturnTime = 0.070f ;				// 秒。1 → 0 へ戻るのにかかる時間

	// ---- マズルフラッシュ（発砲直後、銃口が短時間だけ光る演出）----
	// ※ 撃った瞬間に m_MuzzleFlashTimer = m_MuzzleFlashDuration（＝最大の明るさ）にし、
	//   Update()で0まで減衰させる。GetMuzzleFlashAlpha()はその割合(0〜1)を返す
	float m_MuzzleFlashDuration = 0.08f;			// 秒。フラッシュが完全に消えるまでの時間
	float   m_MuzzleFlashTimer = 0.0f;
	Vector3 m_MuzzleLocalOffset{ 18.705f, -0.000f, -11.976f };				// 銃口の位置（銃メッシュのローカル単位。実機で位置を合わせる）
	Vector3 m_MuzzleFlashLocalOffset{ 19.785f, -0.433f, -14.137f };			// マズルフラッシュ画像専用の位置（銃メッシュのローカル単位）
	Vector3 m_MuzzleFlashLocalOffsetAds{ 19.785f, -0.433f, -14.137f };		// ADS中のマズルフラッシュ画像専用の位置（銃メッシュのローカル単位）。腰撃ちの m_MuzzleFlashLocalOffset とは別。ini に保存が無い時は、読み込んだ腰撃ちの値をコピーする
	float   m_MuzzleFlashSize = 0.150f ;								// マズルフラッシュ画像の最大サイズ（ワールド単位。発砲直後の大きさ）
	float   m_MuzzleFlashSizeAds = 0.150f ;							// ADS中のマズルフラッシュの最大サイズ（ズームが無いので、初期値は腰撃ちと同じ）

	float m_fireTimer = 0.0f;
	int   m_currentAmmo = static_cast<int>(m_MagazineCapacity);

	bool  m_isReloading = false;
	float m_reloadTimer = 0.0f;
	float m_reloadDuration = 0.0f;	// 今のリロードの、全体の長さ（秒）。Reload() で決める
	float m_ReloadSpeedScale = 1.0f;	// リロードの速さの倍率（1.0 ＝ 通常）。Player が、撃破ボーナスの間だけ上げる

	// 取り出し（装備した直後に、腕・銃を持ち上げる動き）の長さ（秒）。調整パネルの Draw Time で調整する
	float m_DrawDuration = 0.4000f;

	CStaticMesh m_GunMesh;
	CStaticMeshRenderer m_GunMeshRenderer;
};