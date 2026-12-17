#include "ArenaStage.h"

#include <algorithm>
#include <cmath>
#include <iostream>

#include "../system/StageCollider.h"
#include "../system/renderer.h"

namespace
{
	// 画像の置き場所（Poly Haven, CC0）
	constexpr const char* FLOOR_TEXTURE_PATH = "assets/stage/dense_sand_diff_2k.jpg";	// 床：砂
	constexpr const char* WALL_TEXTURE_PATH = "assets/stage/cliff_side_diff_2k.jpg";	// 壁・台：砂岩の崖
	constexpr const char* SKY_TEXTURE_PATH = "assets/stage/qwantani_noon_puresky_2k.hdr";	// 空：晴れの正午（正距円筒図法）

	// 向きごとの明るさ（光の計算は無いので、色を掛けて、陰影の代わりにする。1.0 が、画像そのままの明るさ）
	constexpr float BRIGHTNESS_FLOOR = 1.00f;
	constexpr float BRIGHTNESS_CEILING = 0.65f;	// 天井：壁より、少し暗い（光が、当たりにくい）
	constexpr float BRIGHTNESS_TOP = 1.00f;		// 台の上面
	constexpr float BRIGHTNESS_NORTH = 1.00f;
	constexpr float BRIGHTNESS_EAST = 0.85f;
	constexpr float BRIGHTNESS_WEST = 0.80f;
	constexpr float BRIGHTNESS_SOUTH = 0.70f;

	// 壁を描く向き（Y軸まわりの回転）。平面は、回さないと、-Z方向（手前）を向く。壁は、広場の「内側」を向ける
	constexpr float WALL_ROT_NORTH = 0.0f;				// 北の壁（+Zにある）：内側（-Z側）を向く
	constexpr float WALL_ROT_SOUTH = DirectX::XM_PI;		// 南の壁（-Zにある）：内側（+Z側）を向く
	constexpr float WALL_ROT_EAST = DirectX::XM_PIDIV2;	// 東の壁（+Xにある）：内側（-X側）を向く
	constexpr float WALL_ROT_WEST = -DirectX::XM_PIDIV2;	// 西の壁（-Xにある）：内側（+X側）を向く

	// 台の側面を描く向き。台は、「外側」から見るので、壁とは逆向きになる
	constexpr float PLATFORM_ROT_SOUTH = 0.0f;				// 南の面（-Z側）：外（-Z側）を向く
	constexpr float PLATFORM_ROT_NORTH = DirectX::XM_PI;	// 北の面（+Z側）：外（+Z側）を向く
	constexpr float PLATFORM_ROT_EAST = -DirectX::XM_PIDIV2;	// 東の面（+X側）：外（+X側）を向く
	constexpr float PLATFORM_ROT_WEST = DirectX::XM_PIDIV2;	// 西の面（-X側）：外（-X側）を向く

	// 画像の繰り返し数（= 平面の分割数。CPlaneMeshは、1分割ごとにテクスチャが1回繰り返される）。長さと、1枚の大きさから決める
	int TileCount(float length, float tileSize)
	{
		return std::max(1, static_cast<int>(std::lround(length / tileSize)));
	}
}

void ArenaStage::Initialize(float halfWidth, float halfDepth, float wallHeight)
{
	m_halfWidth = halfWidth;
	m_halfDepth = halfDepth;
	m_wallHeight = wallHeight;
	m_enclosed = false;
	const float width = halfWidth * 2.0f;	// 広場のX方向の長さ
	const float depth = halfDepth * 2.0f;	// 広場のZ方向の長さ

	// 前に置いた台は、消す
	m_platforms.clear();
	m_obstacles.clear();

	// ---- 当たり判定（弾が床・壁に当たったかを調べるため）----
	// ※ 位置・サイズは Draw() で描いている床・壁と同じ値にして、見た目と判定がずれないようにする
	StageCollider::Clear();	// 前に別のシーンが登録した物が残っていても消す
	// 空の当たり判定：見えている空（SkyDome）と同じ球。何にも当たらず空まで飛んだ弾は、ここで消える
	StageCollider::SetSkyDome(Vector3(0.0f, 0.0f, 0.0f), SkyDome::RADIUS);
	StageCollider::AddBox(Vector3(0.0f, -THICKNESS * 0.5f, 0.0f),
		Vector3(width, THICKNESS, depth));	// 床
	StageCollider::AddBox(Vector3(0.0f, m_wallHeight * 0.5f, halfDepth),
		Vector3(width, m_wallHeight, THICKNESS));	// 北の壁
	StageCollider::AddBox(Vector3(0.0f, m_wallHeight * 0.5f, -halfDepth),
		Vector3(width, m_wallHeight, THICKNESS));	// 南の壁
	StageCollider::AddBox(Vector3(halfWidth, m_wallHeight * 0.5f, 0.0f),
		Vector3(THICKNESS, m_wallHeight, depth));	// 東の壁
	StageCollider::AddBox(Vector3(-halfWidth, m_wallHeight * 0.5f, 0.0f),
		Vector3(THICKNESS, m_wallHeight, depth));	// 西の壁

	// ---- 見た目：床と壁の平面 ----
	// 床：XZ平面。法線は上
	m_floorMesh.Init(TileCount(width, FLOOR_TILE_SIZE), TileCount(depth, FLOOR_TILE_SIZE), width, depth,
		Color(1.0f, 1.0f, 1.0f, 1.0f), Vector3(0.0f, 1.0f, 0.0f), true);
	m_floorRenderer.Init(m_floorMesh);

	// 壁：XY平面。法線は手前(-Z)。北・南の壁と、東・西の壁で、長さが違うので、2種類を作る（それぞれ、回して使う）
	const int wallDivisionsY = TileCount(m_wallHeight, WALL_TILE_SIZE);
	m_wallMeshNS.Init(TileCount(width, WALL_TILE_SIZE), wallDivisionsY, width, m_wallHeight,
		Color(1.0f, 1.0f, 1.0f, 1.0f), Vector3(0.0f, 0.0f, -1.0f));
	m_wallRendererNS.Init(m_wallMeshNS);

	m_wallMeshEW.Init(TileCount(depth, WALL_TILE_SIZE), wallDivisionsY, depth, m_wallHeight,
		Color(1.0f, 1.0f, 1.0f, 1.0f), Vector3(0.0f, 0.0f, -1.0f));
	m_wallRendererEW.Init(m_wallMeshEW);

	// ---- テクスチャ ----
	// 読み込みに失敗した時は、テクスチャなし（色だけ）で描く
	const bool floorLoaded = m_floorTexture.Load(std::string(FLOOR_TEXTURE_PATH));
	const bool wallLoaded = m_wallTexture.Load(std::string(WALL_TEXTURE_PATH));
	if (!floorLoaded)
	{
		std::cerr << "ArenaStage: floor texture load failed: " << FLOOR_TEXTURE_PATH << std::endl;
	}
	if (!wallLoaded)
	{
		std::cerr << "ArenaStage: wall texture load failed: " << WALL_TEXTURE_PATH << std::endl;
	}

	// ---- マテリアルとシェーダー ----
	MATERIAL mtrl;
	mtrl.Ambient = Color(1.0f, 1.0f, 1.0f, 1.0f);
	mtrl.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
	mtrl.Emission = Color(0.0f, 0.0f, 0.0f, 0.0f);
	mtrl.Specular = Color(0.0f, 0.0f, 0.0f, 0.0f);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = (floorLoaded && wallLoaded) ? TRUE : FALSE;
	m_material.Create(mtrl);

	m_shader.Create(
		"shader/unlitTextureVS.hlsl",
		"shader/unlitTexturePS.hlsl");

	// ---- 空（写真）----
	// 読み込みに失敗した時は、空は描かれず、下の背景色（薄く霞んだ青）のままになる
	// ※ 空の画像は、ここでは読み込まない（約170msかかる。天井で囲う場面では、使わないため）。空を描く時（天井が無い時）に、初めて読み込む
	m_skyLoaded = false;

	// ---- 背景色：空の写真で覆われない場所（読み込み失敗時）の色。砂漠らしい、薄く霞んだ青 ----
	Renderer::SetClearColor(0.70f, 0.80f, 0.90f, 1.0f);
}

void ArenaStage::SetEnclosed(bool enclosed)
{
	m_enclosed = enclosed;
	if (enclosed)
	{
		// 天井の当たり判定：壁の上端の高さの、すぐ上。弾が、上へ抜けずに、天井に当たる
		StageCollider::AddBox(Vector3(0.0f, m_wallHeight + THICKNESS * 0.5f, 0.0f),
			Vector3((m_halfWidth + THICKNESS) * 2.0f, THICKNESS, (m_halfDepth + THICKNESS) * 2.0f));
	}
}

void ArenaStage::SetWallTexture(const std::string& path)
{
	if (!m_wallTexture.Load(path))
	{
		std::cerr << "ArenaStage: wall texture load failed: " << path << std::endl;
		m_wallTexture.Load(std::string(WALL_TEXTURE_PATH));	// 失敗したら、元の（崖の）画像に戻す
	}
}

int ArenaStage::AddPlatform(float centerX, float centerZ, float width, float depth, float height, int group)
{
	auto platform = std::make_unique<Platform>();
	platform->center = Vector3(centerX, height * 0.5f, centerZ);	// 箱の中心（高さの半分の所）
	platform->width = width;
	platform->depth = depth;
	platform->height = height;
	platform->group = group;

	const Color white(1.0f, 1.0f, 1.0f, 1.0f);
	const int divisionsY = TileCount(height, WALL_TILE_SIZE);

	// 上面：XZ平面。法線は上
	platform->topMesh.Init(TileCount(width, WALL_TILE_SIZE), TileCount(depth, WALL_TILE_SIZE), width, depth,
		white, Vector3(0.0f, 1.0f, 0.0f), true);
	platform->topRenderer.Init(platform->topMesh);

	// 南北の面：XY平面。幅 × 高さ
	platform->sideXMesh.Init(TileCount(width, WALL_TILE_SIZE), divisionsY, width, height,
		white, Vector3(0.0f, 0.0f, -1.0f));
	platform->sideXRenderer.Init(platform->sideXMesh);

	// 東西の面：XY平面。奥行き × 高さ（回して使う）
	platform->sideZMesh.Init(TileCount(depth, WALL_TILE_SIZE), divisionsY, depth, height,
		white, Vector3(0.0f, 0.0f, -1.0f));
	platform->sideZRenderer.Init(platform->sideZMesh);

	// 弾の当たり判定と、プレイヤーを押し戻す箱に、登録する（見た目と、同じ位置・大きさ）
	platform->colliderBox = StageCollider::AddBox(platform->center, Vector3(width, height, depth), group);

	m_platforms.push_back(std::move(platform));
	RebuildObstacles();
	return static_cast<int>(m_platforms.size()) - 1;
}

void ArenaStage::SetPlatformPosition(int platform, float centerX, float centerZ)
{
	if (platform < 0 || platform >= static_cast<int>(m_platforms.size()))
	{
		return;
	}
	Platform& p = *m_platforms[platform];
	p.center.x = centerX;
	p.center.z = centerZ;
	StageCollider::MoveBox(p.colliderBox, p.center, Vector3(p.width, p.height, p.depth));
	RebuildObstacles();
}

void ArenaStage::SetGroupVisible(int group, bool visible)
{
	for (const std::unique_ptr<Platform>& platform : m_platforms)
	{
		if (platform->group == group)
		{
			platform->visible = visible;
		}
	}
	StageCollider::SetGroupEnabled(group, visible);
	RebuildObstacles();
}

void ArenaStage::RebuildObstacles()
{
	m_obstacles.clear();
	for (const std::unique_ptr<Platform>& platform : m_platforms)
	{
		if (platform->visible)
		{
			m_obstacles.push_back(GM31::GE::Collision::SetAABB(platform->center, platform->width, platform->height, platform->depth));
		}
	}
}

void ArenaStage::Draw()
{
	// 空を先に描く（奥行きは書き込まないので、先に描いた敵などは隠れず、後で描く床・壁は、空の上に重なる）
	if (!m_enclosed)
	{
		// 天井が無い時だけ、空を描く。初めて描く時に、画像を読み込む（読み込みに失敗しても、フラグは立てる。Draw() は、何も描かない）
		if (!m_skyLoaded)
		{
			m_sky.Initialize(SKY_TEXTURE_PATH);
			m_skyLoaded = true;
		}
		m_sky.Draw();
	}

	m_shader.SetGPU();

	// 1枚の平面を、指定の位置・向き・明るさで描く（描く前に、画像は、呼ぶ側で決めておく）
	auto drawPlane = [&](CMeshRenderer& renderer, float rotY, const Vector3& pos, float brightness)
		{
			Matrix4x4 mtx = Matrix4x4::CreateRotationY(rotY) * Matrix4x4::CreateTranslation(pos);
			Renderer::SetWorldMatrix(&mtx);

			m_material.SetDiffuse(Color(brightness, brightness, brightness, 1.0f));
			m_material.Update();
			renderer.Draw();
		};

	// ---- 床（原点の、高さ0に、そのまま置く）----
	m_floorTexture.SetGPU();
	drawPlane(m_floorRenderer, 0.0f, Vector3(0.0f, 0.0f, 0.0f), BRIGHTNESS_FLOOR);

	// ---- 壁（4枚）：内側を向けて、当たり判定の箱の内側の面に合わせて置く ----
	m_wallTexture.SetGPU();

	const float wallCenterY = m_wallHeight * 0.5f;
	const float innerOffsetX = m_halfWidth - THICKNESS * 0.5f;	// 箱の中心から、内側の面までの距離
	const float innerOffsetZ = m_halfDepth - THICKNESS * 0.5f;

	drawPlane(m_wallRendererNS, WALL_ROT_NORTH, Vector3(0.0f, wallCenterY, innerOffsetZ), BRIGHTNESS_NORTH);
	drawPlane(m_wallRendererNS, WALL_ROT_SOUTH, Vector3(0.0f, wallCenterY, -innerOffsetZ), BRIGHTNESS_SOUTH);
	drawPlane(m_wallRendererEW, WALL_ROT_EAST, Vector3(innerOffsetX, wallCenterY, 0.0f), BRIGHTNESS_EAST);
	drawPlane(m_wallRendererEW, WALL_ROT_WEST, Vector3(-innerOffsetX, wallCenterY, 0.0f), BRIGHTNESS_WEST);

	// ---- 天井（囲っている時だけ）：床の板を、上下ひっくり返して、壁の上端の高さに張る。画像は、壁と同じ ----
	if (m_enclosed)
	{
		Matrix4x4 ceilingMtx = Matrix4x4::CreateRotationX(DirectX::XM_PI) * Matrix4x4::CreateTranslation(Vector3(0.0f, m_wallHeight, 0.0f));
		Renderer::SetWorldMatrix(&ceilingMtx);
		m_material.SetDiffuse(Color(BRIGHTNESS_CEILING, BRIGHTNESS_CEILING, BRIGHTNESS_CEILING, 1.0f));
		m_material.Update();
		m_floorRenderer.Draw();
	}

	// ---- 台：上面と、外を向けた4つの側面（壁と同じ崖の画像）----
	for (const std::unique_ptr<Platform>& platform : m_platforms)
	{
		if (!platform->visible)
		{
			continue;
		}
		const Vector3& c = platform->center;
		const float halfW = platform->width * 0.5f;
		const float halfD = platform->depth * 0.5f;

		drawPlane(platform->topRenderer, 0.0f, Vector3(c.x, platform->height, c.z), BRIGHTNESS_TOP);
		drawPlane(platform->sideXRenderer, PLATFORM_ROT_SOUTH, Vector3(c.x, c.y, c.z - halfD), BRIGHTNESS_SOUTH);
		drawPlane(platform->sideXRenderer, PLATFORM_ROT_NORTH, Vector3(c.x, c.y, c.z + halfD), BRIGHTNESS_NORTH);
		drawPlane(platform->sideZRenderer, PLATFORM_ROT_EAST, Vector3(c.x + halfW, c.y, c.z), BRIGHTNESS_EAST);
		drawPlane(platform->sideZRenderer, PLATFORM_ROT_WEST, Vector3(c.x - halfW, c.y, c.z), BRIGHTNESS_WEST);
	}
}
