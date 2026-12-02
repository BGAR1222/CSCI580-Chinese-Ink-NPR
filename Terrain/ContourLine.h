#ifndef ContourLine_H
#define ContourLine_H

#include <cstddef>
#include <vector>
#include <glm/glm.hpp>

struct ContourLineEdge
{
    // Endpoint indices in the expanded position array.
    std::size_t a;
    std::size_t b;

    // Triangles sharing this edge.
    std::vector<std::size_t> faces;
    float bend = 0.0f;
};

struct ContourLineMesh
{
    // Centered/scaled positions matching the model VBO.
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> strokeNormals;

    // Adjacency based on original OBJ position indices.
    std::vector<ContourLineEdge> edges;
};

ContourLineMesh buildContourLineMesh(
    const std::vector<float>& positions,
    const std::vector<std::size_t>& positionIndices
);

struct ContourStrokeVertex
{
    glm::vec3 position;
    float bend;
    float diffuse;
};

std::vector<ContourStrokeVertex> extractContourLineLines(
    const ContourLineMesh& mesh,
    const glm::mat4& modelView
);

#endif
