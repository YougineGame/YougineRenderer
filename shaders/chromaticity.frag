#version 450

// binding 0 は宣言のみ (Pipeline レイアウト整合性のため); シェーダー内では使用しない
layout(set = 0, binding = 0) uniform sampler2D texSampler;

layout(location = 0) in vec2 fragTexCoord;
layout(location = 0) out vec4 outColor;

// CIE 1931 標準観察者 xy 色度座標 (380nm ~ 700nm, 10nm ステップ, 33点)
const int LOCUS_N = 33;
const vec2 LOCUS[33] = vec2[](
    vec2(0.17412, 0.00496),  // 380nm
    vec2(0.17378, 0.00491),  // 390nm
    vec2(0.17334, 0.00480),  // 400nm
    vec2(0.17258, 0.00480),  // 410nm
    vec2(0.17140, 0.00510),  // 420nm
    vec2(0.16888, 0.00690),  // 430nm
    vec2(0.16441, 0.01086),  // 440nm
    vec2(0.15665, 0.01770),  // 450nm
    vec2(0.14396, 0.02970),  // 460nm
    vec2(0.12415, 0.05781),  // 470nm
    vec2(0.09130, 0.13272),  // 480nm
    vec2(0.04539, 0.29497),  // 490nm
    vec2(0.00817, 0.53843),  // 500nm
    vec2(0.01387, 0.75016),  // 510nm
    vec2(0.07430, 0.83380),  // 520nm
    vec2(0.15472, 0.80587),  // 530nm
    vec2(0.22965, 0.75435),  // 540nm
    vec2(0.30158, 0.69236),  // 550nm
    vec2(0.37309, 0.62448),  // 560nm
    vec2(0.44405, 0.55471),  // 570nm
    vec2(0.51249, 0.48659),  // 580nm
    vec2(0.57519, 0.42428),  // 590nm
    vec2(0.62706, 0.37245),  // 600nm
    vec2(0.66578, 0.33401),  // 610nm
    vec2(0.69147, 0.30833),  // 620nm
    vec2(0.70793, 0.29205),  // 630nm
    vec2(0.71895, 0.28103),  // 640nm
    vec2(0.72600, 0.27401),  // 650nm
    vec2(0.73005, 0.27003),  // 660nm
    vec2(0.73199, 0.26801),  // 670nm
    vec2(0.73341, 0.26659),  // 680nm
    vec2(0.73437, 0.26563),  // 690nm
    vec2(0.73465, 0.26535)   // 700nm
);

// Ray-casting 法による点-in-多角形テスト
// LOCUS の 33 点でスペクトル軌跡を構成し、
// 700nm→380nm の辺（紫線）は末尾→先頭の暗黙エッジで形成される
bool pointInLocus(vec2 p) {
    bool inside = false;
    int j = LOCUS_N - 1;
    for (int i = 0; i < LOCUS_N; i++) {
        vec2 vi = LOCUS[i];
        vec2 vj = LOCUS[j];
        if ((vi.y > p.y) != (vj.y > p.y)) {
            if (p.x < (vj.x - vi.x) * (p.y - vi.y) / (vj.y - vi.y) + vi.x) {
                inside = !inside;
            }
        }
        j = i;
    }
    return inside;
}

// xy 色度座標から linear sRGB 色を計算する (最大成分で正規化)
// xy → XYZ (Y=1) → sRGB (D65 白色点)
vec3 xyToSRGB(vec2 xy) {
    if (xy.y < 1e-5) return vec3(0.0);
    float z = 1.0 - xy.x - xy.y;
    vec3 XYZ = vec3(xy.x / xy.y, 1.0, z / xy.y);

    // XYZ → linear sRGB 変換行列 (D65) — 列優先 (GLSL の mat3 はカラム主体)
    mat3 M = mat3(
         3.2406, -0.9689,  0.0557,   // 列0: X の各チャンネル係数
        -1.5372,  1.8758, -0.2040,   // 列1: Y の各チャンネル係数
        -0.4986,  0.0415,  1.0570    // 列2: Z の各チャンネル係数
    );
    vec3 rgb = M * XYZ;

    // 負値クランプ → 最大成分で正規化 (gamut 外色も正しい色相で表示)
    rgb = max(rgb, vec3(0.0));
    float maxComp = max(max(rgb.r, rgb.g), rgb.b);
    if (maxComp > 0.0) rgb /= maxComp;
    return rgb;
}

// 点 p から線分 (a, b) までの距離
float distToSegment(vec2 p, vec2 a, vec2 b) {
    vec2 ab = b - a;
    vec2 ap = p - a;
    float t = clamp(dot(ap, ab) / dot(ab, ab), 0.0, 1.0);
    return length(ap - t * ab);
}

// 点 p から三角形の 3 辺への最小距離
float distToTriangle(vec2 p, vec2 a, vec2 b, vec2 c) {
    return min(min(distToSegment(p, a, b),
                   distToSegment(p, b, c)),
                   distToSegment(p, c, a));
}

void main() {
    // UV → xy 色度座標 (x: 0~0.8, y: 0~0.9 / y 軸反転)
    vec2 xy = vec2(fragTexCoord.x * 0.8, (1.0 - fragTexCoord.y) * 0.9);

    // 色域プライマリ座標
    vec2 bt2020R = vec2(0.708, 0.292);
    vec2 bt2020G = vec2(0.170, 0.797);
    vec2 bt2020B = vec2(0.131, 0.046);

    vec2 bt709R  = vec2(0.640, 0.330);
    vec2 bt709G  = vec2(0.300, 0.600);
    vec2 bt709B  = vec2(0.150, 0.060);

    vec2 d65     = vec2(0.3127, 0.3290);

    // 基本色: 軌跡内部は XYZ→sRGB 色、外部は暗いグレー
    vec3 color;
    if (pointInLocus(xy)) {
        color = xyToSRGB(xy);
    } else {
        color = vec3(0.05);
    }

    // BT.2020 三角形 — 白線 (threshold 0.004)
    if (distToTriangle(xy, bt2020R, bt2020G, bt2020B) < 0.004) {
        color = vec3(1.0);
    }

    // BT.709 三角形 — 黄線 (threshold 0.004)
    if (distToTriangle(xy, bt709R, bt709G, bt709B) < 0.004) {
        color = vec3(1.0, 1.0, 0.0);
    }

    // D65 白色点 — 白円 (radius 0.008)
    if (length(xy - d65) < 0.008) {
        color = vec3(1.0);
    }

    outColor = vec4(color, 1.0);
}
