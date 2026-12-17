#pragma once

#include <vector>

#include "../system/CMesh.h"
#include "../system/CMeshRenderer.h"
#include "../system/CMaterial.h"
#include "../system/CShader.h"
#include "../system/CTexture.h"
#include "../system/CommonTypes.h"

/**
 * @class RangeFacility
 * @brief 訓練施設の見た目の部品：床の舗装・オレンジの縁と線・壁の帯と継ぎ目・距離の数字・台の縁
 * @details
 *   雰囲気：「荒野の中の、整った訓練施設」（Outlands 風。11/23 に決めた）。
 *   ArenaStage（広場の床・壁・台・空）の上に重ねて使う。壁の画像は、ArenaStage::SetWallTexture で、コンクリートに替える。
 *   11/23：最初は、砂の床の上に、舗装面だけを敷いたが、「砂のところと施設のところが混ざっていて変」「壁が砂のまま」と言われ、
 *   床も壁も、全部、施設にした（砂・崖は、見えない。空だけが、荒野の名残）。
 *   ・床：広場の全面を、コンクリートで舗装。縁（壁ぎわ）に、オレンジの太い線
 *   ・壁（4方向）：下に暗い帯、高さ4mにオレンジの帯、上端にオレンジの線、4mおきに縦の継ぎ目
 *   ・射撃レーン（withLanes が true の時）：オレンジの射線と、白い距離の線・数字（10m・20m・30m）
 *   ・台の縁：台（ArenaStage::AddPlatform）の側面の上のほうに、オレンジの帯
 *   ・天井（withCeiling が true の時）：天井に、光る帯（蛍光灯）を格子状に並べる。天井そのものは、ArenaStage が張る
 *   ・見た目だけ。当たり判定は、ArenaStage（床・壁・台）のもの
 *   ・光の計算はしない（テクスチャ × 頂点の色）。画像は assets/stage/range_*.png（自作。素材元.txt に記載）
 */
class RangeFacility
{
public:
	RangeFacility();
	~RangeFacility() = default;

	// 部品を作る。広場の大きさと同じ値を渡す
	//   halfWidth・halfDepth：広場の、X・Z方向の半分の長さ
	//   wallHeight：壁の高さ（ArenaStage に渡した値）
	//   withLanes：true なら、射線と距離の線・数字も描く（訓練場）。タイトルの背景は false
	//   shootingLineZ：射線の位置（Z）。距離の線は、ここから 10m・20m・30m の所
	//   withCeiling：true なら、天井に、光る帯（蛍光灯）を並べる（ArenaStage::SetEnclosed で、天井を付けた時）
	void Initialize(float halfWidth, float halfDepth, float wallHeight, bool withLanes, float shootingLineZ = -11.5f, bool withCeiling = false);

	// 台の側面の上のほうに、オレンジの帯を足す（Initialize の後に呼ぶ）
	//   group：まとまりの番号（ArenaStage::AddPlatform に渡した値と、そろえる）
	//   戻り値：この縁の番号（SetPlatformTrimPosition で、位置を変える時に使う）
	int AddPlatformTrim(float centerX, float centerZ, float width, float depth, float height, int group = 0);

	// 台の縁の位置（水平）を変える（ArenaStage::SetPlatformPosition と、同じ位置にそろえる）
	void SetPlatformTrimPosition(int trim, float centerX, float centerZ);

	// group の台の縁を、出す・隠す
	void SetGroupVisible(int group, bool visible);

	// 射線と、距離の線・数字を、出す・隠す（Initialize の withLanes が true の時だけ意味がある）
	void SetLanesVisible(bool visible);

	// 描く（ArenaStage::Draw の後に呼ぶ）
	void Draw();

private:
	class FacilityMesh : public CMesh
	{
	public:
		void Clear();

		// 平らな長方形を足す。tile>0 なら、世界の座標で、繰り返して貼る。tile<=0 なら、画像の一部（uv0〜uv1）を、そのまま貼る
		void AddRect(const Vector3& origin, const Vector3& axisU, float lenU, const Vector3& axisV, float lenV,
			float tile, const Vector3& color, const Vector2& uv0 = Vector2(0.0f, 0.0f), const Vector2& uv1 = Vector2(1.0f, 1.0f));
	};

	void BuildMeshes();

	// 壁1面ぶんの、帯と継ぎ目を足す（origin：壁の面の左端の下。axisU：壁に沿った向き。length：壁の長さ）
	void AddWallDecor(const Vector3& origin, const Vector3& axisU, float length);

	float m_halfWidth = 48.0f;
	float m_halfDepth = 24.0f;
	float m_wallHeight = 12.0f;
	bool m_withLanes = false;
	bool m_withCeiling = false;
	float m_shootingLineZ = -11.5f;
	bool m_needsBuild = true;
	bool m_texturesLoaded = false;

	struct Trim
	{
		float cx, cz, w, d, h;
		int group = 0;
		bool visible = true;
	};
	std::vector<Trim> m_trims;
	bool m_lanesVisible = true;

	FacilityMesh m_pavementMesh;	// 床の舗装（コンクリートの画像）
	FacilityMesh m_flatMesh;		// オレンジ・白の線、壁の帯・継ぎ目、台の縁（画像なし）
	FacilityMesh m_numberMesh;		// 距離の数字（数字の画像。加算合成）
	CMeshRenderer m_pavementRenderer;
	CMeshRenderer m_flatRenderer;
	CMeshRenderer m_numberRenderer;

	CTexture m_pavementTexture;
	CTexture m_numberTexture;

	CMaterial m_texturedMaterial;
	CMaterial m_flatMaterial;
	CShader m_shader;
};
