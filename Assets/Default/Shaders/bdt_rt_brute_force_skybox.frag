#version 460 core

in vec3 vDirection;
layout(location = 0) out vec4 FragColor;
layout(binding = 0) uniform sampler2D uEnvironment;
layout(binding = 1) uniform usampler2D uPrimaryHit;

layout(std140, binding = 3) uniform ScreenSpaceData
{
    mat4 invProjection;
    mat4 invViewRotation;
    float intensity;
};

void main()
{
    if (texelFetch(uPrimaryHit, ivec2(gl_FragCoord.xy), 0).r != 0u) discard;

    const float PI = 3.141592653589793;
    vec3 direction = normalize(vDirection);
    float longitude = dot(direction.xz, direction.xz) > 1e-12 ? atan(direction.z, direction.x) : 0.0;
    vec2 uv = vec2(longitude / (2.0 * PI) + 0.5, asin(clamp(direction.y, -1.0, 1.0)) / PI + 0.5);
    vec3 hdr = max(textureLod(uEnvironment, uv, 0.0).rgb * intensity, vec3(0.0));
    FragColor = vec4(hdr, 1.0);
}
