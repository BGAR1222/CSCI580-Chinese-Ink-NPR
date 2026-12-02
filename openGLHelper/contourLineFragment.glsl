#version 150

in vec3 modelPosition;
in float diffuse;
noperspective in float sideDistance;
noperspective in float halfWidth;

uniform bool freehand;
uniform int changeView;
out vec4 color;

void main()
{
    float signedWidth = halfWidth;
    if (freehand)
    {
        // Li and Li Eq. (3), with a smoothly varying model-space phase.
        const float alpha = 0.58;
        const float beta = 0.95;
        float phase = dot(modelPosition, vec3(6.0, 3.2, 5.0))
                    + 1.1 * sin(dot(modelPosition, vec3(1.4, -1.8, 1.2)));
        float phaseShift = mix(0.22, 2.3, smoothstep(0.25, 0.85, diffuse));
        signedWidth *= beta + alpha * (sin(phase) - sin(phase + phaseShift));
    }
    if (signedWidth <= 0.0)
        discard;
    float coverage = 1.0 - smoothstep(signedWidth - 0.45, signedWidth + 0.65, abs(sideDistance));
    if (freehand)
        coverage *= min(2.0 * signedWidth, 1.0);
    vec3 ink = changeView == 0 ? vec3(0.04, 0.045, 0.04) : vec3(0.0);
    color = vec4(ink, coverage);
}
