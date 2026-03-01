#version 450

layout(set = 0, binding = 0) uniform sampler2D hdrSampler;

layout(location = 0) in vec2 fragTexCoord;

layout(location = 0) out vec4 outColor;

// ACES フィルミックトーンマッピング (Narkowicz 2015)
// HDR線形値 [0, inf) を LDR [0, 1] にマップする
vec3 aces(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 hdr = texture(hdrSampler, fragTexCoord).rgb;

    // 露出補正（1.0以上にするとHDRの効果が顕著になる）
    const float exposure = 1.0;
    hdr *= exposure;

    // ACES トーンマッピング
    vec3 ldr = aces(hdr);

    // スワップチェーンが VK_FORMAT_B8G8R8A8_SRGB の場合、
    // ハードウェアが線形→sRGB変換を自動で行うため手動ガンマ補正は不要
    outColor = vec4(ldr, 1.0);
}
