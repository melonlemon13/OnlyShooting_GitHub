#pragma once

#include "CommonTypes.h"
#include "transform.h"
#include "../gameobject/Arms.h"
#include "CStaticMeshRenderer.h"

/**
 *   【このクラスの役割】
 *     腕（Arms）と、装備中武器の銃モデル（CStaticMeshRenderer）を
 *     「受け取って描画するだけ」の薄いクラス。
 *     メッシュやアニメーション状態は一切持たない（すべてArms/Weapon側が持つ）。
 *     状態を持たないため、インスタンス化せずすべて静的メソッドとして呼び出す。
 */
class ViewModel
{
public:
	// 腕モデルを、指定されたワールド行列の通りに描画する
	// ※実際の描画処理はArms::Draw()に委譲するだけ
	static void DrawArms(const Matrix4x4& worldMatrix, Arms& arms)
	{
		arms.Draw(worldMatrix);
	}

	// 銃モデルを、指定されたワールド行列の通りに描画する
	// ※ 銃モデル自体は持っていないので、呼び出し側（Player）が
	//   装備中のWeaponから借りてきたレンダラーを渡してもらう
	static void DrawGun(const Matrix4x4& worldMatrix, CStaticMeshRenderer& gunRenderer);
};