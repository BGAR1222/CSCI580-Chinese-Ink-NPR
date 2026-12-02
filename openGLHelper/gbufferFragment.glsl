#version 150

in vec3 surfaceNormal;
in vec3 viewPosition;
in vec3 objectPosition;

out vec4 gBuffer;
out vec4 toneNoise;

uniform sampler2D inkWashTexture;

void main()
{
    // Interpolated normals are not guaranteed to remain unit length.
    vec3 N = normalize(surfaceNormal);

    // Convert the normal from [-1, 1] to [0, 1]
    // so it can be directly visualized as RGB.
    vec3 encodedNormal = N * 0.5 + 0.5;

    // A point in front of the camera normally has negative
    // view-space Z. Negating it gives positive linear depth.
    //
    // Zero is reserved for the background, so use a small
    // positive lower bound for model pixels.
    float linearDepth = max(-viewPosition.z, 0.0001);

    // RGB: encoded view-space normal
    // A:   linear view-space depth
    gBuffer = vec4(encodedNormal,linearDepth);
    float noise = texture(inkWashTexture, objectPosition.xz * 0.31 +
                          objectPosition.y * vec2(0.17, 0.21)).r;
    // Keep model-space position with the tone noise so screen-space strokes
    // stay attached to the surface when the camera moves.
    toneNoise = vec4(noise, objectPosition);
}
