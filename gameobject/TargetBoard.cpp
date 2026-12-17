#include "TargetBoard.h"
#include	"EnemyHealthBar.h"

#include "../system/meshmanager.h"
#include "../system/CShader.h"
#include "../system/CTexture.h"
#include "../system/renderer.h"
#include "../system/LoadingScreen.h"

#include <algorithm>
#include <cmath>

// staticメンバ変数の定義
std::vector<TargetBoard*> TargetBoard::s_targets;
CStaticMesh TargetBoard::m_Mesh;
CStaticMesh TargetBoard::m_HitMesh;
CStaticMeshRenderer TargetBoard::m_MeshRenderer;
CStaticMeshRenderer TargetBoard::m_HitMeshRenderer;

namespace
{
	// 当たり判定の箱（モデルの座標、m。足元が原点で、面は -Z を向く）
	struct TargetBox
	{
		Vector3 min;
		Vector3 max;
	};

	// 光る面（と、その裏板）。ここに当たった時だけ、ダメージがある
	const TargetBox FACE_BOX = { { -0.5f, 1.1f, -0.012f }, { 0.5f, 2.1f, 0.07f } };

	// 枠と脚。モデルの形（range_target.obj）に合わせた、大まかな箱の集まり
	const TargetBox STAND_BOXES[] =
	{
		// 枠：上・下・左・右
		{ { -0.51f,  2.105f, -0.05f }, {  0.51f,  2.17f,  0.07f } },
		{ { -0.51f,  1.03f,  -0.05f }, {  0.51f,  1.095f, 0.07f } },
		{ { -0.585f, 1.105f, -0.05f }, { -0.505f, 2.095f, 0.07f } },
		{ {  0.505f, 1.105f, -0.05f }, {  0.585f, 2.095f, 0.07f } },
		// 脚（左）：上の柱・外へ開く部分（2段）・下の柱・足の板
		{ { -0.69f, 0.72f,  -0.03f }, { -0.575f, 1.58f,  0.06f } },
		{ { -0.74f, 0.575f, -0.03f }, { -0.575f, 0.72f,  0.06f } },
		{ { -0.80f, 0.43f,  -0.03f }, { -0.65f,  0.575f, 0.06f } },
		{ { -0.80f, 0.07f,  -0.03f }, { -0.69f,  0.43f,  0.06f } },
		{ { -0.93f, 0.0f,   -0.20f }, { -0.60f,  0.07f,  0.22f } },
		// 脚（右）
		{ { 0.575f, 0.72f,  -0.03f }, { 0.69f, 1.58f,  0.06f } },
		{ { 0.575f, 0.575f, -0.03f }, { 0.74f, 0.72f,  0.06f } },
		{ { 0.65f,  0.43f,  -0.03f }, { 0.80f, 0.575f, 0.06f } },
		{ { 0.69f,  0.07f,  -0.03f }, { 0.80f, 0.43f,  0.06f } },
		{ { 0.60f,  0.0f,   -0.20f }, { 0.93f, 0.07f,  0.22f } },
		// 横の棒：上・下・底
		{ { -0.69f, 0.69f, -0.02f }, { 0.69f, 0.77f,  0.05f } },
		{ { -0.70f, 0.22f, -0.02f }, { 0.70f, 0.30f,  0.05f } },
		{ { -0.80f, 0.0f,  -0.05f }, { 0.80f, 0.045f, 0.06f } },
	};

	// 的全体を囲む箱（プレイヤーが通り抜けないようにするため）
	const TargetBox SOLID_BOX = { { -0.93f, 0.0f, -0.20f }, { 0.93f, 2.17f, 0.22f } };

	// 線分（p0 から d だけ進む）と箱の交差判定（スラブ法）。
	// X・Y・Zの各軸について「箱の中にいる区間（tの範囲）」を求め、3軸の区間が重なっていれば当たり。
	// outT＝箱に入る位置（0=始点、1=終点）、outNormal＝入った面の向き
	bool IntersectBox(const Vector3& p0, const Vector3& d, const TargetBox& box, float& outT, Vector3& outNormal)
	{
		const float org[3] = { p0.x, p0.y, p0.z };
		const float dir[3] = { d.x, d.y, d.z };
		const float boxMin[3] = { box.min.x, box.min.y, box.min.z };
		const float boxMax[3] = { box.max.x, box.max.y, box.max.z };

		float tEnter = 0.0f;
		float tExit = 1.0f;
		int enterAxis = -1;			// 最後に入った面の軸（法線を決めるために使う）
		float enterSign = 0.0f;		// その面の向き（-1=最小側の面、+1=最大側の面）

		for (int i = 0; i < 3; i++)
		{
			if (fabsf(dir[i]) < 1e-8f)
			{
				// この軸方向に動かない線分：箱の範囲の外にいるなら、当たらない
				if (org[i] < boxMin[i] || org[i] > boxMax[i])
				{
					return false;
				}
				continue;
			}

			const float invDir = 1.0f / dir[i];
			float t1 = (boxMin[i] - org[i]) * invDir;
			float t2 = (boxMax[i] - org[i]) * invDir;
			float sign = -1.0f;
			if (t1 > t2)
			{
				std::swap(t1, t2);
				sign = 1.0f;
			}

			if (t1 > tEnter)
			{
				tEnter = t1;
				enterAxis = i;
				enterSign = sign;
			}
			if (t2 < tExit)
			{
				tExit = t2;
			}
			if (tEnter > tExit)
			{
				return false;
			}
		}

		outT = tEnter;
		if (enterAxis >= 0)
		{
			float n[3] = { 0.0f, 0.0f, 0.0f };
			n[enterAxis] = enterSign;
			outNormal = Vector3(n[0], n[1], n[2]);
		}
		else
		{
			// 始点がすでに箱の中にある場合は、進行方向と逆向きを面の向きとする
			outNormal = -d;
			outNormal.Normalize();
		}
		return true;
	}
}

void TargetBoard::LoadModel()
{
	// 1度だけ読み込むようにするためのフラグ
	static bool loaded = false;
	if (loaded)
	{
		return;
	}

	// モデル読み込み
	// ※ レンダラーのInit()は、メッシュが持つテクスチャの入れ物を「受け取って」しまうため、同じメッシュで
	//   2つ目のレンダラーをInit()すると、入れ物が空になり、画像が貼れない（真っ白になる）。
	//   そのため、被弾直後用には、同じモデルをもう一度読み込んで使う（モデルは小さいので負担はほぼ無い）
	const char* modelPath = "assets/model/range_target/range_target.obj";
	const char* textureDirectory = "assets/model/range_target";
	m_Mesh.Load(modelPath, textureDirectory);
	m_MeshRenderer.Init(m_Mesh);
	m_HitMesh.Load(modelPath, textureDirectory);
	m_HitMeshRenderer.Init(m_HitMesh);

	// 面（マテリアル "Face"）の画像を差し替える（青＝普段、赤＝被弾直後）
	// ※ 遠くの的の細い線がちらつかないように、縮小版（ミップマップ）付きで読み込んだ画像にする
	auto setFaceTexture = [](CStaticMesh& mesh, CStaticMeshRenderer& renderer, const char* path)
		{
			for (const auto& subset : mesh.GetSubsets())
			{
				if (subset.MtrlName == "Face")
				{
					std::unique_ptr<CTexture> texture = std::make_unique<CTexture>();
					if (texture->LoadWithMipmaps(path))
					{
						renderer.ForceSetDiffuseTexture(subset.MaterialIdx, std::move(texture));
					}
				}
			}
		};
	setFaceTexture(m_Mesh, m_MeshRenderer, "assets/model/range_target/face_blue.png");
	setFaceTexture(m_HitMesh, m_HitMeshRenderer, "assets/model/range_target/face_red.png");

	// ロード完了
	loaded = true;

	// 起動時のロード画面のバーを進める（ロード画面を出していない時は、何もしない）
	LoadingScreen::Advance(LoadingScreen::WEIGHT_TARGET_MODEL);
}

void TargetBoard::Initialize()
{
	LoadModel();

	// 弾が当たる的を探せるよう、一覧に登録する
	s_targets.push_back(this);
}

void TargetBoard::Update(uint64_t delta)
{
	// 的自体は静止しているので、被弾後の色が青に戻るまでの時間だけを進める
	float deltaSeconds = static_cast<float>(delta) / 1000000.0f;
	if (m_hitFlashTimer > 0.0f)
	{
		m_hitFlashTimer -= deltaSeconds;
		if (m_hitFlashTimer < 0.0f)
		{
			m_hitFlashTimer = 0.0f;
		}
	}
}

void TargetBoard::Draw(uint64_t delta)
{
	(void)delta;

	if (!m_enabled)
	{
		return;
	}

	// 描画用のワールド行列をRendererに設定する（当たり判定と同じ行列を使う）
	Matrix4x4 worldmtx = GetModelMatrix();
	Renderer::SetWorldMatrix(&worldmtx);

	// 照明の影響を受けないシェーダーで描く（面が光って見えるように。金属の部分の陰影は、モデルの頂点の色に入れてある）
	// （シェーダーは1度だけ作成し、ShaderManagerに登録して使いまわす）
	if (ShaderManager::Get<CShader>("ShaderTargetBoard") == nullptr)
	{
		std::unique_ptr<CShader> shader = std::make_unique<CShader>();
		shader->Create(
			"shader/unlitTextureVS.hlsl",
			"shader/unlitTexturePS.hlsl"
		);
		ShaderManager::Register<CShader>("ShaderTargetBoard", std::move(shader));
	}
	ShaderManager::Get<CShader>("ShaderTargetBoard")->SetGPU();

	// 実描画：被弾直後は赤い面、それ以外は青い面（チャレンジ中は、無効なら赤、有効なら青）
	const bool isRed = m_controlled ? !m_active : (m_hitFlashTimer > 0.0f);
	if (isRed)
	{
		m_HitMeshRenderer.Draw();
	}
	else
	{
		m_MeshRenderer.Draw();
	}
}

void TargetBoard::Finalize()
{
	// 的の一覧から外す（モデルはstaticで、プログラム終了まで保持する）
	s_targets.erase(std::remove(s_targets.begin(), s_targets.end(), this), s_targets.end());
}

Matrix4x4 TargetBoard::GetModelMatrix() const
{
	// モデルは単位が m で、原点が足元なので、置かれた位置・向き(rot.y)を、そのまま使う
	SRT srt{};
	srt.pos = GetSRT().pos;
	srt.rot.y = GetSRT().rot.y;
	srt.scale = Vector3(1.0f, 1.0f, 1.0f);
	return srt.GetMatrix();
}

GM31::GE::Collision::BoundingBoxAABB TargetBoard::GetSolidAABB() const
{
	// 的全体を囲む箱（モデルの座標）の8つの角を、ワールド座標へ移し、それら全部を囲む、軸に平行な箱を作る
	// ※ 的が回転していても、囲む箱は、軸に平行のまま（少し大きめになる）
	const Matrix4x4 worldMtx = GetModelMatrix();
	const float xs[2] = { SOLID_BOX.min.x, SOLID_BOX.max.x };
	const float ys[2] = { SOLID_BOX.min.y, SOLID_BOX.max.y };
	const float zs[2] = { SOLID_BOX.min.z, SOLID_BOX.max.z };

	Vector3 minPos = Vector3::Transform(Vector3(xs[0], ys[0], zs[0]), worldMtx);
	Vector3 maxPos = minPos;
	for (int i = 0; i < 2; i++)
	{
		for (int j = 0; j < 2; j++)
		{
			for (int k = 0; k < 2; k++)
			{
				const Vector3 corner = Vector3::Transform(Vector3(xs[i], ys[j], zs[k]), worldMtx);
				minPos = Vector3::Min(minPos, corner);
				maxPos = Vector3::Max(maxPos, corner);
			}
		}
	}

	GM31::GE::Collision::BoundingBoxAABB box;
	box.min = minPos;
	box.max = maxPos;
	return box;
}

void TargetBoard::AppendSolidBoxes(std::vector<GM31::GE::Collision::BoundingBoxAABB>& out)
{
	for (const TargetBoard* target : s_targets)
	{
		if (target->m_enabled)
		{
			out.push_back(target->GetSolidAABB());
		}
	}
}

bool TargetBoard::Raycast(const Vector3& from, const Vector3& to, TargetBoardHit& outHit) const
{
	// 線分を、モデルの座標（回転・移動を打ち消した、的が軸にそろった状態）へ移す。
	// こうすると、判定の箱が「軸に平行な箱」になり、判定が単純な計算で済む
	const Matrix4x4 worldMtx = GetModelMatrix();
	const Matrix4x4 invMtx = worldMtx.Invert();
	const Vector3 p0 = Vector3::Transform(from, invMtx);
	const Vector3 p1 = Vector3::Transform(to, invMtx);
	const Vector3 d = p1 - p0;

	// 面の箱と、枠・脚の箱のうち、一番手前で当たるものを探す
	bool found = false;
	bool isFace = false;
	float bestT = 0.0f;
	Vector3 bestNormal(0.0f, 0.0f, -1.0f);

	float t = 0.0f;
	Vector3 normal;
	if (IntersectBox(p0, d, FACE_BOX, t, normal))
	{
		found = true;
		isFace = true;
		bestT = t;
		bestNormal = normal;
	}
	for (const TargetBox& box : STAND_BOXES)
	{
		if (IntersectBox(p0, d, box, t, normal) && (!found || t < bestT))
		{
			found = true;
			isFace = false;
			bestT = t;
			bestNormal = normal;
		}
	}
	if (!found)
	{
		return false;
	}

	// 当たった部分：面なら、面の中心からの四角の大きさ（左右と上下の、大きいほう）で、3段階に分ける
	const Vector3 localHit = p0 + d * bestT;
	TargetZone zone = TargetZone::Stand;
	if (isFace)
	{
		const float distance = std::max(fabsf(localHit.x), fabsf(localHit.y - FACE_CENTER_HEIGHT));
		if (distance <= CENTER_HALF)
		{
			zone = TargetZone::Center;
		}
		else if (distance <= MIDDLE_HALF)
		{
			zone = TargetZone::Middle;
		}
		else
		{
			zone = TargetZone::Edge;
		}
	}

	// 結果をワールド座標に戻して返す
	Vector3 worldNormal = Vector3::TransformNormal(bestNormal, worldMtx);
	worldNormal.Normalize();

	outHit.position = Vector3::Transform(localHit, worldMtx);
	outHit.normal = worldNormal;
	outHit.zone = zone;
	outHit.t = bestT;
	return true;
}

std::vector<TargetBoard*> TargetBoard::TakeTargets()
{
	std::vector<TargetBoard*> taken = std::move(s_targets);
	s_targets.clear();
	return taken;
}

void TargetBoard::PutTargets(std::vector<TargetBoard*> targets)
{
	s_targets = std::move(targets);
}

bool TargetBoard::RaycastAll(const Vector3& from, const Vector3& to, TargetBoardHit& outHit, TargetBoard** outTarget)
{
	bool found = false;
	for (TargetBoard* target : s_targets)
	{
		TargetBoardHit hit;
		if (target->m_enabled && target->Raycast(from, to, hit) && (!found || hit.t < outHit.t))
		{
			outHit = hit;
			*outTarget = target;
			found = true;
		}
	}
	return found;
}

void TargetBoard::TakeDamage(int amount, bool isHeadshot)
{
	if (m_controlled)
	{
		// チャレンジ中：有効な的は、その場で赤（無効）になる。時間がたっても、戻らない
		if (!m_active)
		{
			return;
		}
		m_active = false;
		m_justHit = true;
	}
	else
	{
		// 面の色を赤にする（Updateで時間を進めて、青に戻る）
		m_hitFlashTimer = HIT_FLASH_DURATION;
	}

	// ダメージ数字（その的への累計）を、的の上に出す。チャレンジ中の赤い的は、上で抜けているので、点になる時だけ出る
	if (m_showDamageNumber)
	{
		EnemyHealthBar::NotifyTargetHit(this, GetSRT().pos + Vector3(0.0f, TOTAL_HEIGHT, 0.0f), amount, isHeadshot);
	}

	// 被弾を記録する
	m_hitCount++;
	if (isHeadshot)
	{
		m_headshotCount++;
	}
}
