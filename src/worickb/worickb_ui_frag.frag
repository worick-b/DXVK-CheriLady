#version 450

struct UIInstance {
    vec2 pos; vec2 size; vec2 uvMin; vec2 uvMax;
    uint colTop; uint colBot; uint colBorder; float radius;
    uint mode; float borderW; float isSrgb; float pad1;
};

layout(std430, set = 0, binding = 0) readonly buffer InstanceBuffer { UIInstance instances[]; };
layout(set = 0, binding = 1) uniform sampler2D fontAtlas;

layout(location = 0) in vec2 inLocalPos;
layout(location = 1) in vec2 inUV;
layout(location = 2) flat in uint inIndex;

layout(location = 0) out vec4 outColor;

vec3 srgbToLinear(vec3 c) {
    vec3 cutoff = step(vec3(0.04045), c);
    vec3 higher = pow((c + vec3(0.055)) / vec3(1.055), vec3(2.4));
    vec3 lower  = c / vec3(12.92);
    return mix(lower, higher, cutoff);
}

vec4 unpackColor(uint packed, bool convertSrgb) {
    vec4 col = unpackUnorm4x8(packed);
    if (convertSrgb) {
        col.rgb = srgbToLinear(col.rgb);
    }
    return col;
}

float sdRoundedBox(vec2 p, vec2 b, float r) {
    vec2 q = abs(p) - b + r;
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

void main() {
    UIInstance inst = instances[inIndex];
    bool isSrgb = inst.isSrgb > 0.5;

    vec4 topCol = unpackColor(inst.colTop, isSrgb);
    if (inst.mode == 1u) {
        outColor = vec4(topCol.rgb, topCol.a * texture(fontAtlas, inUV).r);
        return;
    }

    vec4 botCol = unpackColor(inst.colBot, isSrgb);
    vec4 bdrCol = unpackColor(inst.colBorder, isSrgb);

    float gradT = clamp(inLocalPos.y / max(inst.size.y, 1.0), 0.0, 1.0);
    vec4 fillCol = mix(topCol, botCol, gradT);

    vec2 halfSize = inst.size * 0.5;
    float dist = sdRoundedBox(inLocalPos - halfSize, halfSize, min(inst.radius, min(halfSize.x, halfSize.y)));
    float alpha = 1.0 - smoothstep(-0.75, 0.75, dist);

    vec4 col = vec4(fillCol.rgb, fillCol.a * alpha);
    if (bdrCol.a > 0.001 && inst.borderW > 0.0) {
        float bMask = alpha * smoothstep(-inst.borderW - 0.75, -inst.borderW + 0.75, dist);
        col = mix(col, bdrCol, bMask * bdrCol.a);
    }

    outColor = col;
}
