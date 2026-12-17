#include "SkyDome.h"

#include <cmath>
#include <iostream>

#include "commontypes.h"
#include "renderer.h"

void SkyDome::SkyMesh::Build(int longitudeSegments, int latitudeSegments)
{
	m_vertices.clear();
	m_indices.clear();

	// ---- 頂点：緯度（上から下）× 経度（一周）----
	// ※ 経度は、つなぎ目で同じ位置の頂点を2つ作る（U が 0 と 1 で、画像が逆戻りして見えないように）
	for (int i = 0; i <= latitudeSegments; ++i)
	{
		const float v = static_cast<float>(i) / static_cast<float>(latitudeSegments);	// 0（真上）〜 1（真下）
		const float elevation = DirectX::XM_PI * (0.5f - v);	// 高さの角度（+90° 〜 -90°）
		const float y = sinf(elevation);
		const float ringRadius = cosf(elevation);

		for (int j = 0; j <= longitudeSegments; ++j)
		{
			const float u = static_cast<float>(j) / static_cast<float>(longitudeSegments);	// 0 〜 1
			const float azimuth = DirectX::XM_2PI * (u - 0.5f);	// 方位（U = 0.5 が +Z 方向。+X へ向かって増える）

			VERTEX_3D vtx{};
			vtx.Position = Vector3(ringRadius * sinf(azimuth), y, ringRadius * cosf(azimuth));
			vtx.Normal = -vtx.Position;	// 内側を向ける（光の計算はしないが、念のため）
			vtx.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
			vtx.TexCoord = Vector2(u, v);
			m_vertices.emplace_back(vtx);
		}
	}

	// ---- インデックス：四角形ごとに、三角形を2つ ----
	// ※ 描く時に、面の向き（表裏）での除外を切るので、回り方は、どちらでもよい
	const int stride = longitudeSegments + 1;
	for (int i = 0; i < latitudeSegments; ++i)
	{
		for (int j = 0; j < longitudeSegments; ++j)
		{
			const unsigned int a = i * stride + j;	// 左上
			const unsigned int b = a + 1;			// 右上
			const unsigned int c = a + stride;		// 左下
			const unsigned int d = c + 1;			// 右下

			m_indices.emplace_back(a);
			m_indices.emplace_back(b);
			m_indices.emplace_back(c);

			m_indices.emplace_back(b);
			m_indices.emplace_back(d);
			m_indices.emplace_back(c);
		}
	}
}

bool SkyDome::Initialize(const std::string& texturePath)
{
	m_ready = false;

	if (!m_texture.Load(texturePath))
	{
		std::cerr << "SkyDome: texture load failed: " << texturePath << std::endl;
		return false;
	}

	m_mesh.Build(LONGITUDE_SEGMENTS, LATITUDE_SEGMENTS);
	m_renderer.Init(m_mesh);

	MATERIAL mtrl;
	mtrl.Ambient = Color(1.0f, 1.0f, 1.0f, 1.0f);
	mtrl.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
	mtrl.Emission = Color(0.0f, 0.0f, 0.0f, 0.0f);
	mtrl.Specular = Color(0.0f, 0.0f, 0.0f, 0.0f);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = TRUE;
	m_material.Create(mtrl);

	m_shader.Create(
		"shader/unlitTextureVS.hlsl",
		"shader/unlitTexturePS.hlsl");

	m_ready = true;
	return true;
}

void SkyDome::Draw()
{
	if (!m_ready)
	{
		return;
	}

	Matrix4x4 mtx = Matrix4x4::CreateScale(RADIUS);	// 原点を中心に、半径 RADIUS の球にする
	Renderer::SetWorldMatrix(&mtx);

	// 奥行きは、判定だけして書き込まない（先に描いた敵などは隠さず、後から描く床・壁は、空の上に描ける）
	Renderer::SetDepthWriteEnable(false);
	// 球の内側から見るので、面の向きでの除外は切る（両面描画）
	Renderer::DisableCulling(false);

	m_shader.SetGPU();
	m_material.SetDiffuse(Color(BRIGHTNESS, BRIGHTNESS, BRIGHTNESS, 1.0f));
	m_material.Update();
	m_texture.SetGPU();
	m_renderer.Draw();

	// 設定を元に戻す
	Renderer::DisableCulling(true);
	Renderer::SetDepthWriteEnable(true);
}
