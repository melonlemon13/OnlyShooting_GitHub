#pragma once

#include	"../system/CommonTypes.h"

/**
 * @struct BulletTrack
 * @brief 実弾（Bullet）と、光の筋（BulletTracer）が、共有する、弾の位置の情報
 * @details
 *   光の筋が、実弾の位置を追って描かれるようにするためのもの。shared_ptr で、両方が持つ
 *   （どちらが先に破棄されても、安全に読める。ポインタで直接つなぐと、先に消えた方を指して、危ない）。
 *   ・Bullet が、毎フレーム、headPos（弾の今の位置）を書く。壁・的・Bot に当たった時は、当たった位置を書く
 *   ・Bullet が、消える時（当たった・空に当たった・寿命）に、ended を true にする
 *   ・BulletTracer は、これを読むだけ。ended になったら、尾が先端に追いついて、筋が消える
 */
struct BulletTrack
{
	Vector3 headPos{ 0.0f, 0.0f, 0.0f };	// 実弾の、今の位置（当たった時は、当たった位置）
	bool ended = false;						// 実弾が、消えたか
};
