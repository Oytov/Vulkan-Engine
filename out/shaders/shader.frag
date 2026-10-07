#version 450

layout(location = 0) in vec3 fragNormal;
layout(location = 1) in vec3 fragPos;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler texSampler;
layout(set = 0, binding = 1) uniform texture2D texImage;

layout(push_constant) uniform PushConstants {
	layout(offset = 64) vec3 sun;
	layout(offset = 80) vec3 cameraPos;
} pc;


const float ka = 1.0;	// Ambient reflection coefficient
const float Ia = 0.05;	// Ambient light intensity

const float Il = 1.0;	// Light intensity
const float kd = 0.2;	// Diffuse reflection coefficient
const float ks = 0.1;	// Specular reflection coefficient
const float n = 4.0;	// Shininess exponent


void main() {
	vec3 normal = normalize(fragNormal); 

	vec3 color = vec3(1.0, 1.0, 1.0);

	vec3 L = pc.sun;
	vec3 V = normalize(pc.cameraPos - fragPos);
	vec3 H = normalize(L + V);

	float ambient  = ka * Ia;
	float diffuse  = kd * Il * max(0.0, dot(normal, L));
	// float specular = ks * Il * pow(max(0.0, dot(normal, H)), n);
	float light = ambient + diffuse /*+ specular*/;

    outColor = vec4(light * color, 1.0);
	// outColor = vec4(normal * 0.5 + 0.5, 1.0);

	// outColor = vec4(normal, 1.0);

	// outColor = texture(sampler2D(texImage, texSampler), fragPos.xy);
}