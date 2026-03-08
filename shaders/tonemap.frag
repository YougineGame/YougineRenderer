#version 450

layout(set = 0, binding = 0) uniform sampler2D hdrSampler;

layout(location = 0) in vec2 fragTexCoord;

layout(location = 0) out vec4 outColor;

// ST.2084 (PQ) OETF: リニア輝度 [nit] → PQ符号化値 [0,1]
// 1.0 = 10000 nit (HDR10最大輝度)
vec3 linearToPQ(vec3 L) {
    const float m1 = 0.1593017578125;
    const float m2 = 78.84375;
    const float c1 = 0.8359375;
    const float c2 = 18.8515625;
    const float c3 = 18.6875;
    vec3 Lm = pow(max(L / 10000.0, vec3(0.0)), vec3(m1));
    return pow((c1 + c2 * Lm) / (1.0 + c3 * Lm), vec3(m2));
}

void main() {
    vec3 linear = texture(hdrSampler, fragTexCoord).rgb;

    // テクスチャ値 1.0 = 100 nit (SDR白基準) としてPQエンコード
    const float referenceWhiteNits = 203.0;
    vec3 nits = linear * referenceWhiteNits;

    outColor = vec4(linearToPQ(nits), 1.0);
}
