#pragma once

#include <string>

#include "CMesh.h"
#include "CMeshRenderer.h"
#include "CMaterial.h"
#include "CShader.h"
#include "CTexture.h"

/**
 * @class SkyDome
 * @brief 空の写真（正距円筒図法の画像）を、大きな球の内側に貼って描く、背景用の部品
 * @details
 *   ・球の中心は原点。半径は RADIUS（カメラの遠い側の限界より、十分に内側）
 *   ・奥行きは「判定だけして、書き込まない」で描く。そのため、先に描いた物（敵・的など）は、空に隠されない。
 *     床・壁など、空より手前の物は、空を描いた「後」に描くこと
 *   ・球の中心を、カメラに合わせて動かしてはいない。プレイヤーが広場の中を歩いても、半径に比べて小さいので、空のずれは気にならない
 *   ・画像は .hdr（Poly Haven など）も読める。画像の明るさは、読み込み時に、普通の画像（8ビット）に変換される
 */
class SkyDome
{
public:
	// 空の画像を読み込み、球のメッシュを作る。読み込みに失敗したら false（その時、Draw() は何も描かない）
	bool Initialize(const std::string& texturePath);

	// 空を描く。床・壁などより前に呼ぶ（空が先に描かれ、その上に、床・壁が描かれる）
	void Draw();

	// 球の半径。カメラの遠い側の限界（FPSCamera::FAR_PLANE = 10000）より、十分に手前にする
	// ※ 弾が空に当たる判定（StageCollider::SetSkyDome）も、この値を使う。見えている空と、判定の球が、一致する
	static constexpr float RADIUS = 500.0f;

private:
	// 球の分割数（経度・緯度）。空は、なだらかなので、多くなくてよい
	static constexpr int LONGITUDE_SEGMENTS = 64;
	static constexpr int LATITUDE_SEGMENTS = 32;

	// 空の明るさ（1.0 が、画像そのまま）。画像が暗い・明るい時は、ここで調整する
	// ※ 太陽は、読み込み時に、真っ白に飛んでいる。上を向いて撃つ時に眩しすぎないよう、1.0 より下げている（0.7 ＝ 太陽は、明るい灰色になる）
	static constexpr float BRIGHTNESS = 0.7f;

	// 球のメッシュ（半径1）。画像の貼り方は、正距円筒図法：
	//   横（U）＝ 方位（atan2(x, z) / 2π + 0.5）、縦（V）＝ 高さの角度（上が 0、下が 1）
	class SkyMesh : public CMesh
	{
	public:
		void Build(int longitudeSegments, int latitudeSegments);
	};

	SkyMesh m_mesh;
	CMeshRenderer m_renderer;
	CMaterial m_material;
	CShader m_shader;			// 光の計算なしで、テクスチャ × 頂点色 を出すシェーダー
	CTexture m_texture;
	bool m_ready = false;		// 画像の読み込みに成功したか
};
