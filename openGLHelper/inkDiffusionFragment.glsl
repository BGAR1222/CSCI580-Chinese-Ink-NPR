#version 150

in vec2 screenUV;
out vec4 fragColor;

uniform sampler2D inkTexture;
uniform sampler2D paperTexture;
uniform int stage;
uniform int boundarySteps;
uniform float diffusionStrength;
uniform float paperStrength;

const int MAIN_SPREAD = 0;
const int COMPOSITE = 2;
const ivec2 neighbors[8] = ivec2[8](
    ivec2(1, 0), ivec2(-1, 0), ivec2(0, 1), ivec2(0, -1),
    ivec2(1, 1), ivec2(-1, 1), ivec2(1, -1), ivec2(-1, -1)
);

float sampleInk(ivec2 pixel, ivec2 lastPixel)
{
    vec2 ink = texelFetch(inkTexture, clamp(pixel, ivec2(0), lastPixel), 0).rg;
    return ink.r + ink.g;
}

void main()
{
    ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec2 ink = texelFetch(inkTexture, pixel, 0).rg;

    if (stage == COMPOSITE)
    {
        float grain = texture(paperTexture, screenUV).r;
        vec3 paper = vec3(0.92, 0.89, 0.80) *
            (1.0 + (grain - 0.5) * paperStrength);
        vec3 pigment = vec3(0.04, 0.045, 0.04);
        float density = clamp(ink.r + ink.g * diffusionStrength, 0.0, 1.0);
        fragColor = vec4(mix(clamp(paper, 0.0, 1.0), pigment, density), 1.0);
        return;
    }

    // Keep the original stroke and each completed ring intact.
    fragColor = vec4(ink, 0.0, 1.0);
    if (ink.r + ink.g > 0.0)
        return;

    ivec2 lastPixel = textureSize(inkTexture, 0) - ivec2(1);
    float grain = texture(paperTexture, screenUV).r;
    float absorbency = smoothstep(0.44, 0.56, grain);

    // The screen-space neighbor-based ink diffusion in Method B  was implemented with the assistance of ChatGPT with reference base on the paper from Yan et al.
    if (stage == MAIN_SPREAD)
    {
        // Yan et al. Eq. (6), expressed in ink density.
        float sum = 0.0;
        float count = 0.0;
        for (int i = 0; i < 4; ++i)
        {
            float donor = sampleInk(pixel + neighbors[i], lastPixel);
            sum += donor;
            count += float(donor > 0.0);
        }
        float attenuation = mix(0.43, 0.68, absorbency);
        fragColor.g = attenuation * sum / max(count, 1.0);
        return;
    }

    // Approximate Eqs. (7)-(8) with a gather from the previous pass.
    float residual = mix(0.040, 0.008, absorbency);
    float available[8];
    float total = 0.0;
    float peakDonor = 0.0;
    for (int i = 0; i < 8; ++i)
    {
        float donor = sampleInk(pixel + neighbors[i], lastPixel);
        float weight = i < 4 ? 1.0 : 0.7071;
        available[i] = weight * max(donor - residual, 0.0);
        total += available[i];
        peakDonor = max(peakDonor, donor);
    }

    float capacity = mix(0.65, 1.8, absorbency) * peakDonor / float(boundarySteps);
    float absorbed = 0.0;
    for (int i = 0; i < 8; ++i)
    {
        float share = available[i] / max(total, 0.0001);
        absorbed += min(capacity * share, available[i]);
    }
    fragColor.g = absorbed;
}
