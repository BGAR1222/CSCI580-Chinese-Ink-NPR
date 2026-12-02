#version 150 

in vec2 screenUV;

uniform sampler2D gBufferTexture;
uniform sampler2D paperTexture;
uniform sampler2D positionTexture;
uniform bool enhanceInk;
uniform vec2 texelSize;

uniform int debugView;
uniform float depthThreshold;
uniform float normalThreshold;
uniform float depthDisplayScale;
uniform float paperStrength;
uniform int edgeThickness;

out vec4 fragColor;

float brushNoise(vec2 p)
{
    vec2 cell = floor(p);
    vec2 t = fract(p);
    t = t * t * (3.0 - 2.0 * t);
    float a = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
    float b = fract(sin(dot(cell + vec2(1.0, 0.0), vec2(127.1, 311.7))) * 43758.5453);
    float c = fract(sin(dot(cell + vec2(0.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
    float d = fract(sin(dot(cell + vec2(1.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
    return mix(mix(a, b, t.x), mix(c, d, t.x), t.y);
}

// Isotropic, object-space wash avoids the repetitive stripes seen on the bird.
float brushPattern(vec3 position, vec3 normal)
{
    vec3 weights = pow(abs(normal), vec3(4.0));
    weights /= max(weights.x + weights.y + weights.z, 0.0001);
    vec3 p = position * 2.0;
    float broad = weights.z * brushNoise(p.xy) +
                  weights.y * brushNoise(p.xz) +
                  weights.x * brushNoise(p.yz);
    p = position * 8.0;
    float fine = weights.z * brushNoise(p.xy) +
                 weights.y * brushNoise(p.xz) +
                 weights.x * brushNoise(p.yz);
    return clamp(0.35 + broad * 0.4 + fine * 0.2, 0.0, 1.0);
}

float hashGrain(vec2 p)
{
    return fract(sin(dot(floor(p), vec2(127.1, 311.7))) * 43758.5453);
}

void main(){
    vec4 center = texture(gBufferTexture, screenUV);
    vec3 centerNormal = normalize(center.rgb * 2.0 - 1.0);
    float centerDepth = center.a;
    float centerMask = step(0.0001, centerDepth);

    if (debugView == 1){
        fragColor = vec4(center.rgb, 1.0);
        return;
    }

    if (debugView == 2){
        float d = clamp(centerDepth / max(depthDisplayScale, 0.0001), 0.0, 1.0);
        fragColor = vec4(vec3(d),1.0);
        return;
    }

    if (debugView == 3){
        fragColor = vec4(vec3(centerMask),1.0);
        return;
    }

    vec3 position = texture(positionTexture, screenUV).rgb;
    float brush = centerMask * brushPattern(position, centerNormal);
    if (debugView == 8) {
        fragColor = vec4(vec3(brush), 1.0);
        return;
    }

    vec2 offsets[4] = vec2[4](vec2( 1.0,  0.0), vec2(-1.0,  0.0), vec2( 0.0,  1.0), vec2( 0.0, -1.0));

    float maskEdge = 0.0;
    float depthEdge = 0.0;
    float normalEdge = 0.0;

    for (int radius = 1; radius <= 4; radius++)
    {
        if (radius > edgeThickness)
            break;

        for (int i = 0; i < 4; i++)
        {
            vec4 neighbor = texture(
                gBufferTexture,
                screenUV + offsets[i] * texelSize * float(radius)
            );

            // Get the neighbor's depth and object mask
            float neighborDepth = neighbor.a;
            float neighborMask = step(0.0001, neighborDepth);

            // 1. Detect silhouette edges
            maskEdge = max(
                maskEdge,
                abs(centerMask - neighborMask)
            );

            // Only compare depth and normals within the object
            if (centerMask > 0.5 && neighborMask > 0.5)
            {
                // 2. Detect depth discontinuities
                float depthDifference =
                    abs(centerDepth - neighborDepth) /
                    max(min(centerDepth, neighborDepth), 0.001);

                depthEdge = max(
                    depthEdge,
                    smoothstep(
                        depthThreshold,
                        depthThreshold * 2.0,
                        depthDifference
                    )
                );

                // 3. Detect normal discontinuities
                vec3 neighborNormal =
                    normalize(neighbor.rgb * 2.0 - 1.0);

                float normalDifference =
                    1.0 - clamp(
                        dot(centerNormal, neighborNormal),
                        -1.0, 1.0
                    );

                normalEdge = max(
                    normalEdge,
                    smoothstep(
                        normalThreshold,
                        normalThreshold * 2.0,
                        normalDifference
                    )
                );
            }
        }
    }

    float outerEdge = max(maskEdge, depthEdge);
    float innerEdge = normalEdge * (1.0 - outerEdge);
    float combinedEdge = max(outerEdge, innerEdge * 0.45);

    if (debugView == 4)
    {
        fragColor = vec4(vec3(1.0 - maskEdge), 1.0);
        return;
    }

    if (debugView == 5)
    {
        fragColor = vec4(vec3(1.0 - depthEdge), 1.0);
        return;
    }

    if (debugView == 6)
    {
        fragColor = vec4(vec3(1.0 - normalEdge), 1.0);
        return;
    }

    if (debugView == 7)
    {
        fragColor = vec4(vec3(1.0 - combinedEdge), 1.0);
        return;
    }

    // Method B final view. Unlike Method A's fixed Li-and-Li light
    // ladder, this method uses a continuous normal-derived wash tone
    // and reinforces it with screen-space mask, depth, and normal edges.
    vec3 lightDirection = normalize(vec3(-0.5, 1.0, 0.4));
    float diffuse = max(dot(centerNormal, lightDirection), 0.0);

    float interiorInk = centerMask *
        (0.08 + 0.62 * (1.0 - smoothstep(0.15, 0.90, diffuse)));

    if (enhanceInk && centerMask > 0.5) {
        // Moderate surface-aligned variation preserves the large, quiet wash areas.
        interiorInk *= mix(0.78, 1.15, brush);
    }

    float finalInk = max(interiorInk, combinedEdge);

    float inkify = 0.0;
    if (enhanceInk || debugView == 9) {
        float nearbyObject = 0.0;
        float nearbyDepth = 0.0;
        for (int i = 0; i < 4; ++i) {
            vec2 uv = clamp(screenUV + offsets[i] * texelSize * 2.0,
                            texelSize * 0.5, vec2(1.0) - texelSize * 0.5);
            float depth = texture(gBufferTexture, uv).a;
            nearbyObject += step(0.0001, depth);
            nearbyDepth += depth;
        }
        nearbyObject *= 0.25;
        nearbyDepth *= 0.25;
        // Darker inside an edge; faint ink outside it, with paper-dependent absorption.
        float paperAbsorption = texture(paperTexture, screenUV).r;
        float pooling = centerMask * (1.0 - nearbyObject) * 0.24;
        float bleed = (1.0 - centerMask) * nearbyObject * 0.055;
        float depthPool = centerMask * smoothstep(0.015, 0.09,
            abs(centerDepth - nearbyDepth) / max(centerDepth, 0.001)) * 0.025;
        inkify = (pooling + bleed + depthPool) * mix(0.75, 1.25, paperAbsorption);
        if (enhanceInk) {
            finalInk = clamp(finalInk + inkify, 0.0, 1.0);
            float speckle = hashGrain(gl_FragCoord.xy);
            float granulation = (speckle - 0.5) * 0.12 *
                smoothstep(0.1, 0.4, finalInk) * (1.0 - smoothstep(0.75, 1.0, finalInk));
            finalInk = clamp(finalInk + granulation, 0.0, 1.0);
        }
    }
    if (debugView == 9) {
        fragColor = vec4(vec3(inkify * 5.0), 1.0);
        return;
    }

    float paperGrain = texture(paperTexture, screenUV).r;
    vec3 paperColor = vec3(0.92, 0.89, 0.80) *
        (1.0 + (paperGrain - 0.5) * clamp(paperStrength, 0.0, 2.0));
    paperColor = clamp(paperColor, 0.0, 1.0);

    vec3 inkColor = vec3(0.04, 0.045, 0.04);
    vec3 finalColor = mix(
        paperColor,
        inkColor,
        clamp(finalInk, 0.0, 1.0)
    );

    fragColor = vec4(finalColor, 1.0);
}
