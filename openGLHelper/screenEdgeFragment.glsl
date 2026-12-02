#version 150 

in vec2 screenUV;

uniform sampler2D gBufferTexture;
uniform sampler2D toneNoiseTexture;
uniform vec2 texelSize;

uniform int debugView;
uniform float depthThreshold;
uniform float normalThreshold;
uniform float depthDisplayScale;
uniform int edgeThickness;
uniform bool bandingEnabled;
uniform bool freehandEdges;

out vec4 fragColor;

float gaussianStep(float value, float threshold, float sigma)
{
    float z = clamp((value - threshold) / sigma, -8.0, 8.0);
    // Logistic approximation of a Gaussian-smoothed step.
    return 1.0 / (1.0 + exp(-1.702 * z));
}

float bandedInk(float diffuse, float noise)
{
    float perturbed = clamp(diffuse + (noise - 0.5) * 0.22, 0.0, 1.0);
    float sigma = clamp(0.45 * fwidth(diffuse), 0.014, 0.052);
    return 0.82 - 0.18 * gaussianStep(perturbed, 0.18, sigma)
                - 0.19 * gaussianStep(perturbed, 0.36, sigma)
                - 0.19 * gaussianStep(perturbed, 0.57, sigma)
                - 0.16 * gaussianStep(perturbed, 0.77, sigma);
}

void main(){
    vec4 center = texture(gBufferTexture, screenUV);
    vec3 centerNormal = normalize(center.rgb * 2.0 - 1.0);
    float centerDepth = center.a;
    float centerMask = step(0.0001, centerDepth);
    vec3 lightDirection = normalize(vec3(-0.5, 1.0, 0.4));
    float diffuse = max(dot(centerNormal, lightDirection), 0.0);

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

    vec2 offsets[4] = vec2[4](vec2( 1.0,  0.0), vec2(-1.0,  0.0), vec2( 0.0,  1.0), vec2( 0.0, -1.0));

    float maskEdge = 0.0;
    float depthEdge = 0.0;
    float normalEdge = 0.0;

    // Match Method A's distance and lighting response. In Method B the
    // radius of neighboring-pixel comparisons controls the visible width.
    float widthScale = 1.0;
    if (freehandEdges && centerMask > 0.5)
    {
        float depthScale = clamp(pow(8.0 / max(centerDepth, 0.1), 1.6), 0.55, 1.6);
        float lightScale = mix(1.72, 0.48, smoothstep(0.08, 0.78, diffuse));
        widthScale = clamp(depthScale * lightScale, 0.38, 2.2);
    }
    float effectiveRadius = clamp(float(edgeThickness) * widthScale, 0.0, 4.0);

    for (int radius = 1; radius <= 4; radius++)
    {
        if (float(radius) > ceil(effectiveRadius))
            break;

        float radiusWeight = clamp(effectiveRadius - float(radius) + 1.0, 0.0, 1.0);

        for (int i = 0; i < 4; i++)
        {
            vec2 neighborUV = clamp(screenUV + offsets[i] * texelSize * float(radius),
                                    texelSize * 0.5, 1.0 - texelSize * 0.5);
            vec4 neighbor = texture(gBufferTexture, neighborUV);

            // Get the neighbor's depth and object mask
            float neighborDepth = neighbor.a;
            float neighborMask = step(0.0001, neighborDepth);

            // 1. Detect silhouette edges
            maskEdge = max(
                maskEdge,
                abs(centerMask - neighborMask) * radiusWeight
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
                    radiusWeight * smoothstep(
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
                    radiusWeight * smoothstep(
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

    if (freehandEdges)
    {
        // Draw from the object side of the silhouette so local gaps are not
        // filled by neighboring background pixels. The model-space phase
        // keeps the stroke pattern stable while the view moves.
        vec3 modelPosition = texture(toneNoiseTexture, screenUV).gba;
        float phase = dot(modelPosition, vec3(6.0, 3.2, 5.0))
                    + 1.1 * sin(dot(modelPosition, vec3(1.4, -1.8, 1.2)));
        float phaseShift = mix(0.22, 2.3, smoothstep(0.25, 0.85, diffuse));
        float strokeFactor = 0.95 + 0.58 * (sin(phase) - sin(phase + phaseShift));
        combinedEdge *= centerMask * clamp(strokeFactor, 0.0, 1.0);
    }

    float ink = bandingEnabled ? bandedInk(diffuse, texture(toneNoiseTexture, screenUV).r)
        : (0.08 + 0.62 * (1.0 - smoothstep(0.15, 0.90, diffuse)));
    fragColor = vec4(max(centerMask * ink, combinedEdge), 0.0, 0.0, 1.0);
}
