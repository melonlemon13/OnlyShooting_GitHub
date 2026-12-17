#pragma once

#include <memory>
#include <string>
#include <vector>

#include "../system/CPlaneMesh.h"
#include "../system/CMeshRenderer.h"
#include "../system/CMaterial.h"
#include "../system/CShader.h"
#include "../system/CTexture.h"
#include "../system/SkyDome.h"
#include "../system/collision.h"

/**
 * @class ArenaStage
 * @brief 砂漠風の、四角い広場（砂の床と、砂岩の崖の壁）。訓練場と、タイトルの背景で使う
 * @details
 *   見た目は、平面に写真のテクスチャ（Poly Haven, CC0）を敷き詰めて貼ったものと、空の写真を貼った大きな球（SkyDome）。
 *   当たり判定は、見た目とは別に、同じ数値の箱を StageCollider に登録する。
 *   ステージのモデルに差し替える時は、この中の Draw() を、モデルの描画に置き換える（判定の箱は、そのまま使える）。
 *   ・広さは、Initialize の引数で決める（原点を中心にした長方形。X方向・Z方向の、それぞれの半分の長さを渡す）。省略すると DEFAULT_HALF_SIZE の正方形
 *   ・台（AddPlatform）：砂岩の箱。弾は当たる。プレイヤーは、SetObstacles に GetObstacles() を渡せば、通り抜けない（上には、登れない）
 *   ・屋根は無い（空が見える）。弾が上へ飛んでも、何にも当たらない
 *   ・床は高さ0。プレイヤーが歩ける範囲は、±半分の長さ。Player::SetMovementBounds に、GetHalfWidth() と GetHalfDepth() を渡すこと
 *   ・テクスチャの読み込みに失敗した時は、色だけで描く（ゲームは続けられる）
 */
class ArenaStage
{
public:
	static constexpr float DEFAULT_HALF_SIZE = 18.0f;	// 広場の半分の長さの、省略時の値（36m四方）
	static constexpr float WALL_HEIGHT = 12.0f;		// 壁の高さ（11/20 に、6m から高くした。囲われた感じを、減らす：壁が、手前の板ではなく、遠くの崖に見える高さ。Playerのジャンプ最大到達点は約1.0m）
	static constexpr float THICKNESS = 0.2f;		// 床・壁の厚み（当たり判定の箱の厚み）

	// ステージの当たり判定（床と4方向の壁）を登録し、床・壁の描画の準備（テクスチャ読み込みなど）をして、空の色を設定する
	// halfWidth：広場のX方向の半分の長さ。halfDepth：Z方向の半分の長さ。床と壁の画像の繰り返し数は、この大きさから、計算して決める
	// ※ 前に別のシーンが登録した判定は、ここで消す。置いた台も、ここで消える。シーン終了時は、StageCollider::Clear() を呼ぶこと
	// wallHeight：壁の高さ。省略すると WALL_HEIGHT（タイトルの背景のステージは、これまでの低い壁のまま使うため、引数にした）
	void Initialize(float halfWidth = DEFAULT_HALF_SIZE, float halfDepth = DEFAULT_HALF_SIZE, float wallHeight = WALL_HEIGHT);

	// 壁と台の画像を、替える（省略すると、砂岩の崖の画像）。Initialize の後に呼ぶ。読み込みに失敗したら、元の画像のまま
	void SetWallTexture(const std::string& path);

	// 天井を付けて、広場を、完全に囲う（11/24）。壁と同じ画像の天井を、壁の上端の高さに張り、弾が当たる判定も足す。空は、描かない
	// Initialize の後に呼ぶ（Initialize が、判定の登録を、一度消すため）
	void SetEnclosed(bool enclosed);

	// 台（砂岩の箱）を置く。Initialize の後に呼ぶ
	// centerX, centerZ：台の中心の位置。width：X方向の幅、depth：Z方向の奥行き、height：高さ（床から、台の上面まで）
	// 弾の当たり判定（StageCollider）に登録し、プレイヤーを押し戻す箱（GetObstacles）にも、足す
	// group：まとまりの番号（SetGroupVisible で、まとめて隠せる）。0 は、いつも出ている台
	//   戻り値：この台の番号（SetPlatformPosition で、位置を変える時に使う）
	int AddPlatform(float centerX, float centerZ, float width, float depth, float height, int group = 0);

	// 台の位置（水平）を変える。見た目・弾の判定・GetObstacles の箱が、そろって動く
	// ※ 呼んだ後は、Player::SetObstacles に、GetObstacles() を、渡し直すこと
	void SetPlatformPosition(int platform, float centerX, float centerZ);

	// group の台を、出す・隠す。隠している間は、描かず、弾も当たらず、GetObstacles にも入らない
	// ※ 呼んだ後は、Player::SetObstacles に、GetObstacles() を、渡し直すこと
	void SetGroupVisible(int group, bool visible);

	// 広場の半分の長さ。Player の歩ける範囲を合わせるために使う
	float GetHalfWidth() const { return m_halfWidth; }
	float GetHalfDepth() const { return m_halfDepth; }

	// 置いた台の、判定の箱の一覧（Player::SetObstacles に渡す）
	const std::vector<GM31::GE::Collision::BoundingBoxAABB>& GetObstacles() const { return m_obstacles; }

	// 床と壁と台を描画する
	void Draw();

private:
	// テクスチャを何mごとに1回繰り返すか（大きくすると粒が粗く、小さくすると細かくなる）
	static constexpr float FLOOR_TILE_SIZE = 4.0f;
	static constexpr float WALL_TILE_SIZE = 6.0f;	// 壁と、台にも使う

	// 台1つぶんの、見た目の平面（上面と、側面の2種類）と、位置・大きさ
	struct Platform
	{
		Vector3 center;				// 箱の中心
		float width = 0.0f;			// X方向
		float depth = 0.0f;			// Z方向
		float height = 0.0f;		// 高さ
		int group = 0;				// まとまりの番号
		bool visible = true;		// 出ているか
		int colliderBox = -1;		// StageCollider での、箱の番号

		CPlaneMesh topMesh;			// 上面（XZ平面、上向き）
		CMeshRenderer topRenderer;
		CPlaneMesh sideXMesh;		// 南北の面（幅 × 高さ）
		CMeshRenderer sideXRenderer;
		CPlaneMesh sideZMesh;		// 東西の面（奥行き × 高さ）
		CMeshRenderer sideZRenderer;
	};

	float m_halfWidth = DEFAULT_HALF_SIZE;	// Initialize で決めた、広場のX方向の半分の長さ
	float m_halfDepth = DEFAULT_HALF_SIZE;	// 同じく、Z方向
	float m_wallHeight = WALL_HEIGHT;		// 同じく、壁の高さ

	CPlaneMesh m_floorMesh;			// 床（XZ平面、上向き）
	CMeshRenderer m_floorRenderer;
	bool m_enclosed = false;		// true なら、天井がある（空は、描かない）
	CPlaneMesh m_wallMeshNS;		// 北・南の壁（XY平面。X方向の幅の長さ）
	CMeshRenderer m_wallRendererNS;
	CPlaneMesh m_wallMeshEW;		// 東・西の壁（XY平面。Z方向の奥行きの長さ）
	CMeshRenderer m_wallRendererEW;

	std::vector<std::unique_ptr<Platform>> m_platforms;			// 置いた台
	std::vector<GM31::GE::Collision::BoundingBoxAABB> m_obstacles;	// 出ている台の判定の箱（プレイヤー用）

	void RebuildObstacles();	// m_obstacles を、出ている台から作り直す

	CMaterial m_material;			// 壁・台・床で共通（描く前に、明るさだけ差し替える）
	CShader m_shader;				// 光の計算なしで、テクスチャ × 頂点色 を出すシェーダー

	CTexture m_floorTexture;		// 砂
	CTexture m_wallTexture;			// 砂岩の崖（壁と台に使う）

	SkyDome m_sky;					// 空（写真）。床・壁より先に描く。天井が無い時に、初めて描く時に、読み込む
	bool m_skyLoaded = false;		// 空の画像を、読み込み済みか
};
