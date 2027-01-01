#version 450
layout(set=0,binding=0) uniform texture2D flatImages[16];
layout(set=0,binding=1) uniform texture3D volumes[16];
layout(set=0,binding=2) uniform textureCube cubes[16];
layout(set=0,binding=3) uniform sampler filters[16];
layout(set=1,binding=1) uniform PS { vec4 multiplier; };
layout(set=1,binding=2) uniform Shared { uvec4 units; };
layout(location=0) out vec4 result;
void main() {
    vec4 a = texture(sampler2D(flatImages[units.x],filters[units.w]),vec2(0.5));
    vec4 b = texture(sampler3D(volumes[units.y],filters[units.w]),vec3(0.5));
    vec4 c = texture(samplerCube(cubes[units.z],filters[units.w]),vec3(0,0,1));
    result = vec4(a.r, b.g, c.b, 1.0)*multiplier;
}
