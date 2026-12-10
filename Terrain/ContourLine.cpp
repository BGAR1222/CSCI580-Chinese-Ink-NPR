#include "ContourLine.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <utility>
#include <tuple>

// AI assistance (ChatGPT): Provided implementation examples for
// building shared-edge adjacency from OBJ vertex indices and identifying
// edges between front- and back-facing triangles.
// The contour test follows Li and Li, Eq. (2).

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
    std::vector<glm::vec3> faceNormals(positionIndices.size() / 3, glm::vec3(0.0f));
    std::map<std::size_t, glm::vec3> normalSums;

    // Build adjacency using original OBJ position indices
    for (std::size_t i = 0; i < positionIndices.size(); i += 3){
        const glm::vec3 normal = glm::cross(
            mesh.positions[i + 1] - mesh.positions[i],
            mesh.positions[i + 2] - mesh.positions[i]
        );

        if (glm::dot(normal, normal) == 0.0f)
            continue;

        faceNormals[i / 3] = glm::normalize(normal);
        for (std::size_t corner = 0; corner < 3; ++corner)
            normalSums.emplace(positionIndices[i + corner], glm::vec3(0.0f)).first->second += normal;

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

            if (entry.second){
                ContourLineEdge edge{};
                edge.a = a;
                edge.b = b;

                mesh.edges.push_back(edge);
            }

            mesh.edges[entry.first->second].faces.push_back(i / 3);
        }
    }

    for (auto& edge : mesh.edges)
    {
        if (edge.faces.size() == 2)
        {
            const float cosine = glm::dot(faceNormals[edge.faces[0]], faceNormals[edge.faces[1]]);
            edge.bend = std::sqrt(glm::clamp(0.5f * (1.0f - cosine), 0.0f, 1.0f));
        }
    }

    // Share brightness at connected stroke endpoints.
    mesh.strokeNormals.reserve(positionIndices.size());
    for (std::size_t index : positionIndices)
    {
        const auto found = normalSums.find(index);
        const glm::vec3 normal = found == normalSums.end() ? glm::vec3(0.0f) : found->second;
        const float lengthSquared = glm::dot(normal, normal);
        mesh.strokeNormals.push_back(lengthSquared > 0.0f ? normal / std::sqrt(lengthSquared) : normal);
    }
    return mesh;
}

std::vector<ContourStrokeVertex> extractContourLineLines(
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
    const glm::dvec3 lightDirection = glm::normalize(glm::dvec3(-0.5, 1.0, 0.4));
    const glm::dmat3 normalMatrix = glm::transpose(glm::inverse(glm::dmat3(transform)));
    const auto diffuseAt = [&](std::size_t vertex) {
        const glm::dvec3 normal = normalMatrix * glm::dvec3(mesh.strokeNormals[vertex]);
        const double lengthSquared = glm::dot(normal, normal);
        return lengthSquared > 0.0
            ? static_cast<float>((std::max)(0.0, glm::dot(normal, lightDirection) / std::sqrt(lengthSquared)))
            : 0.0f;
    };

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

    std::vector<ContourStrokeVertex> lines;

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
            lines.push_back({mesh.positions[edge.a], edge.bend, diffuseAt(edge.a)});
            lines.push_back({mesh.positions[edge.b], edge.bend, diffuseAt(edge.b)});
        }
    }

    return lines;
}
