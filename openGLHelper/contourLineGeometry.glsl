#version 150

layout(lines) in;
layout(triangle_strip, max_vertices = 4) out;

in vec3 strokePosition[];
in float strokeDiffuse[];
in float strokeWidth[];

out vec3 modelPosition;
out float diffuse;
noperspective out float sideDistance;
noperspective out float halfWidth;

uniform vec2 viewportSize;
uniform bool freehand;

void emitStrokeEnd(vec4 clip, vec3 position, float width, float brightness, vec2 across, vec2 along)
{
    for (int side = -1; side <= 1; side += 2)
    {
        halfWidth = width * 0.5;
        // Allow room for the largest positive width from the fragment shader.
        float extent = halfWidth * (freehand ? 2.15 : 1.0) + 0.75;
        sideDistance = float(side) * extent;
        modelPosition = position;
        diffuse = brightness;
        vec2 offset = across * sideDistance + along * min(halfWidth, 1.0);
        gl_Position = clip;
        gl_Position.xy += (2.0 * offset / viewportSize) * clip.w;
        EmitVertex();
    }
}

void main()
{
    vec4 a = gl_in[0].gl_Position;
    vec4 b = gl_in[1].gl_Position;
    float nearA = a.z + a.w;
    float nearB = b.z + b.w;
    if (max(nearA, nearB) <= 0.0)
        return;

    // Clip to the near plane before projecting to pixel coordinates.
    float start = nearA < 0.0 ? nearA / (nearA - nearB) : 0.0;
    float end = nearB < 0.0 ? nearA / (nearA - nearB) : 1.0;
    vec4 first = mix(a, b, start);
    vec4 last = mix(a, b, end);
    vec2 segment = (last.xy / last.w - first.xy / first.w) * viewportSize;
    if (dot(segment, segment) < 0.0001)
        return;

    vec2 along = normalize(segment);
    vec2 across = vec2(-along.y, along.x);
    emitStrokeEnd(first, mix(strokePosition[0], strokePosition[1], start),
                  mix(strokeWidth[0], strokeWidth[1], start),
                  mix(strokeDiffuse[0], strokeDiffuse[1], start), across, -along);
    emitStrokeEnd(last, mix(strokePosition[0], strokePosition[1], end),
                  mix(strokeWidth[0], strokeWidth[1], end),
                  mix(strokeDiffuse[0], strokeDiffuse[1], end), across, along);
    EndPrimitive();
}
