#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;

layout(location = 0) flat out vec3 fragNormal;
layout(location = 1) out vec3 fragPos;

layout(push_constant) uniform PushConstants {
	layout(offset = 0) mat4 mvp;
} pc;

void main() {
	gl_Position = pc.mvp * vec4(inPosition, 1.0);
	fragNormal = inNormal;
	fragPos = inPosition;
}