#pragma once

#include	<vector>
#include	"CommonTypes.h"

// ステージ当たり判定の命中結果
struct StageHit
{
	Vector3 position;		// 当たった位置（ワールド座標）
	Vector3 normal;			// 当たった面の法線（必ず線分の始点側＝撃った側を向く）
	float   t = 0.0f;		// 線分上の位置（0=始点、1=終点）
	bool    isSky = false;	// 当たったのが、空（SetSkyDome の球）なら true。弾痕などの着弾エフェクトは、出さない
};

/**
 * @class StageCollider
 * @brief ステージ（床・壁・天井など）の当たり判定用の三角形を預かり、線分との当たりを調べる
 * @details
 *   シーンが初期化時に三角形を登録し、終了時にClear()する。
 *   弾や着弾エフェクトは、床や壁の種類・数を知らなくても、Raycast()で
 *   「この線分はステージのどこに当たるか」を聞くだけで済む。
 *   ※ 同時に1つのシーンしか動かない前提のstatic。三角形を登録していないシーンでは
 *     Raycast()は常にfalseを返すので、そのシーンの挙動は変わらない。
 *   ※ 今は全三角形を総当たりで調べる。三角形が多いステージ向けの空間分割による高速化は未対応。
 */
class StageCollider
{
public:
	// 登録した三角形を全部消す（シーン終了時に呼ぶ）
	static void Clear();

	// 三角形を1枚登録する（将来、ステージモデルの三角形を登録する時もこれを使う）
	static void AddTriangle(const Vector3& v0, const Vector3& v1, const Vector3& v2);

	// 直方体を、6面×2枚＝12枚の三角形にして登録する
	//   center : 直方体の中心
	//   size   : X・Y・Z方向の長さ
	//   group  : まとまりの番号（0〜31）。SetGroupEnabled で、まとめて、判定を切れる。0 は、普段のもの
	//   戻り値：この箱の番号（MoveBox で、位置を変える時に使う。Clear するまで有効）
	static int AddBox(const Vector3& center, const Vector3& size, int group = 0);

	// AddBox で足した箱の、位置と大きさを変える（グループは、そのまま）
	static void MoveBox(int box, const Vector3& center, const Vector3& size);

	// group の三角形の判定を、入れる・切る（見た目を隠す時に使う）。Clear() で、全部入った状態に戻る
	static void SetGroupEnabled(int group, bool enabled);

	// 空の当たり判定（球）を設定する。内側から飛ばした線分が、この球の面に出た所で、当たりになる。
	//   何にも当たらずに遠くへ飛んだ弾（空に撃った時など）を、「空に当たった」として消すために使う
	//   radius に 0 以下を渡すと、空の判定は無し（Clear() でも、無しに戻る）
	static void SetSkyDome(const Vector3& center, float radius);

	// 線分（start→end）が当たる、始点に一番近い位置を調べる
	//   outHit : 当たった時だけ、位置・法線・線分上の位置が入る
	// 戻り値：どれかの三角形に当たったらtrue
	static bool Raycast(const Vector3& start, const Vector3& end, StageHit& outHit);

	// ---- シーンごとに預ける ----
	// 2つのシーンを同時に作っておく時（起動時に、訓練場を先に作っておく）に、シーンごとの登録を、入れ替えるための仕組み。
	// Take：今の登録（三角形・空の球・切ってあるグループ）を全部取り出し、Clear した状態にする
	// Put ：Take で取り出した登録を、そのまま戻す（今の登録は、置き換わる。箱の番号も、取り出した時のまま）
	struct Triangle
	{
		Vector3 v0;
		Vector3 v1;
		Vector3 v2;
		int group = 0;
	};
	struct Snapshot
	{
		std::vector<Triangle> triangles;
		Vector3 skyCenter{ 0.0f, 0.0f, 0.0f };
		float skyRadius = 0.0f;
		unsigned int disabledGroups = 0;
	};
	static Snapshot Take();
	static void Put(Snapshot&& snapshot);

private:
	static std::vector<Triangle> s_Triangles;
	static Vector3 s_SkyCenter;
	static float   s_SkyRadius;	// 0 以下なら、空の判定は無し
	static unsigned int s_DisabledGroups;	// 判定を切っているグループ（グループ番号のビットが 1）
};
