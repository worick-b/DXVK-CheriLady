#version 450

layout(binding = 0) uniform sampler2D uFontAtlas;

layout(location = 0) in vec2 vUV;
layout(location = 1) in vec4 vColor;
layout(location = 2) flat in uint vMode;

layout(location = 0) out vec4 outColor;

vec3 SrgbToLinear(vec3 c) {
    return pow(max(c, vec3(0.0)), vec3(2.2));
}

void main() {
    vec4 col = vColor;
    if (vMode == 1u) {
        float alpha = texture(uFontAtlas, vUV).r;
        col.a *= alpha;
    }
    if (col.a <= 0.001) discard;

    // Corrige a dupla aplicacao de gama no swapchain sRGB do Windows
    outColor = vec4(SrgbToLinear(col.rgb), col.a);
}
