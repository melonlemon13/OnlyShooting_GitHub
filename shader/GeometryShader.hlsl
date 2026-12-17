#include "common.hlsl"

[maxvertexcount(6)]
void main(line PS_IN input[2], inout TriangleStream<PS_IN> OutputStream)
{
    PS_IN output;
    float thickness = LineWidth; // 線の太さ、適宜調整

    // 線の方向を計算
    // ※ 線が視線方向を向いている時、画面上では始点・終点がほぼ同じ1点に潰れて見えるため、
    //   差がほぼ(0,0)になり正規化がゼロ除算でNaNになってしまう（線が完全に消える原因だった）。
    //   その場合だけ、適当な向き（画面のX軸方向）にフォールバックする
    float2 diff = input[1].Position.xy - input[0].Position.xy;
    float2 dir = (length(diff) > 1e-5) ? normalize(diff) : float2(1.0, 0.0);

    // 正規化された方向に直交するベクトルを計算（線の幅のため）
    float2 normal = float2(-dir.y, dir.x) * thickness;

    // 四角形の頂点を計算（2つの三角形を形成）
    // ※ オフセットは各頂点自身のwを掛けてから足す。こうしないと、透視除算(xy/w)の後に
    //   wが小さい頂点（カメラに近い側）ほど太く、wが大きい頂点（遠い側）ほど細く見える
    //   歪み（台形になる）が起きる。特に線の両端で奥行きの差が大きい時に目立つ
    float4 pos1 = input[0].Position + float4(normal * input[0].Position.w, 0.0, 0.0);
    float4 pos2 = input[0].Position - float4(normal * input[0].Position.w, 0.0, 0.0);
    float4 pos3 = input[1].Position + float4(normal * input[1].Position.w, 0.0, 0.0);
    float4 pos4 = input[1].Position - float4(normal * input[1].Position.w, 0.0, 0.0);

    // 最初の三角形
    output.Position = pos1;
    output.Diffuse = input[0].Diffuse;
    output.TexCoord.xy = 0.0f;
    OutputStream.Append(output);

    output.Position = pos2;
    output.Diffuse = input[0].Diffuse;
    output.TexCoord.xy = 0.0f;
    OutputStream.Append(output);

    output.Position = pos3;
    output.Diffuse = input[0].Diffuse;
    output.TexCoord.xy = 0.0f;
    OutputStream.Append(output);

    // 2番目の三角形
    output.Position = pos2;
    output.Diffuse = input[1].Diffuse;
    output.TexCoord.xy = 0.0f;
    OutputStream.Append(output);

    output.Position = pos4;
    output.Diffuse = input[1].Diffuse;
    output.TexCoord.xy = 0.0f;
    OutputStream.Append(output);

    output.Position = pos3;
    output.Diffuse = input[1].Diffuse;
    output.TexCoord.xy = 0.0f;
    OutputStream.Append(output);

    OutputStream.RestartStrip();
}
