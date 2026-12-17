#include	"Pistol.h"
#include	"../system/IObjectSpawner.h"
#include	"../gameobject/Bullet.h"
#include	"../gameobject/BulletTracer.h"
#include	"../gameobject/BulletTrack.h"
#include	"../system/CTexture.h"
#include	"../system/DebugUI.h"
#include	"../system/WeaponRecoilProfile.h"
#include	"../system/TuningWidgets.h"
#include	"../system/WeaponTuningPanel.h"
#include	<memory>
#include	<cstdio>	// snprintf
#include	<cmath>
#include	<algorithm>
#include	<string>

namespace
{
	// 調整値の一時保存ファイル。作業ディレクトリからの相対パス
	constexpr const char* TUNING_FILE = "weapon_tuning.ini";

	// weapon_tuning.ini 内でのキー名（行ごとの Save/Remove で使う）
	constexpr const char* KEY_FIRE_INTERVAL = "pistol.fireInterval";
	constexpr const char* KEY_BULLET_SPEED = "pistol.bulletSpeed";
	constexpr const char* KEY_NORMAL_DAMAGE = "pistol.normalDamage";
	constexpr const char* KEY_HEADSHOT_MULT = "pistol.headshotMultiplier";
	constexpr const char* KEY_LEGS_MULT = "pistol.legsMultiplier";
	constexpr const char* KEY_BULLET_LIFETIME = "pistol.bulletLifetime";
	constexpr const char* KEY_MAGAZINE = "pistol.magazineCapacity";
	constexpr const char* KEY_ADS_ZOOM = "pistol.adsZoom";
	constexpr const char* KEY_MOVE_REDUCTION = "pistol.moveSpeedReduction";
	constexpr const char* KEY_ADS_MOVE_REDUCTION = "pistol.adsMoveSpeedReduction";
	constexpr const char* KEY_RELOAD_TIME = "pistol.reloadTime";
	constexpr const char* KEY_TACTICAL_BONUS = "pistol.tacticalReloadBonus";
	constexpr const char* KEY_FLASH_DURATION = "pistol.muzzleFlashDuration";
	constexpr const char* KEY_GUN_POS        = "pistol.gunOffsetPos";
	constexpr const char* KEY_GUN_ROT        = "pistol.gunOffsetRot";		// ラジアン
	constexpr const char* KEY_ARM_ROT        = "pistol.armRotOffset";		// ラジアン
	constexpr const char* KEY_GUN_SCALE      = "pistol.gunScale";			// X/Y/Z
	constexpr const char* KEY_HIPFIRE        = "pistol.hipfireOffset";
	constexpr const char* KEY_ADS_ARM        = "pistol.adsArmOffset";
	constexpr const char* KEY_ADS_ARM_ROT    = "pistol.adsArmRotOffset";	// ラジアン
	constexpr const char* KEY_ADS_GUN_POS    = "pistol.adsGunOffsetPos";
	constexpr const char* KEY_ADS_GUN_ROT    = "pistol.adsGunOffsetRot";	// ラジアン
	constexpr const char* KEY_SCOPE_POS      = "pistol.scopeOffsetPos";
	constexpr const char* KEY_SCOPE_ROT      = "pistol.scopeOffsetRot";	// ラジアン
	constexpr const char* KEY_SCOPE_SCALE    = "pistol.scopeScale";
	constexpr const char* KEY_SCOPE_RETICLE  = "pistol.scopeReticleLocal";
	constexpr const char* KEY_SCOPE_HIDE     = "pistol.scopeHiddenSubset";
	constexpr const char* KEY_SLIDE_TRAVEL   = "pistol.slideTravel";			// X/Y/Z（銃メッシュのローカル単位）
	constexpr const char* KEY_SLIDE_RETURN   = "pistol.slideReturnTime";		// 1値 (秒)
	constexpr const char* KEY_SLIDE_SUBSET   = "pistol.slideSubsetIndex";	// 1値 (自動検出が外れた時の手動指定)
	constexpr const char* KEY_MUZZLE_OFFSET  = "pistol.muzzleLocalOffset";	// X/Y/Z（銃メッシュのローカル単位）
	constexpr const char* KEY_MUZZLE_FLASH_OFFSET = "pistol.muzzleFlashLocalOffset";	// X/Y/Z（銃メッシュのローカル単位）
	constexpr const char* KEY_MUZZLE_FLASH_OFFSET_ADS = "pistol.muzzleFlashLocalOffsetAds";
	constexpr const char* KEY_MUZZLE_FLASH_SIZE   = "pistol.muzzleFlashSize";			// 1値（ワールド単位の最大サイズ）
	constexpr const char* KEY_MUZZLE_FLASH_SIZE_ADS = "pistol.muzzleFlashSizeAds";		// 1値（ADS中の最大サイズ）
	constexpr const char* KEY_DRAW_DURATION       = "pistol.drawDuration";				// 1値（取り出しの長さ。秒）

	// ---- 反動プロファイル用のキー ----
	constexpr const char* KEY_RECOIL_VM_UP_HIP    = "pistol.recoilVmKickUpHip";		// 1値 (m)
	constexpr const char* KEY_RECOIL_VM_BACK_HIP  = "pistol.recoilVmKickBackHip";	// 1値 (m)
	constexpr const char* KEY_RECOIL_VM_PITCH_HIP = "pistol.recoilVmKickPitchHip";	// 1値 (ラジアン)
	constexpr const char* KEY_RECOIL_VM_UP_ADS    = "pistol.recoilVmKickUpAds";		// 1値 (m)
	constexpr const char* KEY_RECOIL_VM_BACK_ADS  = "pistol.recoilVmKickBackAds";	// 1値 (m)
	constexpr const char* KEY_RECOIL_VM_PITCH_ADS = "pistol.recoilVmKickPitchAds";	// 1値 (ラジアン)
	constexpr const char* KEY_RECOIL_CAM_SCALE_ADS = "pistol.recoilCameraScaleAds";	// 1値（ADS中、カメラ反動パターンに掛ける倍率）
	constexpr const char* KEY_RECOIL_CAM_SCALE = "pistol.recoilCameraScale";		// 1値（カメラ反動パターン全体の倍率）
	constexpr const char* KEY_RECOIL_DIFF_BASE = "pistol.recoilDiffusionBase";	// 1値
	constexpr const char* KEY_RECOIL_DIFF_KICK = "pistol.recoilDiffusionKick";	// 1値
	constexpr const char* KEY_RECOIL_DIFF_MAX = "pistol.recoilDiffusionMax";	// 1値
	constexpr const char* KEY_RECOIL_DIFF_AIR = "pistol.recoilDiffusionAir";	// 1値
	constexpr const char* KEY_RECOIL_PAT_COUNT = "pistol.recoilPatternCount";	// 1値
	constexpr const char* KEY_RECOIL_PATTERN  = "pistol.recoilPattern";		// patternCount*2 値（pitch,yaw,pitch,yaw,... ラジアン）

	// ※ 「Apply All To Source Code」用の書き換えヘルパーは、共通の system/WeaponTuningPanel.cpp へ移した

}

// 反動・拡散プロファイルの初期値を詰める。
// ※D-1時点では「現状の手触りを変えない」ことが目的なので、
//   これまで Player が持っていた武器非依存の定数と同じ値をそのまま移してくる。
//   （良い値が見つかったら、ここの数値を書き直す）
Pistol::Pistol()
{
	// ---- ビューモデル反動：1発ぶんのインパルス ----
	// ※ Player 側で撃った瞬間にこの分だけ加算し、減衰バネで戻す。腰撃ち／ADS で形が違う。
	//   目標キャラクター変更：本来はAPEXのウィングマン（1発が重い）の感触にしたかったが、
	//   リボルバー見た目のモデルが用意できず断念していた。見た目はオートマチックのままでも、
	//   デザートイーグル的な「重い一撃感」（後ろへの引き強め・上への跳ねも大きめ）にすれば
	//   狙っていた感触は再現できるはず。下の数値はまだ旧目標(APEX P2020／軽い・ほぼ上のみ)
	//   の叩き台のままなので、実射しながら重い方向へ詰め直すこと。
	{
		constexpr float D2R = 3.14159265358979f / 180.0f;
		m_RecoilProfile.vmKickUpHip    = 0.0220f ;			// 腰撃ち：2.2cm 上（跳ね上げ主役）
		m_RecoilProfile.vmKickBackHip  = 0.0030f ;			// 腰撃ち：後ろはほぼ無し
		m_RecoilProfile.vmKickPitchHip = 6.00f * D2R ;		// 腰撃ち：6° 銃口フリップ
		m_RecoilProfile.vmKickUpAds    = 0.0075f ;		// ADS：安定（覗きやすさ優先）
		m_RecoilProfile.vmKickBackAds  = 0.0050f ;
		m_RecoilProfile.vmKickPitchAds = 1.25f * D2R ;
	}

	// ADS中、カメラ反動パターン（下のpattern配列）の大きさに掛ける倍率。
	// ※ デザートイーグル方向の目標に合わせ、ADSでも腰撃ちと同じかそれ以上に視点が跳ねるようにする
	m_RecoilProfile.cameraRecoilScaleAds = 3.0000f ;

	// パターン全体の倍率（腰撃ち・ADS共通）
	m_RecoilProfile.cameraRecoilScale = 1.0000f ;

	// ---- カメラ反動パターン（ウィングマン風の初期値）----
	// ※ pattern[i] は「連射 i 発目」にカメラを動かす量（ラジアン）。pitch+ = 上, yaw+ = 右。
	//   1発目は強く真上 → 撃つほど上りは弱まり、右へじわっと寄る → 6〜8発目で頭打ち。
	//   ここは動作確認パネル（反動パネル）で実射しながら詰める前提の叩き台。
	{
		constexpr float D2R = 3.14159265358979f / 180.0f;	// 度 → ラジアン
		// ※ 点数は マガジン弾数（9）以上にしておくこと。これより少ないと、
		//   マガジンを撃ち切る手前で最後の点を使い回すことになり、頭打ち感が早く出てしまう
		const RecoilPatternPoint patternDeg[] =
		{
			{ 0.70f, 0.00f },
			{ 0.60f, 0.10f },
			{ 0.50f, 0.20f },
			{ 0.45f, 0.28f },
			{ 0.40f, 0.32f },
			{ 0.35f, 0.32f },
			{ 0.30f, 0.30f },
			{ 0.30f, 0.30f },
			{ 0.30f, 0.30f },
		};
		m_RecoilProfile.patternCount = static_cast<int>(sizeof(patternDeg) / sizeof(patternDeg[0]));
		for (int i = 0; i < m_RecoilProfile.patternCount; ++i)
		{
			m_RecoilProfile.pattern[i] = RecoilPatternPoint{ patternDeg[i].pitch * D2R, patternDeg[i].yaw * D2R };
		}
	}

	// ---- 腰撃ち拡散 ----
	// ※ 基礎の拡散は、以前は 0（撃っていない間は、拡散なし）だった。0 だと、しゃがみの倍率（×0.6）を掛けても 0 のままで、
	//   しゃがんだ効果が、連射するまで見えなかったため、少しだけ上げた（11/13）。調整パネルの Diffusion Base で、変えられる
	m_RecoilProfile.diffusionBase = 0.0100f ;
	m_RecoilProfile.diffusionKick = 0.0200f ;
	m_RecoilProfile.diffusionMax  = 0.0500f ;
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
void Pistol::LoadTuningFromFile()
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
// ※ ここより上のコンストラクタが、この関数の前後の関数の位置から範囲を決めて、
//   「Apply All To Source Code」でコンストラクタを書き換える。この関数は、コンストラクタの範囲の外
//   （LoadTuningFromFile の後ろ）に置くこと
void Pistol::BuildTuningDesc()
{
	using Src = TuningItem::Source;

	WeaponTuningDesc& d = m_TuningDesc;
	d.name = "Pistol";
	d.className = "Pistol";
	d.cppPath = __FILE__;		// コンパイル時の絶対パス。実行時の作業ディレクトリに関わらず、自分のソースを特定できる
	d.headerName = "Pistol.h";
	d.iniPath = TUNING_FILE;
	d.io = &WeaponTuningPanel::SharedIO();

	d.recoil = &m_RecoilProfile;
	d.recoilDefaults = &m_RecoilDefaults;
	d.recoilPatternCountKey = KEY_RECOIL_PAT_COUNT;
	d.recoilPatternKey = KEY_RECOIL_PATTERN;

	// int の値（ini には float 1つとして保存する）。表示は、下の各グループの独自の描画で行う
	d.ints.clear();
	d.ints.push_back(TuningInt{ KEY_SLIDE_SUBSET, &m_SlideSubsetIndex, false, "m_SlideSubsetIndex" });	// 自動検出が外れた時の手動指定
	d.ints.push_back(TuningInt{ KEY_SCOPE_HIDE,   &m_ScopeHiddenSubset, true, "m_ScopeHiddenSubset" });

	d.groups.clear();

	// ---- 性能（連射・弾・ダメージ・マガジン・リロード・ADSの倍率・マズルフラッシュの時間）----
	// ※ 以前は定数（static constexpr）だったが、調整パネルで変えられるよう、メンバ変数にした
	{
		TuningGroup g;
		g.title = "ピストル - 性能";
		g.items.push_back(TuningItem::MakeScalar("連射間隔（秒）##Pistol", KEY_FIRE_INTERVAL, m_FireInterval, m_FireInterval,
			0.005f, 0.01f, 5.0f, "%.3f", Src::Header, "m_FireInterval", 3)
			.Tip("次の1発を撃てるまでの時間。小さいほど、速く連射できる"));
		g.items.push_back(TuningItem::MakeScalar("弾速（m/秒）##Pistol", KEY_BULLET_SPEED, m_BulletSpeed, m_BulletSpeed,
			1.0f, 1.0f, 5000.0f, "%.1f", Src::Header, "m_BulletSpeed", 1)
			.Tip("弾が飛ぶ速さ。大きいほど、当たるまでの時間が短い"));
		g.items.push_back(TuningItem::MakeScalar("胴のダメージ##Pistol", KEY_NORMAL_DAMAGE, m_NormalBulletDamage, m_NormalBulletDamage,
			0.5f, 1.0f, 1000.0f, "%.0f", Src::Header, "m_NormalBulletDamage", 1)
			.Tip("胴に当たった時のダメージ。頭・足は、これに倍率が掛かる。小数は、四捨五入される"));
		g.items.push_back(TuningItem::MakeScalar("ヘッドショット倍率##Pistol", KEY_HEADSHOT_MULT, m_HeadshotMultiplier, m_HeadshotMultiplier,
			0.01f, 0.0f, 10.0f, "%.2f", Src::Header, "m_HeadshotMultiplier", 2)
			.Tip("頭に当たった時の、ダメージの倍率"));
		g.items.push_back(TuningItem::MakeScalar("足の倍率##Pistol", KEY_LEGS_MULT, m_LegsMultiplier, m_LegsMultiplier,
			0.01f, 0.0f, 10.0f, "%.2f", Src::Header, "m_LegsMultiplier", 2)
			.Tip("足に当たった時の、ダメージの倍率"));
		g.items.push_back(TuningItem::MakeScalar("弾の寿命（秒）##Pistol", KEY_BULLET_LIFETIME, m_BulletLifetime, m_BulletLifetime,
			0.05f, 0.1f, 30.0f, "%.2f", Src::Header, "m_BulletLifetime", 2)
			.Tip("当たらずに、この秒数が経つと、弾が消える"));
		g.items.push_back(TuningItem::MakeScalar("マガジン弾数（発）##Pistol", KEY_MAGAZINE, m_MagazineCapacity, m_MagazineCapacity,
			0.1f, 1.0f, 500.0f, "%.0f", Src::Header, "m_MagazineCapacity", 1)
			.Tip("1つのマガジンの弾数。下げると、手持ちの弾が、新しい弾数に切り詰められる。上げた分は、次のリロードから反映される"));
		g.items.push_back(TuningItem::MakeScalar("ADSの倍率##Pistol", KEY_ADS_ZOOM, m_AdsZoomMultiplier, m_AdsZoomMultiplier,
			0.01f, 1.0f, 10.0f, "%.2f", Src::Header, "m_AdsZoomMultiplier", 2)
			.Tip("のぞき込んだ時のズーム。1.0 が等倍"));
		g.items.push_back(TuningItem::MakeScalar("移動速度の低下（%）##Pistol", KEY_MOVE_REDUCTION, m_MoveSpeedReduction, m_MoveSpeedReduction,
			0.5f, 0.0f, 90.0f, "%.1f", Src::Header, "m_MoveSpeedReduction", 1)
			.Tip("この武器を持っている間、移動が何%遅くなるか。歩き・走り・しゃがみ歩きに、同じ割合で効く。0 なら、遅くならない。揺れも、遅くなった分、小さく・ゆっくりになる"));
		g.items.push_back(TuningItem::MakeScalar("ADS中の移動速度の低下（%）##Pistol", KEY_ADS_MOVE_REDUCTION, m_AdsMoveSpeedReduction, m_AdsMoveSpeedReduction,
			0.5f, 0.0f, 90.0f, "%.1f", Src::Header, "m_AdsMoveSpeedReduction", 1)
			.Tip("のぞき込んでいる間の、移動が何%遅くなるか。ADS中は、この値だけを使う（上の値には重ねない）"));
		g.items.push_back(TuningItem::MakeScalar("リロード時間（秒）##Pistol", KEY_RELOAD_TIME, m_ReloadTime, m_ReloadTime,
			0.02f, 0.1f, 10.0f, "%.2f", Src::Header, "m_ReloadTime", 2)
			.Tip("リロードにかかる時間"));
		g.items.push_back(TuningItem::MakeScalar("タクティカルリロードの短縮率##Pistol", KEY_TACTICAL_BONUS, m_TacticalReloadBonus, m_TacticalReloadBonus,
			0.01f, 0.0f, 0.95f, "%.2f", Src::Header, "m_TacticalReloadBonus", 2)
			.Tip("弾が残っている時のリロード時間を、この割合だけ短くする（0.3 ＝ 30%短縮）"));
		d.groups.push_back(std::move(g));
	}

	// ---- 銃のグリップ補正 ----
	{
		TuningGroup g;
		g.title = "ピストル - 銃の位置合わせ";
		g.items.push_back(TuningItem::MakeVec3("銃の位置##Pistol", KEY_GUN_POS, m_GunOffsetPos, 0.001f, "%.3f", "m_GunOffsetPos", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("銃の回転（上下／左右／傾き・度）##Pistol", KEY_GUN_ROT, m_GunOffsetRot, 0.5f, "m_GunOffsetRot", 4));
		// 銃メッシュの縮尺（X/Y/Z 個別、既定 0.01）。負の値でモデルが反転する点は Scope Scale と同じ
		g.items.push_back(TuningItem::MakeVec3("銃の大きさ（X/Y/Z）##Pistol", KEY_GUN_SCALE, m_GunScale, 0.0005f, "%.4f", "m_GunScale", 4));
		d.groups.push_back(std::move(g));
	}

	// ---- スライド（発砲で銃上部が後退→前進）----
	{
		TuningGroup g;
		g.title = "ピストル - スライド";
		g.spacingBefore = true;
		g.pre = [this]()
		{
			int subsetCount = m_GunMeshRenderer.GetSubsetCount();
			if (TuningWidgets::DragInt("スライドの部品番号##Pistol", m_SlideSubsetIndex, -1, subsetCount - 1))
			{
				float sv = static_cast<float>(m_SlideSubsetIndex);
				WeaponTuningPanel::SharedIO().SetFloats(KEY_SLIDE_SUBSET, &sv, 1);
				WeaponTuningPanel::SharedIO().Save(TUNING_FILE);
			}
			if (m_SlideSubsetIndex >= 0 && m_SlideSubsetIndex < subsetCount)
			{
				ImGui::SameLine();
				ImGui::TextDisabled("(%s)", m_GunMeshRenderer.GetSubsetMeshName(m_SlideSubsetIndex));
			}

			// 動作確認用：銃モデルの全サブセットの名前・頂点数を出す（スライドがどれか探す用。
			// ※ このモデルは名前が Blender の "Cube.00X" のままなので名前では判別できない。
			//   頂点数が多いのが上部（スライド）の可能性が高い。実際は番号を変えて発砲して確認する）
			if (ImGui::TreeNode("銃の部品一覧##PistolSlideDbg"))
			{
				for (int i = 0; i < subsetCount; ++i)
				{
					ImGui::Text("%d : \"%s\"  頂点数=%u", i,
						m_GunMeshRenderer.GetSubsetMeshName(i), m_GunMeshRenderer.GetSubsetVertexNum(i));
				}
				ImGui::TreePop();
			}
		};
		// 最大後退時のオフセット（銃メッシュのローカル単位。実機で向き＝後ろがどっちか、量を合わせる）
		g.items.push_back(TuningItem::MakeVec3("スライドの後退量##Pistol", KEY_SLIDE_TRAVEL, m_SlideTravel, 0.05f, "%.3f", "m_SlideTravel", 3));
		g.items.push_back(TuningItem::MakeScalar("スライドが戻る時間（秒）##Pistol", KEY_SLIDE_RETURN, m_SlideReturnTime, m_SlideReturnTime,
			0.002f, 0.001f, 1.0f, "%.3f", Src::Header, "m_SlideReturnTime", 3));
		g.post = [this]()
		{
			ImGui::TextDisabled("スライドの進み具合: %.2f", m_SlideCycle);
		};
		d.groups.push_back(std::move(g));
	}

	// ---- マズルフラッシュ ----
	{
		TuningGroup g;
		g.title = "ピストル - マズルフラッシュ";
		g.spacingBefore = true;
		g.effectsPage = true;	// 「射撃の演出」のページに出す
		// 銃口の位置（銃メッシュのローカル単位）。スライドと同じ空間なので、同じ感覚で軸を探せる
		g.items.push_back(TuningItem::MakeVec3("銃口の位置##Pistol", KEY_MUZZLE_OFFSET, m_MuzzleLocalOffset, 0.05f, "%.3f", "m_MuzzleLocalOffset", 3));
		// フラッシュ画像専用の位置。Muzzle Local Offsetとは別に持つ（画像の中心と発光点が一致しないことがあるため）
		g.items.push_back(TuningItem::MakeVec3("マズルフラッシュの位置##Pistol", KEY_MUZZLE_FLASH_OFFSET, m_MuzzleFlashLocalOffset, 0.05f, "%.3f", "m_MuzzleFlashLocalOffset", 3));
		g.items.push_back(TuningItem::MakeVec3("マズルフラッシュの位置（ADS）##Pistol", KEY_MUZZLE_FLASH_OFFSET_ADS, m_MuzzleFlashLocalOffsetAds, 0.05f, "%.3f", "m_MuzzleFlashLocalOffsetAds", 3));
		// フラッシュ画像の最大サイズ（ワールド単位。発砲直後の大きさで、減衰に合わせて半分まで縮む）
		g.items.push_back(TuningItem::MakeScalar("マズルフラッシュの大きさ##Pistol", KEY_MUZZLE_FLASH_SIZE, m_MuzzleFlashSize, m_MuzzleFlashSize,
			0.005f, 0.01f, 2.0f, "%.3f", Src::Header, "m_MuzzleFlashSize", 3));
		g.items.push_back(TuningItem::MakeScalar("マズルフラッシュの大きさ（ADS）##Pistol", KEY_MUZZLE_FLASH_SIZE_ADS, m_MuzzleFlashSizeAds, m_MuzzleFlashSizeAds,
			0.005f, 0.01f, 2.0f, "%.3f", Src::Header, "m_MuzzleFlashSizeAds", 3));
		g.items.push_back(TuningItem::MakeScalar("マズルフラッシュの時間（秒）##Pistol", KEY_FLASH_DURATION, m_MuzzleFlashDuration, m_MuzzleFlashDuration,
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
		g.title = "ピストル - 取り出し";
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeScalar("取り出しの時間（秒）##Pistol", KEY_DRAW_DURATION, m_DrawDuration, m_DrawDuration,
			0.01f, 0.05f, 3.0f, "%.2f", Src::Header, "m_DrawDuration", 4));
		d.groups.push_back(std::move(g));
	}

	// ---- 腕の位置 ----
	{
		TuningGroup g;
		g.title = "ピストル - 腕（腰撃ち／ADS）";
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeVec3("腰撃ちの腕の位置##Pistol", KEY_HIPFIRE, m_HipfireOffset, 0.001f, "%.3f", "m_HipfireOffset", 4));
		// 腰撃ち用の腕の向き（ini のキーは、従来の Arm Rot と同じ。保存済みの値は、そのまま引き継がれる）
		g.items.push_back(TuningItem::MakeVec3Degrees("腰撃ちの腕の回転（上下／左右／傾き・度）##Pistol", KEY_ARM_ROT, m_ArmRotOffset, 0.5f, "m_ArmRotOffset", 4));
		// ADS時の腕位置(前後, 左右, 上下)。左右・上下は Player の「Align sight to center」ボタンで合わせる
		g.items.push_back(TuningItem::MakeVec3("ADSの腕の位置##Pistol", KEY_ADS_ARM, m_AdsArmOffset, 0.001f, "%.3f", "m_AdsArmOffset", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("ADSの腕の回転（上下／左右／傾き・度）##Pistol", KEY_ADS_ARM_ROT, m_AdsArmRotOffset, 0.5f, "m_AdsArmRotOffset", 4));
		d.groups.push_back(std::move(g));
	}

	// ---- ADS 時だけ銃モデルに上乗せするオフセット ----
	{
		TuningGroup g;
		g.title = "ピストル - ADS時の銃の位置（ADSのみ）";
		g.spacingBefore = true;
		// Pos は視点空間: X=right, Y=up, Z=forward(顔から離れる)。Rot は銃モデル空間の傾け
		g.items.push_back(TuningItem::MakeVec3("ADS時の銃の位置（右／上／前）##Pistol", KEY_ADS_GUN_POS, m_AdsGunOffsetPos, 0.001f, "%.3f", "m_AdsGunOffsetPos", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("ADS時の銃の回転（上下／左右／傾き・度）##Pistol", KEY_ADS_GUN_ROT, m_AdsGunOffsetRot, 0.5f, "m_AdsGunOffsetRot", 4));
		d.groups.push_back(std::move(g));
	}

	// ---- スコープ ----
	{
		TuningGroup g;
		g.title = "ピストル - スコープの位置";
		g.spacingBefore = true;
		g.items.push_back(TuningItem::MakeVec3("スコープの位置##Pistol", KEY_SCOPE_POS, m_ScopeOffsetPos, 0.001f, "%.3f", "m_ScopeOffsetPos", 4));
		g.items.push_back(TuningItem::MakeVec3Degrees("スコープの回転（上下／左右／傾き・度）##Pistol", KEY_SCOPE_ROT, m_ScopeOffsetRot, 0.5f, "m_ScopeOffsetRot", 4));
		// スコープ縮尺は X/Y/Z 個別（素材の縦横比が銃に合わない時に軸ごとに潰せる）。
		// ※ 負の値を入れるとモデルが反転（鏡像）する。戻したい時は右クリック → Reset
		TuningItem scopeScale = TuningItem::MakeVec3("スコープの大きさ（X/Y/Z）##Pistol", KEY_SCOPE_SCALE, m_ScopeScale, 0.0002f, "%.4f", "m_ScopeScale", 4);
		scopeScale.allowScalarFallback = true;	// 旧フォーマット（1値のみ）で保存されていても読めるように
		g.items.push_back(std::move(scopeScale));
		g.items.push_back(TuningItem::MakeVec3("照準点の位置（黄色マーカー）##Pistol", KEY_SCOPE_RETICLE, m_ScopeReticleLocalOffset, 0.001f, "%.3f", "m_ScopeReticleLocalOffset", 4));
		// ---- スコープのサブセット非表示（レンズを塞がないように探す用）----
		g.post = [this]()
		{
			int subsetCount = m_ScopeMeshRenderer.GetSubsetCount();
			if (TuningWidgets::DragInt("隠す部品番号##Pistol", m_ScopeHiddenSubset, -1, subsetCount - 1))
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
			// ※ 実際に非表示にする処理はUpdate()へ移した（デバッグUIの有無に関係なく毎フレーム適用するため）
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
			0.002f, 0.0f, 2.0f, "%.3f", Src::Ctor, "m_RecoilProfile.diffusionKick", 4));
		g.items.push_back(TuningItem::MakeScalar("拡散の上限##Recoil", KEY_RECOIL_DIFF_MAX, m_RecoilProfile.diffusionMax, m_RecoilDefaults.diffusionMax,
			0.005f, 0.0f, 2.0f, "%.3f", Src::Ctor, "m_RecoilProfile.diffusionMax", 4));
		g.items.push_back(TuningItem::MakeScalar("空中の拡散の加算##Recoil", KEY_RECOIL_DIFF_AIR, m_RecoilProfile.diffusionAir, m_RecoilDefaults.diffusionAir,
			0.005f, 0.0f, 2.0f, "%.3f", Src::Ctor, "m_RecoilProfile.diffusionAir", 4)
			.Tip("空中にいる間（ジャンプ中）だけ、拡散に足す量。上限で丸めたあとに足すので、上限を超えて広がる。跳ぶ・着地する時は、なめらかに変わる（全体設定の「空中の拡散の切り替え時間」）。ADS中は、空中でも、この値だけが効く"));
		d.recoilGroups.push_back(std::move(g));
	}
}

// 「Align sight to center」ボタンで確定した結果を、weapon_tuning.ini へ保存する
// ※ ギズモのMoveはSetAdsArmOffset()（メンバ代入のみ）を毎フレーム呼ぶだけなので、
//   ここでは保存しない。保存はAlign実行時にPlayer側から明示的にこちらを呼んで行う
// ※ Align の結果は、他の行の値に依存するので、ADS Arm Offset だけでなく、パネルの全行をまとめて保存する
//   （保存し忘れた行があると、再起動でずれるため）
void Pistol::SaveAdsArmOffsetToFile()
{
	WeaponTuningPanel::SaveAllOffsets(m_TuningDesc);
}

// 銃モデル（メッシュ・テクスチャ）を読み込む
void Pistol::LoadModel()
{
	m_GunMesh.Load(
		"assets/model/viewmodel/gun/Pistol_01.fbx",
		"assets/model/viewmodel/gun");

	std::unique_ptr<CTexture> gunTexture = std::make_unique<CTexture>();
	gunTexture->Load("assets/model/viewmodel/gun/Pistol_01_Albedo.png");

	m_GunMeshRenderer.Init(m_GunMesh);
	m_GunMeshRenderer.ForceSetDiffuseTexture(0, std::move(gunTexture));

	// 腕（ピストル用のアニメーション）を読み込む
	// ※ Fireは、読み込みが重い（元は1本のカーブに多数のキーが入っていた）ため、
	//   キーを間引いた軽量版（_light）を使う。動きの誤差は、回転0.09度以内
	m_Arms.Init(ArmsAnimPaths{
		"assets/model/viewmodel/FP_Arms_Pistol_01_BasePose.fbx",
		"assets/model/viewmodel/FP_Arms_Pistol_01_Fire_light.fbx",
		"assets/model/viewmodel/FP_Arms_Pistol_01_Reload.fbx" });

	// リロードで動くマガジン（形は AdditionalMeshes の Separated、動きは銃本体のリロードの Magazine の骨）
	m_ReloadMagazine.Init(ReloadMagazineFiles{
		"assets/model/viewmodel/gun/Pistol_01.fbx",
		"assets/model/viewmodel/gun",
		"assets/model/viewmodel/gun/Pistol_01_Reload_light.fbx",
		"assets/model/viewmodel/gun/Pistol_01_AdditionalMeshes.fbx",
		"assets/model/viewmodel/gun/Pistol_01_Albedo.png",
		"Separated",
		"Magazine" });

	// スライドのサブセットをメッシュ名から探す（ini で手動指定されていればそちら優先）
	// ※ Pistol_01.fbx は "Slide_Mesh" ノードを持つ。見つからなければ -1 のまま＝スライドは動かさない
	if (m_SlideSubsetIndex < 0)
	{
		m_SlideSubsetIndex = m_GunMeshRenderer.FindSubsetByMeshName("Slide");
	}

	// スコープモデル（EOTech EXPS3-0 / Sketchfab, valterjherson1, CC-BY）を読み込む
	m_ScopeMesh.Load(
		"assets/model/viewmodel/scope/exps3_done.fbx",
		"assets/model/viewmodel/scope");

	m_ScopeMeshRenderer.Init(m_ScopeMesh);

	// マテリアル名（"Main" / "Boltsnstuff"）を見て、対応するテクスチャを設定する。
	// ※ 元テクスチャは 4K/16bit と巨大なので、Base color に AO を焼き込んで 2K/1K に縮小済み
	//   （アンリットシェーダーなので Normal/Metallic/Roughness は使わない）
	{
		const std::vector<MATERIAL>& scopeMaterials = m_ScopeMesh.GetMaterials();
		std::vector<bool> textureAssigned(scopeMaterials.size(), false);

		for (const SUBSET& subset : m_ScopeMesh.GetSubsets())
		{
			unsigned int matIdx = subset.MaterialIdx;
			if (matIdx >= textureAssigned.size() || textureAssigned[matIdx])
			{
				continue;	// 範囲外 or 設定済み
			}
			textureAssigned[matIdx] = true;

			const char* path = (subset.MtrlName.find("Bolt") != std::string::npos)
				? "assets/model/viewmodel/scope/exps3_bolts.png"
				: "assets/model/viewmodel/scope/exps3_main.png";

			std::unique_ptr<CTexture> tex = std::make_unique<CTexture>();
			tex->Load(path);
			m_ScopeMeshRenderer.ForceSetDiffuseTexture(matIdx, std::move(tex));
		}
	}
}

void Pistol::Update(uint64_t delta)
{
	// 調整パネル・ini でマガジン弾数が減った時に、手持ちの弾が、新しい弾数を超えないようにする
	m_currentAmmo = std::min(m_currentAmmo, GetMagazineCapacity());

	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;

	// スコープのサブセット非表示（レンズを塞がないようにする）。
	// ※ 以前は調整パネルを描く処理の中でしか適用していなかったため、
	//   デバッグUIを表示しない構成（Release等）ではini読み込み後も見た目に反映されなかった。
	//   毎フレーム、デバッグUIの有無に関係なく適用する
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

	// ---- スライドの後退→前進 ----
	// 撃った瞬間に TryFire で m_SlideCycle = 1。ここで m_SlideReturnTime 秒かけて 0 へ戻す。
	if (m_SlideCycle > 0.0f)
	{
		const float step = (m_SlideReturnTime > 0.0001f) ? (deltaSeconds / m_SlideReturnTime) : 1.0f;
		m_SlideCycle -= step;
		if (m_SlideCycle < 0.0f) { m_SlideCycle = 0.0f; }
	}

	// スライドのサブセットに、後退ぶんのローカル平行移動をセットする（銃メッシュのローカル空間）。
	// ※ 見つかっていない(-1)時は何もしない
	if (m_SlideSubsetIndex >= 0)
	{
		m_GunMeshRenderer.SetSubsetLocalMatrix(
			m_SlideSubsetIndex,
			Matrix4x4::CreateTranslation(m_SlideTravel * m_SlideCycle));
	}

	// ---- マズルフラッシュの減衰 ----
	// 撃った瞬間に TryFire で m_MuzzleFlashDuration（最大の明るさ）にセットされる
	if (m_MuzzleFlashTimer > 0.0f)
	{
		m_MuzzleFlashTimer -= deltaSeconds;
		if (m_MuzzleFlashTimer < 0.0f) { m_MuzzleFlashTimer = 0.0f; }
	}

}

bool Pistol::TryFire(const Vector3& origin, const Vector3& muzzleWorldPos, const Vector3& direction, IObjectSpawner* spawner, bool press, bool trigger, const FPSCamera* trackedCamera)
{
	if (!trigger)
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

	// Initialize()が呼ばれる前（生成直後のこのフレーム内）にSetup()で必要なデータを設定しておく
	// ※ origin（視点位置）が実弾の当たり判定・移動の基準。見た目の光の筋の始点（muzzleWorldPos）は、下のBulletTracerに渡す
	// 実弾と光の筋が、弾の位置を共有する（光の筋が、実弾を追うため）
	auto track = std::make_shared<BulletTrack>();
	bulletPtr->Setup(origin, direction, m_BulletSpeed, static_cast<int>(std::lround(m_NormalBulletDamage)), m_HeadshotMultiplier, m_LegsMultiplier, m_BulletLifetime, spawner);
	bulletPtr->SetTrack(track);

	// 光の筋（トレーサー）は、実弾とは独立したオブジェクトとして別に生成する。
	// ※ Bulletの中に持たせていると、弾が壁や敵に当たって消えた時にトレーサーも一緒に消えてしまうため
	auto tracer = std::make_unique<BulletTracer>();
	BulletTracer* tracerPtr = tracer.get();
	spawner->AddObject(std::move(tracer));
	tracerPtr->Setup(muzzleWorldPos, trackedCamera, m_BulletSpeed, track);	// 光の筋は、実弾を追う

	m_fireTimer = m_FireInterval;
	m_currentAmmo--;

	// スライドを最大後退させる（Update で m_SlideReturnTime かけて前へ戻る）
	m_SlideCycle = 1.0f;

	// マズルフラッシュを最大の明るさにする（Update で m_MuzzleFlashDuration かけて消える）
	m_MuzzleFlashTimer = m_MuzzleFlashDuration;

	return true;
}

void Pistol::Reload()
{
	// リロード中、またはマガジンが既に満タンなら何もしない
	if (m_isReloading || m_currentAmmo >= GetMagazineCapacity())
	{
		return;
	}

	m_isReloading = true;
	if (m_currentAmmo >= 1)
	{
		// マガジンに1発以上残っている場合は、リロード完了までの残り時間を短縮する
		m_reloadTimer = m_ReloadTime * (1.0f - m_TacticalReloadBonus) / m_ReloadSpeedScale;
	}
	else
	{
		// マガジンが空の場合は、リロード完了までの残り時間を通常通りにする
		m_reloadTimer = m_ReloadTime / m_ReloadSpeedScale;
	}
	m_reloadDuration = m_reloadTimer;	// 腕のアニメーションを、この長さに合わせて再生するため、全体の長さを控える
}

void Pistol::CancelActions()
{
	// リロードを中断する（弾数はそのまま。リロード前の残弾が残る）
	m_isReloading = false;
	m_reloadTimer = 0.0f;
	m_reloadDuration = 0.0f;

	// 連射間隔・スライドの後退・マズルフラッシュも止める（次に取り出した時に、残らないように）
	m_ReloadMagazine.Update(0.0f);	// マガジンを、収まっている位置へ戻す
	m_fireTimer = 0.0f;
	m_SlideCycle = 0.0f;
	m_MuzzleFlashTimer = 0.0f;
}
