#version 150

in vec3 position;
in vec2 strokeStyle;

out vec3 strokePosition;
out float strokeDiffuse;
out float strokeWidth;

uniform mat4 modelViewMatrix;
uniform mat4 projectionMatrix;
uniform float lineWidth;
uniform bool freehand;

void main()
{
    vec4 viewPosition = modelViewMatrix * vec4(position, 1.0);
    gl_Position = projectionMatrix * viewPosition;
    strokePosition = position;
    strokeDiffuse = strokeStyle.y;
    float depth = max(-viewPosition.z, 0.1);
    float depthScale = clamp(pow(8.0 / depth, 1.6), 0.55, 1.6);
    float lightScale = mix(1.72, 0.48, smoothstep(0.08, 0.78, strokeDiffuse));
    float bendScale = mix(1.12, 0.82, strokeStyle.x);
    float widthScale = clamp(depthScale * lightScale * bendScale, 0.38, 2.2);
    strokeWidth = lineWidth * (freehand ? widthScale : 1.0);
}
