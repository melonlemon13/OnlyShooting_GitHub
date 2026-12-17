#include "MuzzleBarrel.h"

#include "../system/meshmanager.h"
#include "../system/CShader.h"
#include "../system/CTexture.h"
#include "../system/renderer.h"

#include <cmath>

// staticメンバ変数の定義
CStaticMesh MuzzleBarrel::s_Mesh;
CStaticMeshRenderer MuzzleBarrel::s_Renderer;

namespace
{
	constexpr const char* MODEL_PATH = "assets/model/viewmodel/gun/Rifle_01.fbx";
	constexpr const char* MODEL_DIRECTORY = "assets/model/viewmodel/gun";
	constexpr const char* TEXTURE_PATH = "assets/model/viewmodel/gun/Rifle_01_Albedo.png";

	constexpr float MODEL_UNIT_TO_METER = 0.01f;	// モデルの単位は cm

	// 銃口の位置・向き（モデルの局所座標。計測した値）
	//   ・先端：X = 60.02。銃身の向きが +X
	//   ・銃身の中心：Y = 0、Z = -16.5（Z が上。AssaultRifle の銃口の位置の初期値と同じ）
	constexpr float MUZZLE_TIP_X = 60.02f;
	constexpr float BORE_Y = 0.0f;
	constexpr float BORE_Z = -16.5f;

	// 発砲の反動（値は仮。見て直す）。弾の8倍の大きさに合わせた、大きめの動き（ユーザーが選んだ）
	constexpr float RECOIL_BACK = 0.40f;			// 後ろへ引かれる量（m）
	constexpr float RECOIL_PITCH_DEGREES = 8.0f;	// 先が上へはね上がる角度（度）
	constexpr float RECOIL_PIVOT_BACK = 1.5f;		// はね上がる時の、回転の中心（銃口の先端から、後ろへ何 m か。銃の本体のあたり）
	constexpr float RECOIL_KICK_SECONDS = 0.04f;	// 最大まで動く時間（秒）。ほぼ一瞬
	constexpr float RECOIL_RETURN_SECONDS = 0.35f;	// 元の位置へ戻る時間（秒）

	constexpr const char* SHADER_NAME = "ShaderMuzzleBarrel";
}

void MuzzleBarrel::Preload()
{
	static bool loaded = false;
	if (loaded)
	{
		return;
	}

	// モデルと画像（本編の銃と同じ手順）
	s_Mesh.Load(MODEL_PATH, MODEL_DIRECTORY);
	s_Renderer.Init(s_Mesh);

	std::unique_ptr<CTexture> texture = std::make_unique<CTexture>();
	texture->Load(TEXTURE_PATH);
	s_Renderer.ForceSetDiffuseTexture(0, std::move(texture));

	// 弾・的と同じ、照明なしのシェーダー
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

void MuzzleBarrel::Setup(const Vector3& origin, const Vector3& direction, float scale)
{
	m_Origin = origin;
	m_Direction = direction;
	m_Scale = scale;

	// まだ読み込んでいなければ、読み込む（通常は、シーンの読み込み中に済んでいる）
	Preload();
}

void MuzzleBarrel::Fire()
{
	m_RecoilTime = 0.0f;
}

void MuzzleBarrel::Initialize()
{
	// Setup() で必要な設定は完了している
}

void MuzzleBarrel::Update(uint64_t delta)
{
	// 反動の時間を進める（終わったら、止める）
	if (m_RecoilTime >= 0.0f)
	{
		m_RecoilTime += static_cast<float>(delta) / 1000000.0f;
		if (m_RecoilTime >= RECOIL_KICK_SECONDS + RECOIL_RETURN_SECONDS)
		{
			m_RecoilTime = -1.0f;
		}
	}
}

void MuzzleBarrel::Draw(uint64_t delta)
{
	(void)delta;

	// 向き：行ベクトルの規約で、行0＝モデルの X 軸（銃身の向き）、行1＝Y軸、行2＝Z軸（上）、行3＝位置。X×Y＝Z（弾・板の行列と同じ向き）
	const Vector3 forward = m_Direction;
	Vector3 up(0.0f, 1.0f, 0.0f);
	if (std::fabs(forward.y) > 0.99f)
	{
		up = Vector3(1.0f, 0.0f, 0.0f);	// 真上・真下へ撃つ時は、別の向きを基準にする
	}
	Vector3 zAxis = up - forward * up.Dot(forward);
	zAxis.Normalize();
	const Vector3 yAxis = zAxis.Cross(forward);	// Z×X＝Y

	const float s = MODEL_UNIT_TO_METER * m_Scale;

	// 位置：銃身の中心の先端（局所座標 (MUZZLE_TIP_X, BORE_Y, BORE_Z)）が、m_Origin に来るようにする
	Vector3 position = m_Origin
		- forward * (MUZZLE_TIP_X * s)
		- yAxis * (BORE_Y * s)
		- zAxis * (BORE_Z * s);

	// 発砲の反動：後ろへ引かれ、先が上へはね上がり、戻る。動きの量 a（0〜1）は、最初に一瞬で 1 になり、そのあと、ゆっくり 0 へ戻る
	Vector3 axisX = forward;
	Vector3 axisZ = zAxis;
	if (m_RecoilTime >= 0.0f)
	{
		float a = 0.0f;
		if (m_RecoilTime < RECOIL_KICK_SECONDS)
		{
			const float k = m_RecoilTime / RECOIL_KICK_SECONDS;
			a = 1.0f - (1.0f - k) * (1.0f - k);						// 出だしが速い
		}
		else
		{
			const float r = (m_RecoilTime - RECOIL_KICK_SECONDS) / RECOIL_RETURN_SECONDS;
			a = (1.0f - r) * (1.0f - r);							// 戻りは、最初が速く、終わりがゆっくり
		}

		// 先が上へはね上がる：銃身の向き（forward）を、上（zAxis）の方へ倒す。回転の中心は、銃口の先端から、RECOIL_PIVOT_BACK 後ろ
		const float angle = RECOIL_PITCH_DEGREES * 3.14159265f / 180.0f * a;
		const float c = std::cos(angle);
		const float sn = std::sin(angle);
		axisX = forward * c + zAxis * sn;
		axisZ = zAxis * c - forward * sn;
		const Vector3 pivot = m_Origin - forward * RECOIL_PIVOT_BACK;
		const Vector3 v = position - pivot;
		const float vf = v.Dot(forward);
		const float vu = v.Dot(zAxis);
		const float vy = v.Dot(yAxis);
		position = pivot + axisX * vf + axisZ * vu + yAxis * vy;

		// 後ろ（元の銃身の向きと逆）へ引かれる
		position -= forward * (RECOIL_BACK * a);
	}

	Matrix4x4 world = Matrix4x4::Identity;
	world._11 = axisX.x * s;  world._12 = axisX.y * s;  world._13 = axisX.z * s;
	world._21 = yAxis.x * s;  world._22 = yAxis.y * s;  world._23 = yAxis.z * s;
	world._31 = axisZ.x * s;  world._32 = axisZ.y * s;  world._33 = axisZ.z * s;
	world._41 = position.x;
	world._42 = position.y;
	world._43 = position.z;

	Renderer::SetWorldMatrix(&world);
	ShaderManager::Get<CShader>(SHADER_NAME)->SetGPU();
	s_Renderer.Draw();
}

void MuzzleBarrel::Finalize()
{
	// 現時点では解放するリソースは無い（モデルはstaticで、プログラム終了まで保持する）
}
