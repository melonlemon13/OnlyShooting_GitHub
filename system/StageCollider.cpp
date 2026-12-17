#include	"StageCollider.h"
#include	"collision.h"

std::vector<StageCollider::Triangle> StageCollider::s_Triangles;
Vector3 StageCollider::s_SkyCenter(0.0f, 0.0f, 0.0f);
float StageCollider::s_SkyRadius = 0.0f;
unsigned int StageCollider::s_DisabledGroups = 0;

void StageCollider::Clear()
{
	s_Triangles.clear();
	s_SkyRadius = 0.0f;
	s_DisabledGroups = 0;
}

StageCollider::Snapshot StageCollider::Take()
{
	Snapshot snapshot;
	snapshot.triangles = std::move(s_Triangles);
	snapshot.skyCenter = s_SkyCenter;
	snapshot.skyRadius = s_SkyRadius;
	snapshot.disabledGroups = s_DisabledGroups;
	Clear();	// 取り出したあとは、空にする（move 済みの vector を、確実に空へ戻す）
	return snapshot;
}

void StageCollider::Put(Snapshot&& snapshot)
{
	s_Triangles = std::move(snapshot.triangles);
	s_SkyCenter = snapshot.skyCenter;
	s_SkyRadius = snapshot.skyRadius;
	s_DisabledGroups = snapshot.disabledGroups;
}

void StageCollider::SetGroupEnabled(int group, bool enabled)
{
	const unsigned int bit = 1u << group;
	s_DisabledGroups = enabled ? (s_DisabledGroups & ~bit) : (s_DisabledGroups | bit);
}

void StageCollider::SetSkyDome(const Vector3& center, float radius)
{
	s_SkyCenter = center;
	s_SkyRadius = radius;
}

void StageCollider::AddTriangle(const Vector3& v0, const Vector3& v1, const Vector3& v2)
{
	s_Triangles.push_back({ v0, v1, v2 });
}

namespace
{
	// 直方体の12枚の三角形の頂点（1枚が3点）を、out に作る
	void MakeBoxVertices(const Vector3& center, const Vector3& size, Vector3 out[12][3])
	{
		const Vector3 half = size * 0.5f;
		const Vector3 mn = center - half;
		const Vector3 mx = center + half;

		// 直方体の8つの角。0〜3が手前(zが小さい側)、4〜7が奥(zが大きい側)
		const Vector3 c[8] =
		{
			Vector3(mn.x, mn.y, mn.z),	// 0
			Vector3(mx.x, mn.y, mn.z),	// 1
			Vector3(mx.x, mx.y, mn.z),	// 2
			Vector3(mn.x, mx.y, mn.z),	// 3
			Vector3(mn.x, mn.y, mx.z),	// 4
			Vector3(mx.x, mn.y, mx.z),	// 5
			Vector3(mx.x, mx.y, mx.z),	// 6
			Vector3(mn.x, mx.y, mx.z),	// 7
		};

		// 6面それぞれを四角形(4つの角)で表し、2枚の三角形に分けて登録する。
		// ※ 頂点の並び順（表裏）は、RaycastSegmentTriangle側で法線を撃った側へ揃えるので気にしなくてよい
		const int faces[6][4] =
		{
			{ 0, 1, 2, 3 },	// 手前 (-Z)
			{ 4, 5, 6, 7 },	// 奥   (+Z)
			{ 0, 3, 7, 4 },	// 左   (-X)
			{ 1, 2, 6, 5 },	// 右   (+X)
			{ 0, 1, 5, 4 },	// 下   (-Y)
			{ 3, 2, 6, 7 },	// 上   (+Y)
		};

		int n = 0;
		for (const auto& f : faces)
		{
			out[n][0] = c[f[0]]; out[n][1] = c[f[1]]; out[n][2] = c[f[2]]; ++n;
			out[n][0] = c[f[0]]; out[n][1] = c[f[2]]; out[n][2] = c[f[3]]; ++n;
		}
	}
}

int StageCollider::AddBox(const Vector3& center, const Vector3& size, int group)
{
	Vector3 vertices[12][3];
	MakeBoxVertices(center, size, vertices);

	const int box = static_cast<int>(s_Triangles.size());	// 先頭の三角形の番号を、箱の番号にする
	for (int i = 0; i < 12; ++i)
	{
		Triangle tri{ vertices[i][0], vertices[i][1], vertices[i][2] };
		tri.group = group;
		s_Triangles.push_back(tri);
	}
	return box;
}

void StageCollider::MoveBox(int box, const Vector3& center, const Vector3& size)
{
	if (box < 0 || static_cast<size_t>(box) + 12 > s_Triangles.size())
	{
		return;
	}
	Vector3 vertices[12][3];
	MakeBoxVertices(center, size, vertices);
	for (int i = 0; i < 12; ++i)
	{
		Triangle& tri = s_Triangles[box + i];	// グループは、そのまま
		tri.v0 = vertices[i][0];
		tri.v1 = vertices[i][1];
		tri.v2 = vertices[i][2];
	}
}

bool StageCollider::Raycast(const Vector3& start, const Vector3& end, StageHit& outHit)
{
	const GM31::GE::Collision::Segment seg{ start, end };

	bool hit = false;
	float bestT = 0.0f;
	Vector3 bestNormal(0.0f, 0.0f, 0.0f);

	// 登録されている全三角形を調べ、始点に一番近く当たったもの（tが最小）を残す
	for (const Triangle& tri : s_Triangles)
	{
		if (s_DisabledGroups & (1u << tri.group))
		{
			continue;	// 隠している物は、当たらない
		}

		float t = 0.0f;
		Vector3 normal(0.0f, 0.0f, 0.0f);
		if (!GM31::GE::Collision::RaycastSegmentTriangle(seg, tri.v0, tri.v1, tri.v2, t, normal))
		{
			continue;
		}

		if (!hit || t < bestT)
		{
			hit = true;
			bestT = t;
			bestNormal = normal;
		}
	}

	// 空（球）の判定：始点が球の内側にあり、線分が球の面を出る時だけ、当たりにする。
	//   床・壁などの三角形が、空より手前（tが小さい）なら、そちらを優先する
	bool hitSky = false;
	if (s_SkyRadius > 0.0f)
	{
		const Vector3 d = end - start;
		const Vector3 m = start - s_SkyCenter;
		const float a = d.Dot(d);
		const float c = m.Dot(m) - s_SkyRadius * s_SkyRadius;	// 負なら、始点は球の内側
		if (a > 0.0f && c < 0.0f)
		{
			// |m + d*t|^2 = r^2 の解のうち、大きい方（内側から出る側）。c<0 なので、解は、必ず1つが正
			const float b = m.Dot(d);
			const float disc = b * b - a * c;	// c<0 なので、disc>0
			const float t = (-b + sqrtf(disc)) / a;
			if (t >= 0.0f && t <= 1.0f && (!hit || t < bestT))
			{
				hit = true;
				hitSky = true;
				bestT = t;
				const Vector3 p = start + d * t;
				bestNormal = (s_SkyCenter - p) * (1.0f / s_SkyRadius);	// 球の内側（撃った側）を向く
			}
		}
	}

	if (!hit)
	{
		return false;
	}

	outHit.t = bestT;
	outHit.normal = bestNormal;
	outHit.position = start + (end - start) * bestT;
	outHit.isSky = hitSky;
	return true;
}
