#include "BulletModel.h"

#include "../system/meshmanager.h"
#include "../system/CShader.h"
#include "../system/CTexture.h"
#include "../system/renderer.h"

#include <algorithm>
#include <cmath>

// staticメンバ変数の定義
CStaticMesh BulletModel::s_Mesh;
CStaticMeshRenderer BulletModel::s_Renderer;

namespace
{
	constexpr const char* MODEL_PATH = "assets/model/bullet/Projectiles.fbx";
	constexpr const char* MODEL_DIRECTORY = "assets/model/bullet";
	constexpr const char* TEXTURE_PATH = "assets/model/bullet/Projectiles_Albedo.png";	// fbx に埋め込まれた画像の場所は壊れているので、差し替える
	constexpr const char* BULLET_MESH_NAME = "Cylinder.007";	// とがった弾頭（薬莢なし）。fbx には、薬莢や、別の弾頭も、入っている

	constexpr float MODEL_UNIT_TO_METER = 0.01f;	// モデルの単位は cm
	constexpr float MODEL_LENGTH = 2.185f;			// 弾頭の長さ（モデルの単位）。原点が、弾頭の底。先端が、+X の側

	constexpr const char* SHADER_NAME = "ShaderBulletModel";
}

void BulletModel::Preload()
{
	static bool loaded = false;
	if (loaded)
	{
		return;
	}

	// モデルを読み込む。fbx の画像の場所は壊れているので、画像を差し替える（ReloadMagazine と同じ手順）
	s_Mesh.Load(MODEL_PATH, MODEL_DIRECTORY);
	s_Renderer.Init(s_Mesh);

	std::unique_ptr<CTexture> texture = std::make_unique<CTexture>();
	texture->Load(TEXTURE_PATH);
	s_Renderer.ForceSetDiffuseTexture(0, std::move(texture));

	// 何種類も入っている弾・薬莢のうち、使う1つだけを表示する。見つからなかった時は、先頭の部品
	int bulletSubset = s_Renderer.FindSubsetByMeshName(BULLET_MESH_NAME);
	if (bulletSubset < 0)
	{
		bulletSubset = 0;
	}
	for (int i = 0; i < s_Renderer.GetSubsetCount(); ++i)
	{
		s_Renderer.SetSubsetHidden(i, i != bulletSubset);
	}

	// シェーダーも、先に作る（最初の描画の瞬間に、コンパイルで、画面が止まらないように）
	if (ShaderManager::Get<CShader>(SHADER_NAME) == nullptr)
	{
		std::unique_ptr<CShader> shader = std::make_unique<CShader>();
		shader->Create(
			"shader/unlitTextureVS.hlsl",
			"shader/unlitTexturePS.hlsl"
		);
		ShaderManager::Register<CShader>(SHADER_NAME, std::move(shader));
	}

	loaded = true;
}

void BulletModel::Setup(std::shared_ptr<BulletTrack> track, const Vector3& direction, float scale, float spinTurnsPerSecond)
{
	m_Track = std::move(track);
	m_Direction = direction;
	m_Scale = scale;
	m_SpinSpeed = spinTurnsPerSecond * 6.2831853f;
	m_SpinAngle = 0.0f;

	// まだ読み込んでいなければ、読み込む（通常は、シーンの読み込み中に済んでいる）
	Preload();
}

void BulletModel::Initialize()
{
	// Setup() で必要な設定は完了している
}

void BulletModel::Update(uint64_t delta)
{
	// 実弾が消えたら（当たったら）、モデルも消える
	if (!m_Track || m_Track->ended)
	{
		Destroy();
		return;
	}

	// 長さの軸の回りに回す（回りすぎて、値が大きくならないよう、1回転で戻す）
	const float deltaSeconds = static_cast<float>(delta) / 1000000.0f;
	m_SpinAngle = std::fmod(m_SpinAngle + m_SpinSpeed * deltaSeconds, 6.2831853f);
}

void BulletModel::Draw(uint64_t delta)
{
	(void)delta;

	if (!m_Track || m_Track->ended)
	{
		return;
	}

	// 向き：行ベクトルの規約で、行0＝モデルの X 軸（長さ。先端の向き）、行1＝Y軸、行2＝Z軸、行3＝位置。
	// 弾は、長さの軸の回りに丸いので、Y・Z の向きは、どちらでも、見た目は同じ。上向きを基準に決める
	Vector3 forward = m_Direction;
	Vector3 up(0.0f, 1.0f, 0.0f);
	if (std::fabs(forward.y) > 0.99f)
	{
		up = Vector3(1.0f, 0.0f, 0.0f);	// 真上・真下へ飛ぶ時は、別の向きを基準にする
	}
	Vector3 baseY = up - forward * up.Dot(forward);
	baseY.Normalize();
	const Vector3 baseZ = forward.Cross(baseY);	// X×Y＝Z（他の板・モデルの行列と同じ向き）

	// 長さの軸（forward）の回りに、m_SpinAngle だけ、Y・Z を回す（X×Y＝Z の関係は、そのまま）
	const float c = std::cos(m_SpinAngle);
	const float sn = std::sin(m_SpinAngle);
	const Vector3 yAxis = baseY * c + baseZ * sn;
	const Vector3 zAxis = baseZ * c - baseY * sn;

	const float s = MODEL_UNIT_TO_METER * m_Scale;

	// 位置：弾頭の先端が、実弾の位置（headPos）。底は、そこから弾頭の長さだけ後ろ（当たった面に、めり込まないように）
	const Vector3 basePos = m_Track->headPos - forward * (MODEL_LENGTH * s);

	Matrix4x4 world = Matrix4x4::Identity;
	world._11 = forward.x * s; world._12 = forward.y * s; world._13 = forward.z * s;
	world._21 = yAxis.x * s;   world._22 = yAxis.y * s;   world._23 = yAxis.z * s;
	world._31 = zAxis.x * s;   world._32 = zAxis.y * s;   world._33 = zAxis.z * s;
	world._41 = basePos.x;
	world._42 = basePos.y;
	world._43 = basePos.z;

	Renderer::SetWorldMatrix(&world);
	ShaderManager::Get<CShader>(SHADER_NAME)->SetGPU();
	s_Renderer.Draw();
}

void BulletModel::Finalize()
{
	// 現時点では解放するリソースは無い（モデルはstaticで、プログラム終了まで保持する）
}
