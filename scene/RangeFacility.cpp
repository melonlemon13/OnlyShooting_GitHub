#include "RangeFacility.h"

#include <algorithm>
#include <cmath>
#include <iostream>

#include "../system/renderer.h"

namespace
{
	// 画像（自作。素材元.txt に記載）
	constexpr const char* PAVEMENT_TEXTURE_PATH = "assets/stage/range_floor.png";
	constexpr const char* NUMBER_TEXTURE_PATH = "assets/stage/range_numbers.png";

	// 色
	const Vector3 ORANGE(0.91f, 0.35f, 0.05f);		// 画面の線・弾道と同じ、オレンジ
	const Vector3 LINE_WHITE(0.92f, 0.92f, 0.88f);
	const Vector3 SEAM_DARK(0.16f, 0.16f, 0.17f);
	const Vector3 BASE_DARK(0.20f, 0.20f, 0.22f);
	const Vector3 NEUTRAL(1.0f, 1.0f, 1.0f);

	// 床
	constexpr float PAVEMENT_INSET = 0.2f;			// 壁の判定の箱の厚みぶん、内側から
	constexpr float PAVEMENT_Y = 0.02f;				// 砂の床の、少し上（同じ高さだと、ちらつく）
	constexpr float PAVEMENT_BRIGHTNESS = 1.55f;	// 床の画像が暗いので、持ち上げる
	constexpr float TILE_PAVEMENT = 3.0f;

	// 縁・線
	constexpr float BORDER_WIDTH = 0.6f;			// 床の縁（壁ぎわ）のオレンジ
	constexpr float SHOOTING_LINE_WIDTH = 0.35f;	// 射線（オレンジ）
	constexpr float DISTANCE_LINE_WIDTH = 0.22f;	// 距離の線（白）
	constexpr float DECAL_Y = 0.035f;				// 舗装面に貼る線の高さ
	constexpr float NUMBER_WIDTH = 4.0f;			// 距離の数字の、大きさ
	constexpr float NUMBER_HEIGHT = 1.3f;
	constexpr float NUMBER_X = 5.5f;				// 数字を置く、左右の位置（±）。射線の後ろから見える範囲で、X = ±10 の台（幅4m）に、隠れない位置

	// 壁の帯・継ぎ目
	constexpr float WALL_INNER_INSET = 0.1f;		// 壁の見た目の面：広場の端から、内側へ（ArenaStage の THICKNESS の半分）
	constexpr float FACE_OFFSET = 0.012f;			// 壁の面に貼る帯・線の、浮かせる量（ちらつき防止）
	constexpr float WALL_BASE_HEIGHT = 0.5f;		// 壁の根元の、暗い帯の高さ
	constexpr float WALL_BAND_BOTTOM = 4.0f;		// オレンジの帯（目の高さの上）
	constexpr float WALL_BAND_TOP = 4.5f;
	constexpr float WALL_CROWN_HEIGHT = 0.35f;		// 壁の上端の、オレンジの線の高さ
	constexpr float WALL_SEAM_SPACING = 4.0f;		// 壁板の継ぎ目の間隔
	constexpr float WALL_SEAM_WIDTH = 0.06f;

	// 台の縁
	constexpr float TRIM_BAND_HEIGHT = 0.25f;		// 台の側面の、オレンジの帯の高さ

	// 天井の光る帯（蛍光灯）
	const Vector3 LIGHT_COLOR(1.0f, 0.98f, 0.92f);
	constexpr float LIGHT_SPACING = 12.0f;			// 帯の間隔（X・Z とも）
	constexpr float LIGHT_WIDTH = 0.7f;
	constexpr float LIGHT_LENGTH = 8.0f;
	constexpr float LIGHT_DROP = 0.03f;				// 天井から、下へ、浮かせる量（ちらつき防止）
}

// ---- FacilityMesh ----

void RangeFacility::FacilityMesh::Clear()
{
	m_vertices.clear();
	m_indices.clear();
}

void RangeFacility::FacilityMesh::AddRect(const Vector3& origin, const Vector3& axisU, float lenU,
	const Vector3& axisV, float lenV, float tile, const Vector3& color, const Vector2& uv0, const Vector2& uv1)
{
	Vector3 normal = axisU.Cross(axisV);
	normal.Normalize();
	const unsigned int base = static_cast<unsigned int>(m_vertices.size());

	const Vector3 p[4] =
	{
		origin,
		origin + axisU * lenU,
		origin + axisV * lenV,
		origin + axisU * lenU + axisV * lenV,
	};
	for (int i = 0; i < 4; ++i)
	{
		VERTEX_3D vtx{};
		vtx.Position = p[i];
		vtx.Normal = normal;
		vtx.Diffuse = Color(color.x, color.y, color.z, 1.0f);
		if (tile > 0.0f)
		{
			// 世界の座標に合わせて貼る（模様が、つながる）
			vtx.TexCoord = Vector2(p[i].Dot(axisU) / tile, p[i].Dot(axisV) / tile);
		}
		else
		{
			// 画像の一部を、そのまま貼る（i: 0=原点側, 1=U側, 2=V側, 3=両方）
			const float u = (i & 1) ? uv1.x : uv0.x;
			const float v = (i & 2) ? uv1.y : uv0.y;
			vtx.TexCoord = Vector2(u, v);
		}
		m_vertices.emplace_back(vtx);
	}
	m_indices.emplace_back(base + 0);
	m_indices.emplace_back(base + 1);
	m_indices.emplace_back(base + 2);
	m_indices.emplace_back(base + 1);
	m_indices.emplace_back(base + 3);
	m_indices.emplace_back(base + 2);
}

// ---- RangeFacility ----

RangeFacility::RangeFacility() = default;

void RangeFacility::Initialize(float halfWidth, float halfDepth, float wallHeight, bool withLanes, float shootingLineZ, bool withCeiling)
{
	m_withCeiling = withCeiling;
	m_halfWidth = halfWidth;
	m_halfDepth = halfDepth;
	m_wallHeight = wallHeight;
	m_withLanes = withLanes;
	m_shootingLineZ = shootingLineZ;
	m_trims.clear();
	m_lanesVisible = true;
	m_needsBuild = true;

	// ---- 画像 ----
	m_texturesLoaded =
		m_pavementTexture.Load(std::string(PAVEMENT_TEXTURE_PATH)) &&
		m_numberTexture.Load(std::string(NUMBER_TEXTURE_PATH));
	if (!m_texturesLoaded)
	{
		std::cerr << "RangeFacility: texture load failed (assets/stage/range_*.png)" << std::endl;
	}

	MATERIAL mtrl;
	mtrl.Ambient = Color(1.0f, 1.0f, 1.0f, 1.0f);
	mtrl.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
	mtrl.Emission = Color(0.0f, 0.0f, 0.0f, 0.0f);
	mtrl.Specular = Color(0.0f, 0.0f, 0.0f, 0.0f);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = m_texturesLoaded ? TRUE : FALSE;
	m_texturedMaterial.Create(mtrl);
	mtrl.TextureEnable = FALSE;
	m_flatMaterial.Create(mtrl);

	m_shader.Create("shader/unlitTextureVS.hlsl", "shader/unlitTexturePS.hlsl");
}

int RangeFacility::AddPlatformTrim(float centerX, float centerZ, float width, float depth, float height, int group)
{
	m_trims.push_back({ centerX, centerZ, width, depth, height, group, true });
	m_needsBuild = true;
	return static_cast<int>(m_trims.size()) - 1;
}

void RangeFacility::SetPlatformTrimPosition(int trim, float centerX, float centerZ)
{
	if (trim < 0 || trim >= static_cast<int>(m_trims.size()))
	{
		return;
	}
	m_trims[trim].cx = centerX;
	m_trims[trim].cz = centerZ;
	m_needsBuild = true;
}

void RangeFacility::SetGroupVisible(int group, bool visible)
{
	for (Trim& trim : m_trims)
	{
		if (trim.group == group)
		{
			trim.visible = visible;
		}
	}
	m_needsBuild = true;
}

void RangeFacility::SetLanesVisible(bool visible)
{
	m_lanesVisible = visible;
	m_needsBuild = true;
}

void RangeFacility::AddWallDecor(const Vector3& origin, const Vector3& axisU, float length)
{
	const Vector3 ey(0.0f, 1.0f, 0.0f);
	const float h = m_wallHeight;
	const bool tall = (h > WALL_BAND_TOP + 1.0f);

	// 根元の暗い帯（地面に、どっしり、座って見える）
	m_flatMesh.AddRect(origin, axisU, length, ey, WALL_BASE_HEIGHT, 0.0f, BASE_DARK);
	// 目の高さの少し上の、オレンジの帯
	m_flatMesh.AddRect(origin + ey * WALL_BAND_BOTTOM, axisU, length, ey, WALL_BAND_TOP - WALL_BAND_BOTTOM, 0.0f, ORANGE);
	// 上端のオレンジの線（空との境目に、輪郭を付ける）
	if (tall)
	{
		m_flatMesh.AddRect(origin + ey * (h - WALL_CROWN_HEIGHT), axisU, length, ey, WALL_CROWN_HEIGHT, 0.0f, ORANGE);
	}
	// 壁板の継ぎ目（暗い縦線。オレンジの帯には、重ねない）
	for (float s = WALL_SEAM_SPACING; s < length - 0.5f; s += WALL_SEAM_SPACING)
	{
		const Vector3 o = origin + axisU * (s - WALL_SEAM_WIDTH * 0.5f);
		m_flatMesh.AddRect(o + ey * WALL_BASE_HEIGHT, axisU, WALL_SEAM_WIDTH, ey, WALL_BAND_BOTTOM - WALL_BASE_HEIGHT, 0.0f, SEAM_DARK);
		if (tall)
		{
			m_flatMesh.AddRect(o + ey * WALL_BAND_TOP, axisU, WALL_SEAM_WIDTH, ey, h - WALL_CROWN_HEIGHT - WALL_BAND_TOP, 0.0f, SEAM_DARK);
		}
	}
}

void RangeFacility::BuildMeshes()
{
	m_pavementMesh.Clear();
	m_flatMesh.Clear();
	m_numberMesh.Clear();

	const Vector3 ex(1.0f, 0.0f, 0.0f);
	const Vector3 ey(0.0f, 1.0f, 0.0f);
	const Vector3 ez(0.0f, 0.0f, 1.0f);
	const float pw = m_halfWidth - PAVEMENT_INSET;
	const float pd = m_halfDepth - PAVEMENT_INSET;
	const float shade = PAVEMENT_BRIGHTNESS;

	// ---- 床の舗装（広場の全面）----
	m_pavementMesh.AddRect(Vector3(-pw, PAVEMENT_Y, -pd), ex, 2.0f * pw, ez, 2.0f * pd, TILE_PAVEMENT, Vector3(shade, shade, shade));

	// ---- 床の縁（壁ぎわに、オレンジの太い線。4辺）----
	m_flatMesh.AddRect(Vector3(-pw, DECAL_Y, -pd), ez, 2.0f * pd, ex, BORDER_WIDTH, 0.0f, ORANGE);				// 左
	m_flatMesh.AddRect(Vector3(pw - BORDER_WIDTH, DECAL_Y, -pd), ez, 2.0f * pd, ex, BORDER_WIDTH, 0.0f, ORANGE);	// 右
	m_flatMesh.AddRect(Vector3(-pw, DECAL_Y, -pd), ex, 2.0f * pw, ez, BORDER_WIDTH, 0.0f, ORANGE);				// 手前
	m_flatMesh.AddRect(Vector3(-pw, DECAL_Y, pd - BORDER_WIDTH), ex, 2.0f * pw, ez, BORDER_WIDTH, 0.0f, ORANGE);	// 奥

	// ---- 射撃レーン：射線（オレンジ）と、距離の線（白）・数字 ----
	if (m_withLanes && m_lanesVisible)
	{
		m_flatMesh.AddRect(Vector3(-pw + BORDER_WIDTH, DECAL_Y, m_shootingLineZ - SHOOTING_LINE_WIDTH * 0.5f), ex,
			2.0f * (pw - BORDER_WIDTH), ez, SHOOTING_LINE_WIDTH, 0.0f, ORANGE);
		const float distances[3] = { 10.0f, 20.0f, 30.0f };
		for (int i = 0; i < 3; ++i)
		{
			const float z = m_shootingLineZ + distances[i];
			if (z + 1.0f > pd - BORDER_WIDTH) { continue; }	// 奥の縁より向こうは、描かない
			m_flatMesh.AddRect(Vector3(-pw + BORDER_WIDTH, DECAL_Y, z - DISTANCE_LINE_WIDTH * 0.5f), ex, 2.0f * (pw - BORDER_WIDTH),
				ez, DISTANCE_LINE_WIDTH, 0.0f, LINE_WHITE);

			// 距離の数字：線の手前（射線側）に。文字は、射線側から読める向き（上が、奥）
			const float v0 = static_cast<float>(i) / 3.0f;
			const float v1 = static_cast<float>(i + 1) / 3.0f;
			for (const float side : { -1.0f, 1.0f })
			{
				const float cx = side * NUMBER_X;
				// 画像の上（v 小）が、奥（+Z）側になるよう、V軸を -Z に取る
				m_numberMesh.AddRect(Vector3(cx - NUMBER_WIDTH * 0.5f, DECAL_Y + 0.003f, z - 0.5f), ex, NUMBER_WIDTH,
					-ez, NUMBER_HEIGHT, 0.0f, NEUTRAL, Vector2(0.0f, v0), Vector2(1.0f, v1));
			}
		}
	}

	// ---- 壁（4方向）の、帯と継ぎ目。壁の見た目の面に、わずかに浮かせて貼る ----
	const float iw = m_halfWidth - WALL_INNER_INSET;
	const float id = m_halfDepth - WALL_INNER_INSET;
	AddWallDecor(Vector3(-iw, 0.0f, id - FACE_OFFSET), ex, 2.0f * iw);			// 奥（北）
	AddWallDecor(Vector3(-iw, 0.0f, -id + FACE_OFFSET), ex, 2.0f * iw);			// 手前（南）
	AddWallDecor(Vector3(iw - FACE_OFFSET, 0.0f, -id), ez, 2.0f * id);			// 右（東）
	AddWallDecor(Vector3(-iw + FACE_OFFSET, 0.0f, -id), ez, 2.0f * id);			// 左（西）

	// ---- 台の縁（側面の、上のほうに、オレンジの帯。目の高さから、見えるように）----
	for (const Trim& t : m_trims)
	{
		if (!t.visible)
		{
			continue;
		}
		const float x0 = t.cx - t.w * 0.5f;
		const float zz0 = t.cz - t.d * 0.5f;
		const float bandBottom = t.h - TRIM_BAND_HEIGHT;
		m_flatMesh.AddRect(Vector3(x0, bandBottom, zz0 - FACE_OFFSET), ex, t.w, ey, TRIM_BAND_HEIGHT, 0.0f, ORANGE);		// 手前（射線側）の面
		m_flatMesh.AddRect(Vector3(x0 - FACE_OFFSET, bandBottom, zz0), ez, t.d, ey, TRIM_BAND_HEIGHT, 0.0f, ORANGE);		// 左の面
		m_flatMesh.AddRect(Vector3(x0 + t.w + FACE_OFFSET, bandBottom, zz0), ez, t.d, ey, TRIM_BAND_HEIGHT, 0.0f, ORANGE);	// 右の面
	}

	// ---- 天井の光る帯（蛍光灯）：格子状に。画像なし、白（少し暖かい）----
	if (m_withCeiling)
	{
		const float y = m_wallHeight - LIGHT_DROP;
		// 入る本数を数えて、中央にそろえる（広場の長さが、間隔の倍数でなくても、左右・前後が対称になる）
		const int countX = static_cast<int>(2.0f * m_halfWidth / LIGHT_SPACING);
		const int countZ = static_cast<int>(2.0f * m_halfDepth / LIGHT_SPACING);
		for (int ix = 0; ix < countX; ++ix)
		{
			const float lx = (static_cast<float>(ix) - static_cast<float>(countX - 1) * 0.5f) * LIGHT_SPACING;
			for (int iz = 0; iz < countZ; ++iz)
			{
				const float lz = (static_cast<float>(iz) - static_cast<float>(countZ - 1) * 0.5f) * LIGHT_SPACING;
				m_flatMesh.AddRect(Vector3(lx - LIGHT_WIDTH * 0.5f, y, lz - LIGHT_LENGTH * 0.5f), ex, LIGHT_WIDTH,
					ez, LIGHT_LENGTH, 0.0f, LIGHT_COLOR);
			}
		}
	}

	m_pavementRenderer.Init(m_pavementMesh);
	m_flatRenderer.Init(m_flatMesh);
	if (!m_numberMesh.GetVertices().empty())
	{
		m_numberRenderer.Init(m_numberMesh);	// 数字が無い（レーンが無い）時は、空の形から、描画の準備をすると、エラーになるので、飛ばす
	}
	m_needsBuild = false;
}

void RangeFacility::Draw()
{
	if (m_needsBuild)
	{
		BuildMeshes();
	}

	Matrix4x4 identity = Matrix4x4::Identity;
	Renderer::SetWorldMatrix(&identity);
	Renderer::DisableCulling(false);	// 面の向きでの除外は切る（回り方を、気にしなくてよいように）

	m_shader.SetGPU();

	m_texturedMaterial.SetDiffuse(Color(1.0f, 1.0f, 1.0f, 1.0f));
	m_texturedMaterial.Update();
	m_pavementTexture.SetGPU();
	m_pavementRenderer.Draw();

	// 画像なし：色そのまま（縁・線・壁の帯・台の縁）
	m_flatMaterial.SetDiffuse(Color(1.0f, 1.0f, 1.0f, 1.0f));
	m_flatMaterial.Update();
	m_flatRenderer.Draw();

	// 距離の数字：白い文字を、加算合成で、床の上に重ねる（レーンがある時だけ）
	if (m_withLanes && m_lanesVisible && !m_numberMesh.GetVertices().empty())
	{
		m_texturedMaterial.Update();
		Renderer::SetDepthWriteEnable(false);
		Renderer::SetBlendState(BS_ADDITIVE);
		m_numberTexture.SetGPU();
		m_numberRenderer.Draw();
		Renderer::SetBlendState(BS_ALPHABLEND);
		Renderer::SetDepthWriteEnable(true);
	}

	Renderer::DisableCulling(true);
}
