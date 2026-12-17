#include	"AssaultRifle.h"
#include	"../system/IObjectSpawner.h"
#include	"../gameobject/Bullet.h"
#include	"../gameobject/BulletTracer.h"
#include	"../gameobject/BulletTrack.h"
#include	"../system/CTexture.h"
#include	"../system/DebugUI.h"
#include	"../system/WeaponRecoilProfile.h"
#include	"../system/TuningWidgets.h"
#include	"../system/WeaponTuningPanel.h"
#include	<algorithm>
#include	<cmath>
#include	<memory>
#include	<string>

namespace
{
	// 調整値の一時保存ファイル。作業ディレクトリからの相対パス（Pistol と同じファイルを、全武器で共有する）
	constexpr const char* TUNING_FILE = "weapon_tuning.ini";

	// weapon_tuning.ini 内でのキー名（行ごとの Save/Remove で使う）
	constexpr const char* KEY_FIRE_INTERVAL = "assaultRifle.fireInterval";
	constexpr const char* KEY_BULLET_SPEED = "assaultRifle.bulletSpeed";
	constexpr const char* KEY_NORMAL_DAMAGE = "assaultRifle.normalDamage";
	constexpr const char* KEY_HEADSHOT_MULT = "assaultRifle.headshotMultiplier";
	constexpr const char* KEY_LEGS_MULT = "assaultRifle.legsMultiplier";
	constexpr const char* KEY_BULLET_LIFETIME = "assaultRifle.bulletLifetime";
	constexpr const char* KEY_MAGAZINE = "assaultRifle.magazineCapacity";
	constexpr const char* KEY_ADS_ZOOM = "assaultRifle.adsZoom";
	constexpr const char* KEY_MOVE_REDUCTION = "assaultRifle.moveSpeedReduction";
	constexpr const char* KEY_ADS_MOVE_REDUCTION = "assaultRifle.adsMoveSpeedReduction";
	constexpr const char* KEY_RELOAD_EMPTY = "assaultRifle.reloadTimeEmpty";
	constexpr const char* KEY_RELOAD_TACTICAL = "assaultRifle.reloadTimeTactical";
	constexpr const char* KEY_FLASH_DURATION = "assaultRifle.muzzleFlashDuration";
	constexpr const char* KEY_GUN_POS        = "assaultRifle.gunOffsetPos";
	constexpr const char* KEY_GUN_ROT        = "assaultRifle.gunOffsetRot";		// ラジアン
	constexpr const char* KEY_ARM_ROT        = "assaultRifle.armRotOffset";		// ラジアン
	constexpr const char* KEY_GUN_SCALE      = "assaultRifle.gunScale";
	constexpr const char* KEY_HIPFIRE        = "assaultRifle.hipfireOffset";
	constexpr const char* KEY_ADS_ARM        = "assaultRifle.adsArmOffset";
	constexpr const char* KEY_ADS_ARM_ROT    = "assaultRifle.adsArmRotOffset";	// ラジアン
	constexpr const char* KEY_ADS_GUN_POS    = "assaultRifle.adsGunOffsetPos";
	constexpr const char* KEY_ADS_GUN_ROT    = "assaultRifle.adsGunOffsetRot";	// ラジアン
	// ※ スコープ関係は、ホロサイトに替えた時に、キー名も新しくした（前のスコープの保存値が、新しいモデルに効かないように）
	constexpr const char* KEY_SCOPE_POS      = "assaultRifle.holoOffsetPos";
	constexpr const char* KEY_SCOPE_ROT      = "assaultRifle.holoOffsetRot";	// ラジアン
	constexpr const char* KEY_SCOPE_SCALE    = "assaultRifle.holoScale";
	constexpr const char* KEY_SCOPE_RETICLE  = "assaultRifle.holoReticleLocal";
	constexpr const char* KEY_SCOPE_HIDE     = "assaultRifle.holoHiddenSubset";
	constexpr const char* KEY_GUN_HIDE       = "assaultRifle.gunHiddenMask";		// 銃本体の非表示部品（ビットマスク）
	constexpr const char* KEY_MUZZLE_OFFSET  = "assaultRifle.muzzleLocalOffset";
	constexpr const char* KEY_MUZZLE_FLASH_OFFSET = "assaultRifle.muzzleFlashLocalOffset";
	constexpr const char* KEY_MUZZLE_FLASH_OFFSET_ADS = "assaultRifle.muzzleFlashLocalOffsetAds";
	constexpr const char* KEY_MUZZLE_FLASH_SIZE   = "assaultRifle.muzzleFlashSize";
	constexpr const char* KEY_MUZZLE_FLASH_SIZE_ADS = "assaultRifle.muzzleFlashSizeAds";
	constexpr const char* KEY_DRAW_DURATION       = "assaultRifle.drawDuration";	// 取り出しの長さ（秒）

	// ---- 反動プロファイル用のキー ----
	constexpr const char* KEY_RECOIL_VM_UP_HIP    = "assaultRifle.recoilVmKickUpHip";
	constexpr const char* KEY_RECOIL_VM_BACK_HIP  = "assaultRifle.recoilVmKickBackHip";
	constexpr const char* KEY_RECOIL_VM_PITCH_HIP = "assaultRifle.recoilVmKickPitchHip";
	constexpr const char* KEY_RECOIL_VM_UP_ADS    = "assaultRifle.recoilVmKickUpAds";
	constexpr const char* KEY_RECOIL_VM_BACK_ADS  = "assaultRifle.recoilVmKickBackAds";
	constexpr const char* KEY_RECOIL_VM_PITCH_ADS = "assaultRifle.recoilVmKickPitchAds";
	constexpr const char* KEY_RECOIL_CAM_SCALE     = "assaultRifle.recoilCameraScale";
	constexpr const char* KEY_RECOIL_CAM_SCALE_ADS = "assaultRifle.recoilCameraScaleAds";
	constexpr const char* KEY_RECOIL_DIFF_BASE = "assaultRifle.recoilDiffusionBase";
	constexpr const char* KEY_RECOIL_DIFF_KICK = "assaultRifle.recoilDiffusionKick";
	constexpr const char* KEY_RECOIL_DIFF_MAX  = "assaultRifle.recoilDiffusionMax";
	constexpr const char* KEY_RECOIL_DIFF_AIR  = "assaultRifle.recoilDiffusionAir";
	constexpr const char* KEY_RECOIL_PAT_COUNT = "assaultRifle.recoilPatternCount";
	constexpr const char* KEY_RECOIL_PATTERN   = "assaultRifle.recoilPattern";
}

// 反動・拡散プロファイルの初期値を詰める。
// ※ 見た目の反動・拡散の値は、仮の叩き台。調整パネルで、撃ちながら詰める
AssaultRifle::AssaultRifle()
{
	// ---- ビューモデル反動：1発ぶんのインパルス ----
	// ※ 連射が速い（毎秒10発）ので、ピストルより小さくしている（仮）
	{
		constexpr float D2R = 3.14159265358979f / 180.0f;
		m_RecoilProfile.vmKickUpHip    = 0.0060f ;
		m_RecoilProfile.vmKickBackHip  = 0.0040f ;
		m_RecoilProfile.vmKickPitchHip = 1.50f * D2R ;
		m_RecoilProfile.vmKickUpAds    = 0.0025f ;
		m_RecoilProfile.vmKickBackAds  = 0.0025f ;
		m_RecoilProfile.vmKickPitchAds = 0.00f * D2R ;
	}

	// パターン全体の倍率（腰撃ち・ADS共通）
	m_RecoilProfile.cameraRecoilScale = 0.8000f ;

	// ADS中、カメラ反動パターンの大きさに掛ける倍率。
	// ※ ARのパターンは、合計で約15.6°と大きいので、1.0（腰撃ちと同じ）から始める
	m_RecoilProfile.cameraRecoilScaleAds = 1.0000f ;

	// ADS中は、腕の発砲アニメーションを再生しない（銃は動かさず、視点の反動だけで表現する）
	m_RecoilProfile.fireAnimInAds = false;

	// ---- カメラ反動パターン（フラットラインの軌跡）----
	// ※ pattern[i] は「連射 i 発目」にカメラを動かす量（度。pitch+ = 上, yaw+ = 右）。
	//   元の画像は「n発目の弾の着弾位置（ピクセル）」なので、次の弾との差を、1ピクセル＝0.054°で角度にした。
	//   30発目は、29発目と同じ。左へ寄ってから、右へ戻る軌跡。パネルの2D図で、元の画像と見比べて詰める
	{
		constexpr float D2R = 3.14159265358979f / 180.0f;	// 度 → ラジアン
		const RecoilPatternPoint patternDeg[] =
		{
			{ 1.94f, -0.43f },
			{ 0.65f, -0.11f },
			{ 1.24f, -0.97f },
			{ 0.92f, -0.54f },
			{ 1.19f, -0.38f },
			{ 1.19f, 0.00f },
			{ 0.32f, 0.38f },
			{ -0.43f, 1.08f },
			{ 0.16f, -0.11f },
			{ 0.22f, 0.65f },
			{ 0.86f, 0.16f },
			{ 0.27f, -0.43f },
			{ 0.76f, -1.57f },
			{ -0.16f, 0.54f },
			{ -0.05f, -1.40f },
			{ 0.22f, -0.43f },
			{ 1.03f, -0.22f },
			{ 1.03f, -0.32f },
			{ 0.59f, -0.65f },
			{ 0.22f, -1.08f },
			{ 0.11f, -0.38f },
			{ 0.76f, 0.11f },
			{ 0.43f, 0.70f },
			{ 0.32f, 0.38f },
			{ 0.38f, 0.97f },
			{ 0.27f, 0.70f },
			{ -0.22f, 0.76f },
			{ 0.54f, 0.27f },
			{ 0.81f, 0.43f },
			{ 0.81f, 0.43f },
		};
		m_RecoilProfile.patternCount = static_cast<int>(sizeof(patternDeg) / sizeof(patternDeg[0]));
		for (int i = 0; i < m_RecoilProfile.patternCount; ++i)
		{
			m_RecoilProfile.pattern[i] = RecoilPatternPoint{ patternDeg[i].pitch * D2R, patternDeg[i].yaw * D2R };
		}
	}

	// ---- 腰撃ち拡散 ----
	// ※ フラットラインの値（静止4.5°、1発ごとに +0.2°、増加の上限 +2.0°）を、角度のtanにした値
	//   ただし、基礎の拡散は、実機で試して広すぎたため、0.0787 から 0.035（約2.0°）へ下げた
	m_RecoilProfile.diffusionBase = 0.0350f ;
	m_RecoilProfile.diffusionKick = 0.0035f ;
	m_RecoilProfile.diffusionMax  = 0.0350f ;
	m_RecoilProfile.diffusionAir  = 0.0500f ;	// 空中（ジャンプ中）は、拡散に、これを足す

	// ---- 反動パネルの右クリック Reset 用に、パターンを詰めた「直後」の状態を控える ----
	// ※ この下の LoadTuningFromFile() でファイル値に上書きされても、Reset の戻し先はソース値のまま
	m_RecoilDefaults = m_RecoilProfile;

	// ---- 調整パネルに出す値の表を作る ----
	// ※ 表は、この時点のメンバの値を「Resetの戻し先」として控える。
	//   ファイルの値で上書きされる前（次の LoadTuningFromFile の前）に作ること
	BuildTuningDesc();

	// ---- 前回の調整値があれば読み込む ----
	LoadTuningFromFile();
}

// weapon_tuning.ini があれば読み込み、保存されている項目だけをメンバへ反映する
// ※ 読み込みの中身は、調整パネルと同じ表（m_TuningDesc）を見て、共通の WeaponTuningPanel が行う
void AssaultRifle::LoadTuningFromFile()
{
	WeaponTuningPanel::LoadFromFile(m_TuningDesc);

	// ini でマガジン弾数が変わっていた時は、手持ちの弾も、その弾数に合わせる（起動直後は、満タン）
	m_currentAmmo = GetMagazineCapacity();

	// ADS Arm Rot の保存が ini に無い時は、読み込んだ Arm Rot（腰撃ち）をコピーする
	// ※ ヘッダーの初期値のままだと、調整済みの Arm Rot と違う値になり、ADS の腕の向きが変わってしまうため
	// ※ ただし、ini そのものが無い時（提出物など）は、何もしない。ヘッダーの初期値（「Apply All To Source Code」で
	//   書き込んだ、ADS専用の調整値）を、腰撃ちの値で上書きして、ADSの見た目が壊れてしまうため
	const bool iniExists = WeaponTuningPanel::SharedIO().Count() > 0;
	if (iniExists && !WeaponTuningPanel::SharedIO().HasKey(KEY_ADS_ARM_ROT))
	{
		m_AdsArmRotOffset = m_ArmRotOffset;
	}

	// ADS用のマズルフラッシュの位置も、ini に保存が無い時は、読み込んだ腰撃ちの値をコピーする（見た目が変わらないように）
	if (iniExists && !WeaponTuningPanel::SharedIO().HasKey(KEY_MUZZLE_FLASH_OFFSET_ADS))
	{
		m_MuzzleFlashLocalOffsetAds = m_MuzzleFlashLocalOffset;
	}

	// ここまでに武器側が決めた値（上のコピーなど）は、触っていない値なので、"変更あり" にしない
	WeaponTuningPanel::RememberDerivedValues(m_TuningDesc);
}

// 調整パネルに出す値の表を作る（描画・保存・読み込み・ソースへの書き戻しは、共通の WeaponTuningPanel が行う）
// ※ 「Apply All To Source Code」は、コンストラクタから LoadTuningFromFile までの範囲を書き換える。
//   この関数は、コンストラクタの範囲の外（LoadTuningFromFile の後ろ）に置くこと
void AssaultRifle::BuildTuningDesc()
{
	using Src = TuningItem::Source;

	WeaponTuningDesc& d = m_TuningDesc;
	d.name = "AssaultRifle";
	d.className = "AssaultRifle";
	d.cppPath = __FILE__;
	d.headerName = "AssaultRifle.h";
	d.iniPath = TUNING_FILE;
	d.io = &WeaponTuningPanel::SharedIO();

	d.recoil = &m_RecoilProfile;
	d.recoilDefaults = &m_RecoilDefaults;
	d.recoilPatternCountKey = KEY_RECOIL_PAT_COUNT;
	d.recoilPatternKey = KEY_RECOIL_PATTERN;

	// int の値（ini には float 1つとして保存する）。表示は、下の各グループの独自の描画で行う
	d.ints.clear();
	d.ints.push_back(TuningInt{ KEY_SCOPE_HIDE, &m_ScopeHiddenSubset, true, "m_ScopeHiddenSubset" });
	d.ints.push_back(TuningInt{ KEY_GUN_HIDE, &m_GunHiddenMask, true, "m_GunHiddenMask" });

	d.groups.clear();

	// ---- 性能（連射・弾・ダメージ・マガジン・リロード・ADSの倍率・マズルフラッシュの時間）----
	// ※ 以前は定数（static constexpr）だったが、調整パネルで変えられるよう、メンバ変数にした
	{
		TuningGroup g;
		g.title = "アサルトライフル - 性能";
		g.items.push_back(TuningItem::MakeScalar("連射間隔（秒）##AssaultRifle", KEY_FIRE_INTERVAL, m_FireInterval, m_FireInterval,
			0.005f, 0.01f, 5.0f, "%.3f", Src::Header, "m_FireInterval", 3)
			.Tip("次の1発を撃てるまでの時間。小さいほど、速く連射できる"));
		g.items.push_back(TuningItem::MakeScalar("弾速（m/秒）##AssaultRifle", KEY_BULLET_SPEED, m_BulletSpeed, m_BulletSpeed,
			1.0f, 1.0f, 5000.0f, "%.1f", Src::Header, "m_BulletSpeed", 1)
			.Tip("弾が飛ぶ速さ。大きいほど、当たるまでの時間が短い"));
		g.items.push_back(TuningItem::MakeScalar("胴のダメージ##AssaultRifle", KEY_NORMAL_DAMAGE, m_NormalBulletDamage, m_NormalBulletDamage,
			0.5f, 1.0f, 1000.0f, "%.0f", Src::Header, "m_NormalBulletDamage", 1)
			.Tip("胴に当たった時のダメージ。頭・足は、これに倍率が掛かる。小数は、四捨五入される"));
		g.items.push_back(TuningItem::MakeScalar("ヘッドショット倍率##AssaultRifle", KEY_HEADSHOT_MULT, m_HeadshotMultiplier, m_HeadshotMultiplier,
			0.01f, 0.0f, 10.0f, "%.2f", Src::Header, "m_HeadshotMultiplier", 2)
			.Tip("頭に当たった時の、ダメージの倍率"));
		g.items.push_back(TuningItem::MakeScalar("足の倍率##AssaultRifle", KEY_LEGS_MULT, m_LegsMultiplier, m_LegsMultiplier,
			0.01f, 0.0f, 10.0f, "%.2f", Src::Header, "m_LegsMultiplier", 2)
			.Tip("足に当たった時の、ダメージの倍率"));
		g.items.push_back(TuningItem::MakeScalar("弾の寿命（秒）##AssaultRifle", KEY_BULLET_LIFETIME, m_BulletLifetime, m_BulletLifetime,
			0.05f, 0.1f, 30.0f, "%.2f", Src::Header, "m_BulletLifetime", 2)
			.Tip("当たらずに、この秒数が経つと、弾が消える"));
		g.items.push_back(TuningItem::MakeScalar("マガジン弾数（発）##AssaultRifle", KEY_MAGAZINE, m_MagazineCapacity, m_MagazineCapacity,
			0.1f, 1.0f, 500.0f, "%.0f", Src::Header, "m_MagazineCapacity", 1)
			.Tip("1つのマガジンの弾数。下げると、手持ちの弾が、新しい弾数に切り詰められる。上げた分は、次のリロードから反映される"));
		g.items.push_back(TuningItem::MakeScalar("ADSの倍率##AssaultRifle", KEY_ADS_ZOOM, m_AdsZoomMultiplier, m_AdsZoomMultiplier,
			0.01f, 1.0f, 10.0f, "%.2f", Src::Header, "m_AdsZoomMultiplier", 2)
			.Tip("のぞき込んだ時のズーム。1.0 が等倍"));
		g.items.push_back(TuningItem::MakeScalar("移動速度の低下（%）##AssaultRifle", KEY_MOVE_REDUCTION, m_MoveSpeedReduction, m_MoveSpeedReduction,
			0.5f, 0.0f, 90.0f, "%.1f", Src::Header, "m_MoveSpeedReduction", 1)
			.Tip("この武器を持っている間、移動が何%遅くなるか。歩き・走り・しゃがみ歩きに、同じ割合で効く。0 なら、遅くならない。揺れも、遅くなった分、小さく・ゆっくりになる"));
		g.items.push_back(TuningItem::MakeScalar("ADS中の移動速度の低下（%）##AssaultRifle", KEY_ADS_MOVE_REDUCTION, m_AdsMoveSpeedReduction, m_AdsMoveSpeedReduction,
			0.5f, 0.0f, 90.0f, "%.1f", Src::Header, "m_AdsMoveSpeedReduction", 1)
			.Tip("のぞき込んでいる間の、移動が何%遅くなるか。ADS中は、この値だけを使う（上の値には重ねない）"));
		g.items.push_back(TuningItem::MakeScalar("空の時のリロード時間（秒）##AssaultRifle", KEY_RELOAD_EMPTY, m_ReloadTimeEmpty, m_ReloadTimeEmpty,
			0.02f, 0.1f, 10.0f, "%.2f", Src::Header, "m_ReloadTimeEmpty", 2)
			.Tip("弾が空の時の、リロードにかかる時間"));
		g.items.push_back(TuningItem::MakeScalar("弾が残っている時のリロード時間（秒）##AssaultRifle", KEY_RELOAD_TACTICAL, m_ReloadTimeTactical, m_ReloadTimeTactical,
			0.02f, 0.1f, 10.0f, "%.2f", Src::Header, "m_ReloadTimeTactical", 2)
			.Tip("弾が残っている時（タクティカルリロード）の、リロードにかかる時間"));
		d.groups.push_back(std::move(g));
	}

	// ---- 銃のグリップ補正 ----
	{
		TuningGroup g;
		g.title = "アサルトライフル - 銃の位置合わせ";
		g.items.push_back(TuningItem::MakeVec3("銃の位置##AssaultRifle", KEY_GUN_POS, m_GunOffsetPos, 0.001f, "%.3f", "m_GunOffsetPos", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("銃の回転（上下／左右／傾き・度）##AssaultRifle", KEY_GUN_ROT, m_GunOffsetRot, 0.5f, "m_GunOffsetRot", 4));
		g.items.push_back(TuningItem::MakeVec3("銃の大きさ（X/Y/Z）##AssaultRifle", KEY_GUN_SCALE, m_GunScale, 0.0005f, "%.4f", "m_GunScale", 4));
		// ---- 銃本体の部品の非表示（アイアンサイトなど、スコープ越しの視界を塞ぐ部品を探す用）----
		g.post = [this]()
		{
			ImGui::TextDisabled("銃の部品を隠す（チェックで隠す）");
			const int subsetCount = m_GunMeshRenderer.GetSubsetCount();
			bool changed = false;
			for (int i = 0; i < subsetCount; ++i)
			{
				bool hidden = (m_GunHiddenMask & (1 << i)) != 0;
				const std::string label = std::to_string(i) + ": " + m_GunMeshRenderer.GetSubsetMeshName(i) + "##GunHide" + std::to_string(i);
				if (ImGui::Checkbox(label.c_str(), &hidden))
				{
					m_GunHiddenMask = hidden ? (m_GunHiddenMask | (1 << i)) : (m_GunHiddenMask & ~(1 << i));
					changed = true;
				}
			}
			if (changed)
			{
				// 変更のたびに weapon_tuning.ini へ保存（次回起動時も復元される）
				float maskValue = static_cast<float>(m_GunHiddenMask);
				WeaponTuningPanel::SharedIO().SetFloats(KEY_GUN_HIDE, &maskValue, 1);
				WeaponTuningPanel::SharedIO().Save(TUNING_FILE);
			}
		};
		d.groups.push_back(std::move(g));
	}

	// ---- マズルフラッシュ ----
	{
		TuningGroup g;
		g.title = "アサルトライフル - マズルフラッシュ";
		g.spacingBefore = true;
		g.effectsPage = true;	// 「射撃の演出」のページに出す
		g.items.push_back(TuningItem::MakeVec3("銃口の位置##AssaultRifle", KEY_MUZZLE_OFFSET, m_MuzzleLocalOffset, 0.05f, "%.3f", "m_MuzzleLocalOffset", 3));
		g.items.push_back(TuningItem::MakeVec3("マズルフラッシュの位置##AssaultRifle", KEY_MUZZLE_FLASH_OFFSET, m_MuzzleFlashLocalOffset, 0.05f, "%.3f", "m_MuzzleFlashLocalOffset", 3));
		g.items.push_back(TuningItem::MakeVec3("マズルフラッシュの位置（ADS）##AssaultRifle", KEY_MUZZLE_FLASH_OFFSET_ADS, m_MuzzleFlashLocalOffsetAds, 0.05f, "%.3f", "m_MuzzleFlashLocalOffsetAds", 3));
		g.items.push_back(TuningItem::MakeScalar("マズルフラッシュの大きさ##AssaultRifle", KEY_MUZZLE_FLASH_SIZE, m_MuzzleFlashSize, m_MuzzleFlashSize,
			0.005f, 0.01f, 2.0f, "%.3f", Src::Header, "m_MuzzleFlashSize", 3));
		g.items.push_back(TuningItem::MakeScalar("マズルフラッシュの大きさ（ADS）##AssaultRifle", KEY_MUZZLE_FLASH_SIZE_ADS, m_MuzzleFlashSizeAds, m_MuzzleFlashSizeAds,
			0.005f, 0.01f, 2.0f, "%.3f", Src::Header, "m_MuzzleFlashSizeAds", 3));
		g.items.push_back(TuningItem::MakeScalar("マズルフラッシュの時間（秒）##AssaultRifle", KEY_FLASH_DURATION, m_MuzzleFlashDuration, m_MuzzleFlashDuration,
			0.005f, 0.01f, 1.0f, "%.3f", Src::Header, "m_MuzzleFlashDuration", 3)
			.Tip("発砲の光が、消えるまでの時間"));
		g.post = [this]()
		{
			ImGui::TextDisabled("フラッシュの明るさ: %.2f", GetMuzzleFlashAlpha());
		};
		d.groups.push_back(std::move(g));
	}

	// ---- 取り出し ----
	{
		TuningGroup g;
		g.title = "アサルトライフル - 取り出し";
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeScalar("取り出しの時間（秒）##AssaultRifle", KEY_DRAW_DURATION, m_DrawDuration, m_DrawDuration,
			0.01f, 0.05f, 3.0f, "%.2f", Src::Header, "m_DrawDuration", 4));
		d.groups.push_back(std::move(g));
	}

	// ---- 腕の位置 ----
	{
		TuningGroup g;
		g.title = "アサルトライフル - 腕（腰撃ち／ADS）";
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeVec3("腰撃ちの腕の位置##AssaultRifle", KEY_HIPFIRE, m_HipfireOffset, 0.001f, "%.3f", "m_HipfireOffset", 4));
		// 腰撃ち用の腕の向き（ini のキーは、従来の Arm Rot と同じ。保存済みの値は、そのまま引き継がれる）
		g.items.push_back(TuningItem::MakeVec3Degrees("腰撃ちの腕の回転（上下／左右／傾き・度）##AssaultRifle", KEY_ARM_ROT, m_ArmRotOffset, 0.5f, "m_ArmRotOffset", 4));
		g.items.push_back(TuningItem::MakeVec3("ADSの腕の位置##AssaultRifle", KEY_ADS_ARM, m_AdsArmOffset, 0.001f, "%.3f", "m_AdsArmOffset", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("ADSの腕の回転（上下／左右／傾き・度）##AssaultRifle", KEY_ADS_ARM_ROT, m_AdsArmRotOffset, 0.5f, "m_AdsArmRotOffset", 4));
		d.groups.push_back(std::move(g));
	}

	// ---- ADS 時だけ銃モデルに上乗せするオフセット ----
	{
		TuningGroup g;
		g.title = "アサルトライフル - ADS時の銃の位置（ADSのみ）";
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeVec3("ADS時の銃の位置（右／上／前）##AssaultRifle", KEY_ADS_GUN_POS, m_AdsGunOffsetPos, 0.001f, "%.3f", "m_AdsGunOffsetPos", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("ADS時の銃の回転（上下／左右／傾き・度）##AssaultRifle", KEY_ADS_GUN_ROT, m_AdsGunOffsetRot, 0.5f, "m_AdsGunOffsetRot", 4));
		d.groups.push_back(std::move(g));
	}

	// ---- スコープ ----
	{
		TuningGroup g;
		g.title = "アサルトライフル - ホロサイトの位置";
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeVec3("ホロサイトの位置##AssaultRifle", KEY_SCOPE_POS, m_ScopeOffsetPos, 0.001f, "%.3f", "m_ScopeOffsetPos", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("ホロサイトの回転（上下／左右／傾き・度）##AssaultRifle", KEY_SCOPE_ROT, m_ScopeOffsetRot, 0.5f, "m_ScopeOffsetRot", 4));
		TuningItem scopeScale = TuningItem::MakeVec3("ホロサイトの大きさ（X/Y/Z）##AssaultRifle", KEY_SCOPE_SCALE, m_ScopeScale, 0.0002f, "%.4f", "m_ScopeScale", 4);
		scopeScale.allowScalarFallback = true;	// 旧フォーマット（1値のみ）で保存されていても読めるように
		g.items.push_back(std::move(scopeScale));
		g.items.push_back(TuningItem::MakeVec3("照準点の位置（黄色マーカー）##AssaultRifle", KEY_SCOPE_RETICLE, m_ScopeReticleLocalOffset, 0.001f, "%.3f", "m_ScopeReticleLocalOffset", 4));
		// ---- スコープのサブセット非表示（レンズを塞がないように探す用）----
		g.post = [this]()
		{
			int subsetCount = m_ScopeMeshRenderer.GetSubsetCount();
			if (TuningWidgets::DragInt("隠す部品番号##AssaultRifle", m_ScopeHiddenSubset, -1, subsetCount - 1))
			{
				// 変更のたびに weapon_tuning.ini へ保存（次回起動時も復元される）
				float hiddenValue = static_cast<float>(m_ScopeHiddenSubset);
				WeaponTuningPanel::SharedIO().SetFloats(KEY_SCOPE_HIDE, &hiddenValue, 1);
				WeaponTuningPanel::SharedIO().Save(TUNING_FILE);
			}
			if (m_ScopeHiddenSubset >= 0 && m_ScopeHiddenSubset < subsetCount)
			{
				ImGui::SameLine();
				ImGui::TextDisabled("(%s)", m_ScopeMeshRenderer.GetSubsetMaterialName(m_ScopeHiddenSubset));
			}
		};
		d.groups.push_back(std::move(g));
	}

	// ---- 反動プロファイル（ビューモデルの1発ぶんのキック・拡散。ADS・腰撃ちで独立）----
	d.recoilGroups.clear();
	{
		TuningGroup g;
		g.title = "腰撃ちの反動（銃の動き）";
		g.disabledTitle = true;
		g.items.push_back(TuningItem::MakeScalar("跳ね上がり（m）##RecoilHip", KEY_RECOIL_VM_UP_HIP, m_RecoilProfile.vmKickUpHip, m_RecoilDefaults.vmKickUpHip,
			0.001f, 0.0f, 0.2f, "%.4f", Src::Ctor, "m_RecoilProfile.vmKickUpHip", 4));
		g.items.push_back(TuningItem::MakeScalar("後ろへの反動（m）##RecoilHip", KEY_RECOIL_VM_BACK_HIP, m_RecoilProfile.vmKickBackHip, m_RecoilDefaults.vmKickBackHip,
			0.001f, 0.0f, 0.2f, "%.4f", Src::Ctor, "m_RecoilProfile.vmKickBackHip", 4));
		g.items.push_back(TuningItem::MakeScalarDegrees("銃口の跳ね上がり角（度）##RecoilHip", KEY_RECOIL_VM_PITCH_HIP, m_RecoilProfile.vmKickPitchHip, m_RecoilDefaults.vmKickPitchHip,
			0.1f, Src::Ctor, "m_RecoilProfile.vmKickPitchHip", 2));
		d.recoilGroups.push_back(std::move(g));
	}
	{
		TuningGroup g;
		g.title = "ADSの反動（銃の動き）";
		g.disabledTitle = true;
		g.items.push_back(TuningItem::MakeScalar("跳ね上がり（m）##RecoilAds", KEY_RECOIL_VM_UP_ADS, m_RecoilProfile.vmKickUpAds, m_RecoilDefaults.vmKickUpAds,
			0.001f, 0.0f, 0.2f, "%.4f", Src::Ctor, "m_RecoilProfile.vmKickUpAds", 4));
		g.items.push_back(TuningItem::MakeScalar("後ろへの反動（m）##RecoilAds", KEY_RECOIL_VM_BACK_ADS, m_RecoilProfile.vmKickBackAds, m_RecoilDefaults.vmKickBackAds,
			0.001f, 0.0f, 0.2f, "%.4f", Src::Ctor, "m_RecoilProfile.vmKickBackAds", 4));
		g.items.push_back(TuningItem::MakeScalarDegrees("銃口の跳ね上がり角（度）##RecoilAds", KEY_RECOIL_VM_PITCH_ADS, m_RecoilProfile.vmKickPitchAds, m_RecoilDefaults.vmKickPitchAds,
			0.1f, Src::Ctor, "m_RecoilProfile.vmKickPitchAds", 2));
		// パターン全体の倍率（腰撃ち・ADS共通）
		g.items.push_back(TuningItem::MakeScalar("視点の反動の倍率（全体）##Recoil", KEY_RECOIL_CAM_SCALE, m_RecoilProfile.cameraRecoilScale, m_RecoilDefaults.cameraRecoilScale,
			0.02f, 0.0f, 5.0f, "%.2f", Src::Ctor, "m_RecoilProfile.cameraRecoilScale", 4));
		// カメラ反動パターンは腰撃ち・ADS共通なので、ADS中だけ大きさを変えたい時はこの倍率を使う（1.0 = 腰撃ちと同じ大きさ）
		g.items.push_back(TuningItem::MakeScalar("視点の反動の倍率（ADS）##Recoil", KEY_RECOIL_CAM_SCALE_ADS, m_RecoilProfile.cameraRecoilScaleAds, m_RecoilDefaults.cameraRecoilScaleAds,
			0.02f, 0.0f, 5.0f, "%.2f", Src::Ctor, "m_RecoilProfile.cameraRecoilScaleAds", 4));
		d.recoilGroups.push_back(std::move(g));
	}
	{
		TuningGroup g;
		g.title = "拡散（弾のばらつき）";
		g.disabledTitle = true;
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeScalar("拡散の基本値##Recoil", KEY_RECOIL_DIFF_BASE, m_RecoilProfile.diffusionBase, m_RecoilDefaults.diffusionBase,
			0.002f, 0.0f, 2.0f, "%.4f", Src::Ctor, "m_RecoilProfile.diffusionBase", 4));
		g.items.push_back(TuningItem::MakeScalar("1発ごとの拡散の増加##Recoil", KEY_RECOIL_DIFF_KICK, m_RecoilProfile.diffusionKick, m_RecoilDefaults.diffusionKick,
			0.002f, 0.0f, 2.0f, "%.4f", Src::Ctor, "m_RecoilProfile.diffusionKick", 4));
		g.items.push_back(TuningItem::MakeScalar("拡散の上限##Recoil", KEY_RECOIL_DIFF_MAX, m_RecoilProfile.diffusionMax, m_RecoilDefaults.diffusionMax,
			0.005f, 0.0f, 2.0f, "%.4f", Src::Ctor, "m_RecoilProfile.diffusionMax", 4));
		g.items.push_back(TuningItem::MakeScalar("空中の拡散の加算##Recoil", KEY_RECOIL_DIFF_AIR, m_RecoilProfile.diffusionAir, m_RecoilDefaults.diffusionAir,
			0.005f, 0.0f, 2.0f, "%.4f", Src::Ctor, "m_RecoilProfile.diffusionAir", 4)
			.Tip("空中にいる間（ジャンプ中）だけ、拡散に足す量。上限で丸めたあとに足すので、上限を超えて広がる。跳ぶ・着地する時は、なめらかに変わる（全体設定の「空中の拡散の切り替え時間」）。ADS中は、空中でも、この値だけが効く"));
		d.recoilGroups.push_back(std::move(g));
	}
}

// 「Align sight to center」ボタンで確定した値（ADS Arm Offset と ADS Gun Rot）を weapon_tuning.ini へ保存する
// ※ ギズモのMoveはSetAdsArmOffset()（メンバ代入のみ）を毎フレーム呼ぶだけなので、
//   ここでは保存しない。保存はAlign実行時にPlayer側から明示的にこちらを呼んで行う
void AssaultRifle::SaveAdsArmOffsetToFile()
{
	// ADS Arm Offset と ADS Gun Rot（筒の向きを合わせた結果）を含む、パネルの全行を保存する
	// ※ Align の結果は、他の行の値に依存するので、まとめて保存する（保存し忘れた行があると、再起動でずれるため）
	WeaponTuningPanel::SaveAllOffsets(m_TuningDesc);
}

// 銃モデル（メッシュ・テクスチャ）と、腕・スコープを読み込む
void AssaultRifle::LoadModel()
{
	m_GunMesh.Load(
		"assets/model/viewmodel/gun/Rifle_01.fbx",
		"assets/model/viewmodel/gun");

	std::unique_ptr<CTexture> gunTexture = std::make_unique<CTexture>();
	gunTexture->Load("assets/model/viewmodel/gun/Rifle_01_Albedo.png");

	m_GunMeshRenderer.Init(m_GunMesh);
	m_GunMeshRenderer.ForceSetDiffuseTexture(0, std::move(gunTexture));

	// 腕（ライフル用のアニメーション）を読み込む
	// ※ Fire・Reloadは、読み込みが重い（元は1本のカーブに7901個のキーが入っていた）ため、
	//   キーを間引いた軽量版（_light）を使う。動きの誤差は、回転0.09度以内
	m_Arms.Init(ArmsAnimPaths{
		"assets/model/viewmodel/FP_Arms_Rifle_01_BasePose.fbx",
		"assets/model/viewmodel/FP_Arms_Rifle_01_Fire_light.fbx",
		"assets/model/viewmodel/FP_Arms_Rifle_01_Reload_light.fbx" });

	// リロードで動くマガジン（形は AdditionalMeshes の Separated、動きは銃本体のリロードの Magazine の骨）
	m_ReloadMagazine.Init(ReloadMagazineFiles{
		"assets/model/viewmodel/gun/Rifle_01.fbx",
		"assets/model/viewmodel/gun",
		"assets/model/viewmodel/gun/Rifle_01_Reload_light.fbx",
		"assets/model/viewmodel/gun/Rifle_01_AdditionalMeshes.fbx",
		"assets/model/viewmodel/gun/Rifle_01_Albedo.png",
		"Separated",
		"Magazine" });

	// スコープモデル（"Low Poly | Holographic Sight" by VyrianStudios / Sketchfab, CC-BY-4.0）を読み込む
	// ※ 元の scene.gltf は、部品ごとのノードに、位置・縮尺・回転が付いている。
	//   本作の読み込みは、ノードの変換を無視するので、その変換を適用して、1つにまとめた Holo_baked.obj を使う
	//   （マテリアルは、窓のガラス「Lens」と、本体の灰色3種類。単位はミリ。元のモデルは、テクスチャ画像が無く、色だけ）
	m_ScopeMesh.Load(
		"assets/model/viewmodel/scope2/Holo_baked.obj",
		"assets/model/viewmodel/scope2");

	m_ScopeMeshRenderer.Init(m_ScopeMesh);

	// ※ テクスチャは設定しない。画像が無い材質は、アンリットなシェーダーが、材質の色（Holo_baked.mtl の Kd）を、そのまま表示する。
	//   （最初は、単色の画像を割り当てたが、色が付かず白いままだったので、材質の色で表す形にした）

	// 覗き穴（レンズ）の部品を隠して、向こう側が見えるようにする。
	// ※ ini に、隠す部品の番号の保存が無い時だけ、マテリアル名に "Lens" を含む部品を、自動で選ぶ
	//   （保存がある時は、コンストラクタで読み込んだ値のまま。パネルの「Hide Subset」で変えられる）
	if (!WeaponTuningPanel::SharedIO().HasKey(KEY_SCOPE_HIDE))
	{
		m_ScopeHiddenSubset = -1;
		const int subsetCount = m_ScopeMeshRenderer.GetSubsetCount();
		for (int i = 0; i < subsetCount; ++i)
		{
			const std::string materialName = m_ScopeMeshRenderer.GetSubsetMaterialName(i);
			if (materialName.find("Lens") != std::string::npos)
			{
				m_ScopeHiddenSubset = i;
				break;
			}
		}
	}
}

void AssaultRifle::Update(uint64_t delta)
{
	// 調整パネル・ini でマガジン弾数が減った時に、手持ちの弾が、新しい弾数を超えないようにする
	m_currentAmmo = std::min(m_currentAmmo, GetMagazineCapacity());

	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// 銃本体の部品の非表示（アイアンサイトなど）。デバッグUIの有無に関係なく毎フレーム適用する
	{
		const int gunSubsetCount = m_GunMeshRenderer.GetSubsetCount();
		for (int i = 0; i < gunSubsetCount; ++i)
		{
			m_GunMeshRenderer.SetSubsetHidden(i, (m_GunHiddenMask & (1 << i)) != 0);
		}
	}

	// スコープのサブセット非表示（レンズを塞がないようにする）。デバッグUIの有無に関係なく毎フレーム適用する
	{
		int subsetCount = m_ScopeMeshRenderer.GetSubsetCount();
		for (int i = 0; i < subsetCount; ++i)
		{
			m_ScopeMeshRenderer.SetSubsetHidden(i, i == m_ScopeHiddenSubset);
		}
	}

	// 連射
	if (m_fireTimer > 0.0f)
	{
		m_fireTimer -= deltaSeconds;
	}

	// リロード
	if (m_isReloading)
	{
		m_reloadTimer -= deltaSeconds;
		if (m_reloadTimer <= 0.0f)
		{
			// リロード完了
			m_currentAmmo = GetMagazineCapacity();
			m_isReloading = false;
		}
	}

	// ---- マガジンの動き（リロードの進みに合わせる）----
	// ※ 進み（0〜1）は、腕のアニメーションと同じ割合（リロード時間全体を 0→1）。
	//   撃破ボーナスなどでリロード時間が縮んでも（m_reloadDuration が縮む）、進みは 0〜1 のままなので、マガジンの動きも同じ割合で縮む
	{
		float reloadProgress = 0.0f;
		if (m_isReloading && m_reloadDuration > 0.0f)
		{
			reloadProgress = 1.0f - m_reloadTimer / m_reloadDuration;
		}
		m_ReloadMagazine.Update(reloadProgress);
	}

	// ---- マズルフラッシュの減衰 ----
	if (m_MuzzleFlashTimer > 0.0f)
	{
		m_MuzzleFlashTimer -= deltaSeconds;
		if (m_MuzzleFlashTimer < 0.0f) { m_MuzzleFlashTimer = 0.0f; }
	}
}

bool AssaultRifle::TryFire(const Vector3& origin, const Vector3& muzzleWorldPos, const Vector3& direction, IObjectSpawner* spawner, bool press, bool trigger, const FPSCamera* trackedCamera)
{
	// フルオート：発射ボタンを押している間、撃ち続ける（押した瞬間（trigger）は使わない）
	(void)trigger;
	if (!press)
	{
		return false;
	}

	// リロード中・連射間隔中は発射できない
	if (m_isReloading || m_fireTimer > 0.0f)
	{
		return false;
	}

	// マガジンが空なら発射できない
	if (m_currentAmmo <= 0)
	{
		// マガジンが空の時に射撃しようとしたらリロードする
		Reload();
		return false;
	}

	if (spawner == nullptr)
	{
		return false;
	}

	// Bulletを生成し、IObjectSpawner経由で登録する
	auto bullet = std::make_unique<Bullet>();
	Bullet* bulletPtr = bullet.get();
	spawner->AddObject(std::move(bullet));

	// ※ origin（視点位置）が実弾の当たり判定・移動の基準。見た目の光の筋の始点（muzzleWorldPos）は、下のBulletTracerに渡す
	// 実弾と光の筋が、弾の位置を共有する（光の筋が、実弾を追うため）
	auto track = std::make_shared<BulletTrack>();
	bulletPtr->Setup(origin, direction, m_BulletSpeed, static_cast<int>(std::lround(m_NormalBulletDamage)), m_HeadshotMultiplier, m_LegsMultiplier, m_BulletLifetime, spawner);
	bulletPtr->SetTrack(track);

	// 光の筋（トレーサー）は、実弾とは独立したオブジェクトとして別に生成する
	auto tracer = std::make_unique<BulletTracer>();
	BulletTracer* tracerPtr = tracer.get();
	spawner->AddObject(std::move(tracer));
	tracerPtr->Setup(muzzleWorldPos, trackedCamera, m_BulletSpeed, track);	// 光の筋は、実弾を追う

	m_fireTimer = m_FireInterval;
	m_currentAmmo--;

	// マズルフラッシュを最大の明るさにする（Update で m_MuzzleFlashDuration かけて消える）
	m_MuzzleFlashTimer = m_MuzzleFlashDuration;

	return true;
}

void AssaultRifle::Reload()
{
	// リロード中、またはマガジンが既に満タンなら何もしない
	if (m_isReloading || m_currentAmmo >= GetMagazineCapacity())
	{
		return;
	}

	m_isReloading = true;
	if (m_currentAmmo >= 1)
	{
		// マガジンに1発以上残っている場合は、タクティカルリロード（短い）
		m_reloadTimer = m_ReloadTimeTactical / m_ReloadSpeedScale;
	}
	else
	{
		// マガジンが空の場合は、通常のリロード時間
		m_reloadTimer = m_ReloadTimeEmpty / m_ReloadSpeedScale;
	}
	m_reloadDuration = m_reloadTimer;	// 腕のアニメーションを、この長さに合わせて再生するため、全体の長さを控える
}

void AssaultRifle::CancelActions()
{
	// リロードを中断する（弾数はそのまま。リロード前の残弾が残る）
	m_isReloading = false;
	m_reloadTimer = 0.0f;
	m_reloadDuration = 0.0f;

	// 連射間隔・マズルフラッシュも止める（次に取り出した時に、残らないように）
	m_ReloadMagazine.Update(0.0f);	// マガジンを、収まっている位置へ戻す
	m_fireTimer = 0.0f;
	m_MuzzleFlashTimer = 0.0f;
}
