#include "ContourLine.h"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>
#include <tuple>

ContourLineMesh buildContourLineMesh(const std::vector<float>& positions, 
    const std::vector<std::size_t>& positionIndices){
    //verify valibility
    if (positions.size() != positionIndices.size()*3 || positionIndices.size()%3 != 0){
        throw std::runtime_error(
            "error triangle."
        );
    }

    ContourLineMesh mesh;

    for (std::size_t i = 0; i < positionIndices.size(); ++i){
        //organize indices
        mesh.positions.emplace_back(
            positions[3 * i], //vertex1's pos，e.g. vec3(x0, y0, z0)
            positions[3 * i + 1],
            positions[3 * i + 2]
        );
    }

    using EdgeKey = std::pair<std::size_t, std::size_t>;
    std::map<EdgeKey, std::size_t> edgeLookup;

    // Build adjacency using original OBJ position indices
    for (std::size_t i = 0; i < positionIndices.size(); i += 3){
        const glm::vec3 normal = glm::cross(
            mesh.positions[i + 1] - mesh.positions[i],
            mesh.positions[i + 2] - mesh.positions[i]
        );

        if (glm::dot(normal, normal) == 0.0f)
            continue;

        for (std::size_t side = 0; side < 3; ++side){
            const std::size_t a = i + side;
            const std::size_t b = i + (side + 1) % 3;

            // Sorting endpoints makes A--B and B--A the same edge.
            const EdgeKey key(
                (std::min)(positionIndices[a], positionIndices[b]),
                (std::max)(positionIndices[a], positionIndices[b])
            );

            const auto entry =
                edgeLookup.emplace(key, mesh.edges.size());

            if (entry.second)
                mesh.edges.push_back({a, b, {}});

            mesh.edges[entry.first->second].faces.push_back(i / 3);
        }
    }

    return mesh;
}

std::vector<glm::vec3> extractContourLineLines(
    const ContourLineMesh& mesh,
    const glm::mat4& modelView)
{
    std::vector<glm::dvec3> viewPositions;
    const glm::dmat4 transform(modelView);

    viewPositions.reserve(mesh.positions.size());

    for (const glm::vec3& p : mesh.positions)
    {
        viewPositions.push_back(
            glm::dvec3(transform * glm::dvec4(p, 1.0))
        );
    }

    // One facing value per triangle
    std::vector<double> facing(mesh.positions.size() / 3, 0.0);

    for (std::size_t i = 0; i < viewPositions.size(); i += 3)
    {
        // Calculate the triangle's geometric face normal
        const glm::dvec3 normal = glm::cross(
            viewPositions[i + 1] - viewPositions[i],
            viewPositions[i + 2] - viewPositions[i]
        );

        // The camera is at the origin in view space
        facing[i / 3] = glm::dot(normal, -viewPositions[i]);
    }

    std::vector<glm::vec3> lines;

    for (const auto& edge : mesh.edges)
    {
        // Equation (2) requires two adjacent triangles.
        if (edge.faces.size() != 2)
            continue;

        const double facingA = facing[edge.faces[0]];
        const double facingB = facing[edge.faces[1]];

        // (V dot N1) * (V dot N2) <= 0
        if (facingA * facingB <= 0.0)
        {
            lines.push_back(mesh.positions[edge.a]);
            lines.push_back(mesh.positions[edge.b]);
        }
    }

    return lines;
}