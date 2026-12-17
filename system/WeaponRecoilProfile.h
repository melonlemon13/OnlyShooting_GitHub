#pragma once

#include <array>

/**
 * @file WeaponRecoilProfile.h
 * @brief 武器1挺分の「反動・拡散の個性」をまとめた設定構造体
 * @details
 *   反動・拡散の値は元々 Player クラスが武器非依存の定数として持っていたが、
 *   武器差別化（AR/SMG/Shotgun で反動パターンや腰撃ち精度を変える）のために
 *   「武器ごとに変わる値」を IWeapon 側へ移すことにした。その受け皿がこの構造体。
 *
 *   ここに入れるのは「武器ごとに変えたい値」だけ。
 *   全武器で共通の値（反動の回復速度、拡散の回復速度など）は Player 側の定数に残す。
 */

/**
 * @struct RecoilPatternPoint
 * @brief カメラ反動パターンの1点。連射 n 発目に、カメラをこれだけ動かす（単位：ラジアン）
 * @details
 *   CS / Valorant のスプレーパターンと同じ考え方。RNG は使わず、
 *   撃つたびに配列を1つずつ進めて、その点の分だけ視点を動かす。
 *   これにより「1発目は上、2発目は右上、途中で左に切り返す」といった
 *   決まった動きをプレイヤーが覚えられるようにする。
 */
struct RecoilPatternPoint
{
	float pitch = 0.0f;	// 縦方向の移動量（+ で上を向く）
	float yaw   = 0.0f;	// 横方向の移動量（+ で右を向く）
};

// 反動パターン配列の固定長。
// どの武器もこれを超える長さのパターンは持たない前提でサイズを固定し、
// ポインタや std::vector を使わずに値のまま持ち回れるようにしている。
// （Pistol はマガジン9発なので9で足りる。AR など連射武器を見越して余裕を持たせている）
inline constexpr int RECOIL_PATTERN_MAX = 32;

/**
 * @struct WeaponRecoilProfile
 * @brief 1挺の武器の反動・拡散パラメータ一式
 * @details
 *   IWeapon::GetRecoilProfile() でこの構造体を返す。
 *   各武器クラスが通常メンバとして1つ持ち、ImGui のデバッグスライダーで
 *   実行中に書き換えて調整する（良い値が見つかったら初期値をその数値に書き直す）。
 */
struct WeaponRecoilProfile
{
	// ---- ビューモデル（腕・銃）反動：1発ぶんのインパルス ----
	// 撃った瞬間にこの分だけビューモデルをポンと動かし、Player 側の減衰バネで 0 へ戻す。
	// 連射しても上限までしか溜まらない（張り付かない）。見た目だけで着弾には影響しない。
	// ※ 腰撃ちと ADS は「倍率違い」ではなく「形が違う」ので、それぞれ独立した値を持つ。
	//   撃った瞬間のスタンスで、該当する3値をインパルスとして加える。
	float vmKickUpHip    = 0.0f;	// 腰撃ち：上へ (メートル)
	float vmKickBackHip  = 0.0f;	// 腰撃ち：後ろ＝カメラへ (メートル)
	float vmKickPitchHip = 0.0f;	// 腰撃ち：銃口の跳ね上げ (ラジアン、+ でノーズアップ)
	float vmKickUpAds    = 0.0f;	// ADS：上へ (メートル)
	float vmKickBackAds  = 0.0f;	// ADS：後ろ＝カメラへ (メートル)
	float vmKickPitchAds = 0.0f;	// ADS：銃口の跳ね上げ (ラジアン)

	// カメラ反動パターン。pattern[i] が「連射 i 発目」のカメラ移動量。
	// 連射数が patternCount を超えたら、最後の点（pattern[patternCount - 1]）を使い続ける。
	std::array<RecoilPatternPoint, RECOIL_PATTERN_MAX> pattern{};

	// pattern のうち実際に使う点数。
	int patternCount = 0;

	// カメラ反動パターン全体の「大きさ」の倍率（腰撃ち・ADS共通。1.0 = pattern の値そのまま）。
	// ※ パターンを画像などから起こした時に、角度への換算が合っているかを、1か所で直すために持つ。
	float cameraRecoilScale = 1.0f;

	// カメラ反動パターンの「大きさ」だけをADS中に何倍にするか（1.0 = 腰撃ちと同じ）。
	// ※ pattern配列は腰撃ち・ADS共通のため、ADS時だけ強く/弱くしたい時はここで倍率を掛ける。
	//   ビューモデルのキック(vmKick*)と違い「形」を変えたいわけではなく「大きさ」だけの
	//   話なので、Hip/ADSで別配列を持たせず倍率1つで済ませている。
	float cameraRecoilScaleAds = 1.0f;

	// 腰撃ち拡散：1発あたりの拡散増加量。
	float diffusionKick = 0.0f;

	// 腰撃ち拡散：基礎の拡散量（撃っていない時の拡散。進行方向からの角度のtan）。
	// ※ 0 なら、撃ち始めはずれない（ピストル）。大きい値なら、撃ち始めから、腰撃ちはずれる（AR）。
	float diffusionBase = 0.0f;

	// 腰撃ち拡散：基礎（diffusionBase）からの増加分の上限。
	float diffusionMax = 0.0f;

	// 空中にいる間（ジャンプ中）に、拡散へ足す量（進行方向からの角度のtan）。
	// ※ 基礎・1発ごとの増加・上限（上の3つ）で決まる拡散を、いつも通り上限で丸めたあとに、足す。
	//   足した分は、内部の拡散には溜めない。跳ぶ・着地する時は、なめらかに（airDiffusionTransitionSeconds かけて）足される・戻る。
	//   ADS中は、撃ち続けて溜まった拡散は使わず、この値だけが効く（地上のADSは、今まで通り、拡散なし）
	float diffusionAir = 0.0f;

	// ADS中も、腕の発砲アニメーション（腰撃ち用の動き）を再生するか。
	// ※ false にすると、ADS中は撃っても銃が動かず、視点の反動だけで表現する（AR）。腰撃ちでは常に再生する。
	bool fireAnimInAds = true;
};
