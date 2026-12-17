#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "IWeapon.h"

/**
 * @class HUD
 * @brief クロスヘア・弾薬数・命中率を表示するHUD
 * @details
 *   時間の都合上、DirectWrite/CSpriteの本格的な描画配線ではなく、
 *   既に動いているimguiを使った軽量な実装にしている。
 *   ImGuiWindowFlagsで枠・背景・操作を無効化し、通常のデバッグウィンドウとは
 *   違う見た目（半透明のオーバーレイ）にしている。
 */
class HUD
{
public:
	HUD() = default;

	// 発射・命中を記録する（命中率の計算に使う）
	void RecordShotFired();
	void RecordHit(bool isHeadshot);

	// 毎フレーム呼ぶ。武器の残弾数を表示に反映する
	//   diffusion : 現在の拡散量（Player::m_CcurrentDiffusionをそのまま渡す。腰撃ちのレティクルの広がりに使う）
	//              ※ 弾の発射方向計算の仕組み上、この値は「進行方向からの角度のtan」そのものになっている
	//   isAiming  : ADS中かどうか（trueならレティクルを小さくする）
	//   fovScaleY : カメラの射影行列の_22成分（=1/tan(縦FOV/2)）。diffusion(tan)を実際の画面ピクセルへ
	//              正しく変換するために使う（FOVを無視した決め打ちの倍率だと、実際の弾の散らばりと
	//              レティクルの見た目がズレてしまうため）
	//   weapons       : 持っている武器の一覧（弾数パネルの上に、スロットとして並べて表示する）
	//   equippedIndex : weapons のうち、装備中の番号（そのスロットを、明るく強調する）
	void Draw(const IWeapon& weapon, const std::vector<std::unique_ptr<IWeapon>>& weapons, int equippedIndex,
	          float diffusion, bool isAiming, float fovScaleY);

	//ゲッター
	// 射撃回数を取得する
	int GetShotsFired() const { return m_shotsFired; }
	// 命中回数を取得する
	int GetHits() const { return m_hits; }
	// ヘッドショットの命中回数を取得する
	int GetHeadshotHits() const { return m_headshotHits; }

	// 命中率を取得する
	float GetAccuracy() const
	{
		// 命中率を計算する
		// int型のままだと少数が切り捨てられてしまうので、floatにキャストする
		float shotsfired = static_cast<float>(m_shotsFired);
		float hits = static_cast<float>(m_hits);

		if (shotsfired <= 0.0f)
		{
			return 0.0f;
		}
		else
		{
			return (hits / shotsfired) * 100.0f;
		}
	}

	float GetHeadshotAccuracy() const
	{
		// ヘッドショット命中率を計算する
		float hits = static_cast<float>(m_hits);
		float headshotHits = static_cast<float>(m_headshotHits);
		if (hits <= 0.0f)
		{
			return 0.0f;
		}
		else
		{
			return (headshotHits / hits) * 100.0f;
		}
	}

private:
	int m_shotsFired = 0;
	int m_hits = 0;
	int m_headshotHits = 0;

	// ヒットマーカー（命中した時に、画面中央の周りに一瞬出る×印）の、残りの表示時間（秒）。普段は0
	float m_hitMarkerTimer = 0.0f;

	static constexpr float HIT_MARKER_DURATION = 0.15f;	// ヒットマーカーを出し続ける時間（秒）
};
