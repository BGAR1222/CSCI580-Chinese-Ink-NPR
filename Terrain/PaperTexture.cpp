#include "PaperTexture.h"

#include <cmath>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
float smooth(float t)
{
    return t * t * (3.0f - 2.0f * t);
}

float sampleGrid(const std::vector<float>& grid, int width, int height,
                 float u, float v)
{
    const float x = u * width;
    const float y = v * height;
    const int ix = static_cast<int>(std::floor(x));
    const int iy = static_cast<int>(std::floor(y));
    const float tx = smooth(x - ix);
    const float ty = smooth(y - iy);
    const auto at = [&](int gx, int gy) {
        return grid[(gy % height) * width + gx % width];
    };
    const float a = at(ix, iy) * (1.0f - tx) + at(ix + 1, iy) * tx;
    const float b = at(ix, iy + 1) * (1.0f - tx) + at(ix + 1, iy + 1) * tx;
    return a * (1.0f - ty) + b * ty;
}

struct UploadState
{
    GLint binding;
    GLint alignment;
    UploadState()
    {
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &binding);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    }
    ~UploadState()
    {
        glBindTexture(GL_TEXTURE_2D, binding);
        glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    }
};
template <typename Sample>
std::unique_ptr<Texture> generateTexture(int size, Sample sample, bool tile = false)
{
    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    if (size <= 0 || size > maxSize)
        throw std::invalid_argument("Paper texture size exceeds the OpenGL limit.");

    const std::size_t count = static_cast<std::size_t>(size) * size;
    std::vector<float> pixels(count);
    for (int y = 0; y < size; ++y)
    {
        for (int x = 0; x < size; ++x)
        {
            const float u = (x + 0.5f) / size;
            const float v = (y + 0.5f) / size;
            pixels[static_cast<std::size_t>(y) * size + x] = sample(u, v);
        }
    }

    std::vector<const float*> rows(size);
    for (int y = 0; y < size; ++y)
        rows[y] = pixels.data() + static_cast<std::size_t>(y) * size;

    // Support odd widths without changing the caller's GL state.
    UploadState restore;
    std::unique_ptr<Texture> texture(new Texture(size, size, rows.data()));
    if (tile)
    {
        glBindTexture(GL_TEXTURE_2D, texture->GetId());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    return texture;
}

float randomValue(std::mt19937& generator)
{
    return static_cast<float>(generator() >> 8) / 16777216.0f;
}

std::vector<float> randomGrid(std::mt19937& generator, int count)
{
    std::vector<float> grid(count);
    for (float& value : grid)
        value = randomValue(generator);
    return grid;
}
}

std::unique_ptr<Texture> createPaperTexture(int size, unsigned int seed)
{
    std::mt19937 generator(seed);
    const auto broad = randomGrid(generator, 8 * 8);
    const auto fibers = randomGrid(generator, 64 * 8);

    return generateTexture(size, [&](float u, float v) {
        const float cloud = sampleGrid(broad, 8, 8, u, v) - 0.5f;
        const float grain = randomValue(generator) - 0.5f;
        const float fiber = sampleGrid(fibers, 64, 8, u, v) - 0.5f;
        return 0.5f + 0.12f * cloud + 0.06f * fiber + 0.025f * grain;
    });
}

std::unique_ptr<Texture> createInkWashTexture(int size, unsigned int seed)
{
    std::mt19937 generator(seed);
    const auto clouds = randomGrid(generator, 5 * 5);
    const auto blooms = randomGrid(generator, 13 * 13);
    const auto stipple = randomGrid(generator, 40 * 40);
    return generateTexture(size, [&](float u, float v) {
        const float base = sampleGrid(clouds, 5, 5, u, v);
        const float detail = sampleGrid(blooms, 13, 13, u, v);
        const float grain = sampleGrid(stipple, 40, 40, u, v);
        return 0.56f * base + 0.32f * detail + 0.12f * grain;
    }, true);
}
