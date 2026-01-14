#include "mesh.h"
#include <cmath>
#include <cstring>
#include <sstream>
#include <algorithm>
#include <queue>
#include <map>

namespace topology {

double Vec3::length() const {
    return std::sqrt(x*x + y*y + z*z);
}

double Vec3::dot(const Vec3& other) const {
    return x * other.x + y * other.y + z * other.z;
}

Vec3 Vec3::cross(const Vec3& other) const {
    return Vec3(
        y * other.z - z * other.y,
        z * other.x - x * other.z,
        x * other.y - y * other.x
    );
}

size_t SimpleMesh::countEdges() const {
    return getEdges().size();
}

std::unordered_set<Edge, EdgeHash> SimpleMesh::getEdges() const {
    std::unordered_set<Edge, EdgeHash> edges;
    for (const auto& f : faces) {
        edges.insert(Edge(f.v[0], f.v[1]));
        edges.insert(Edge(f.v[1], f.v[2]));
        edges.insert(Edge(f.v[2], f.v[0]));
    }
    return edges;
}

std::vector<Edge> SimpleMesh::findBoundaryEdges() const {
    // Count how many faces share each edge
    std::unordered_map<Edge, int, EdgeHash> edge_count;

    for (const auto& f : faces) {
        edge_count[Edge(f.v[0], f.v[1])]++;
        edge_count[Edge(f.v[1], f.v[2])]++;
        edge_count[Edge(f.v[2], f.v[0])]++;
    }

    std::vector<Edge> boundary;
    for (const auto& [edge, count] : edge_count) {
        if (count == 1) {
            boundary.push_back(edge);
        }
    }

    return boundary;
}

int SimpleMesh::countBoundaryLoops() const {
    auto boundary_edges = findBoundaryEdges();
    if (boundary_edges.empty()) return 0;

    // Build adjacency for boundary vertices
    std::unordered_map<uint32_t, std::vector<uint32_t>> boundary_adj;
    for (const auto& e : boundary_edges) {
        boundary_adj[e.v0].push_back(e.v1);
        boundary_adj[e.v1].push_back(e.v0);
    }

    // Count loops using DFS
    std::unordered_set<uint32_t> visited;
    int loops = 0;

    for (const auto& [v, _] : boundary_adj) {
        if (visited.find(v) == visited.end()) {
            loops++;
            std::queue<uint32_t> q;
            q.push(v);
            while (!q.empty()) {
                uint32_t current = q.front();
                q.pop();
                if (visited.find(current) != visited.end()) continue;
                visited.insert(current);

                for (uint32_t neighbor : boundary_adj[current]) {
                    if (visited.find(neighbor) == visited.end()) {
                        q.push(neighbor);
                    }
                }
            }
        }
    }

    return loops;
}

int SimpleMesh::countConnectedComponents() const {
    if (vertices.empty()) return 0;

    // Build vertex adjacency
    std::unordered_map<uint32_t, std::vector<uint32_t>> adj;
    for (const auto& f : faces) {
        adj[f.v[0]].push_back(f.v[1]);
        adj[f.v[0]].push_back(f.v[2]);
        adj[f.v[1]].push_back(f.v[0]);
        adj[f.v[1]].push_back(f.v[2]);
        adj[f.v[2]].push_back(f.v[0]);
        adj[f.v[2]].push_back(f.v[1]);
    }

    std::unordered_set<uint32_t> visited;
    int components = 0;

    for (size_t i = 0; i < vertices.size(); ++i) {
        uint32_t v = static_cast<uint32_t>(i);
        if (visited.find(v) == visited.end() && adj.find(v) != adj.end()) {
            components++;
            std::queue<uint32_t> q;
            q.push(v);
            while (!q.empty()) {
                uint32_t current = q.front();
                q.pop();
                if (visited.find(current) != visited.end()) continue;
                visited.insert(current);

                for (uint32_t neighbor : adj[current]) {
                    if (visited.find(neighbor) == visited.end()) {
                        q.push(neighbor);
                    }
                }
            }
        }
    }

    return std::max(1, components);
}

bool SimpleMesh::isClosed() const {
    return findBoundaryEdges().empty();
}

double SimpleMesh::edgeLength(const Edge& e) const {
    if (e.v0 >= vertices.size() || e.v1 >= vertices.size()) return 0;
    return (vertices[e.v1] - vertices[e.v0]).length();
}

std::vector<uint32_t> SimpleMesh::getVertexNeighbors(uint32_t v) const {
    std::unordered_set<uint32_t> neighbors;
    for (const auto& f : faces) {
        for (int i = 0; i < 3; ++i) {
            if (f.v[i] == v) {
                neighbors.insert(f.v[(i + 1) % 3]);
                neighbors.insert(f.v[(i + 2) % 3]);
            }
        }
    }
    return std::vector<uint32_t>(neighbors.begin(), neighbors.end());
}

void SimpleMesh::buildAdjacency() {
    if (adjacency_built_) return;

    vertex_neighbors_.clear();
    edge_faces_.clear();

    for (size_t fi = 0; fi < faces.size(); ++fi) {
        const auto& f = faces[fi];
        for (int i = 0; i < 3; ++i) {
            uint32_t v0 = f.v[i];
            uint32_t v1 = f.v[(i + 1) % 3];

            vertex_neighbors_[v0].push_back(v1);
            edge_faces_[Edge(v0, v1)].push_back(static_cast<uint32_t>(fi));
        }
    }

    adjacency_built_ = true;
}

// STL Parser

bool MeshParser::parseSTL(const uint8_t* data, size_t size, SimpleMesh& mesh) {
    mesh.clear();

    if (size < 84) return false;

    // Check if ASCII or binary
    // ASCII STL starts with "solid"
    bool isAscii = (size >= 5 && strncmp(reinterpret_cast<const char*>(data), "solid", 5) == 0);

    // But binary STL might also start with "solid" in the header
    // Check if there's a newline early (ASCII) or not (binary)
    if (isAscii) {
        const char* ptr = reinterpret_cast<const char*>(data);
        bool foundNewline = false;
        for (size_t i = 0; i < std::min(size, size_t(80)); ++i) {
            if (ptr[i] == '\n' || ptr[i] == '\r') {
                foundNewline = true;
                break;
            }
        }
        if (!foundNewline) isAscii = false;
    }

    if (isAscii) {
        return parseSTLAscii(data, size, mesh);
    } else {
        return parseSTLBinary(data, size, mesh);
    }
}

bool MeshParser::parseSTLBinary(const uint8_t* data, size_t size, SimpleMesh& mesh) {
    if (size < 84) return false;

    // Skip 80-byte header
    const uint8_t* ptr = data + 80;

    // Read number of triangles
    uint32_t numTriangles;
    memcpy(&numTriangles, ptr, 4);
    ptr += 4;

    // Each triangle: 12 floats (normal + 3 vertices) + 2 byte attribute = 50 bytes
    if (size < 84 + numTriangles * 50) return false;

    // Use a map to merge duplicate vertices
    std::map<std::tuple<float, float, float>, uint32_t> vertexMap;

    for (uint32_t i = 0; i < numTriangles; ++i) {
        // Skip normal (12 bytes)
        ptr += 12;

        uint32_t indices[3];
        for (int j = 0; j < 3; ++j) {
            float x, y, z;
            memcpy(&x, ptr, 4); ptr += 4;
            memcpy(&y, ptr, 4); ptr += 4;
            memcpy(&z, ptr, 4); ptr += 4;

            auto key = std::make_tuple(x, y, z);
            auto it = vertexMap.find(key);
            if (it == vertexMap.end()) {
                indices[j] = static_cast<uint32_t>(mesh.vertices.size());
                vertexMap[key] = indices[j];
                mesh.vertices.emplace_back(x, y, z);
            } else {
                indices[j] = it->second;
            }
        }

        // Skip attribute byte count
        ptr += 2;

        mesh.faces.emplace_back(indices[0], indices[1], indices[2]);
    }

    return !mesh.isEmpty();
}

bool MeshParser::parseSTLAscii(const uint8_t* data, size_t size, SimpleMesh& mesh) {
    std::string content(reinterpret_cast<const char*>(data), size);
    std::istringstream iss(content);

    std::map<std::tuple<float, float, float>, uint32_t> vertexMap;
    std::string line;

    while (std::getline(iss, line)) {
        // Remove leading whitespace
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos) continue;
        line = line.substr(start);

        if (line.substr(0, 6) == "vertex") {
            float x, y, z;
            if (sscanf(line.c_str(), "vertex %f %f %f", &x, &y, &z) == 3) {
                auto key = std::make_tuple(x, y, z);
                auto it = vertexMap.find(key);
                if (it == vertexMap.end()) {
                    uint32_t idx = static_cast<uint32_t>(mesh.vertices.size());
                    vertexMap[key] = idx;
                    mesh.vertices.emplace_back(x, y, z);
                }
            }
        }
    }

    // Second pass: build faces
    iss.clear();
    iss.str(content);

    std::vector<uint32_t> currentFace;

    while (std::getline(iss, line)) {
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos) continue;
        line = line.substr(start);

        if (line.substr(0, 10) == "outer loop") {
            currentFace.clear();
        } else if (line.substr(0, 6) == "vertex") {
            float x, y, z;
            if (sscanf(line.c_str(), "vertex %f %f %f", &x, &y, &z) == 3) {
                auto key = std::make_tuple(x, y, z);
                currentFace.push_back(vertexMap[key]);
            }
        } else if (line.substr(0, 7) == "endloop") {
            if (currentFace.size() == 3) {
                mesh.faces.emplace_back(currentFace[0], currentFace[1], currentFace[2]);
            }
        }
    }

    return !mesh.isEmpty();
}

// PLY Parser

bool MeshParser::parsePLY(const uint8_t* data, size_t size, SimpleMesh& mesh) {
    mesh.clear();

    std::string content(reinterpret_cast<const char*>(data), size);
    std::istringstream iss(content);

    std::string line;
    int numVertices = 0;
    int numFaces = 0;
    bool inHeader = true;
    bool binary = false;

    // Parse header
    while (inHeader && std::getline(iss, line)) {
        if (line.substr(0, 14) == "element vertex") {
            sscanf(line.c_str(), "element vertex %d", &numVertices);
        } else if (line.substr(0, 12) == "element face") {
            sscanf(line.c_str(), "element face %d", &numFaces);
        } else if (line.find("format binary") != std::string::npos) {
            binary = true;
        } else if (line == "end_header") {
            inHeader = false;
        }
    }

    if (binary) {
        // Binary PLY is complex, skip for now
        return false;
    }

    // Read vertices
    for (int i = 0; i < numVertices; ++i) {
        if (!std::getline(iss, line)) return false;
        float x, y, z;
        if (sscanf(line.c_str(), "%f %f %f", &x, &y, &z) >= 3) {
            mesh.vertices.emplace_back(x, y, z);
        }
    }

    // Read faces
    for (int i = 0; i < numFaces; ++i) {
        if (!std::getline(iss, line)) return false;
        int n, v0, v1, v2;
        if (sscanf(line.c_str(), "%d %d %d %d", &n, &v0, &v1, &v2) >= 4 && n >= 3) {
            mesh.faces.emplace_back(v0, v1, v2);
            // Handle quads by triangulating
            if (n == 4) {
                int v3;
                if (sscanf(line.c_str(), "%d %d %d %d %d", &n, &v0, &v1, &v2, &v3) == 5) {
                    mesh.faces.emplace_back(v0, v2, v3);
                }
            }
        }
    }

    return !mesh.isEmpty();
}

// OBJ Parser

bool MeshParser::parseOBJ(const uint8_t* data, size_t size, SimpleMesh& mesh) {
    mesh.clear();

    std::string content(reinterpret_cast<const char*>(data), size);
    std::istringstream iss(content);
    std::string line;

    while (std::getline(iss, line)) {
        // Remove comments
        size_t commentPos = line.find('#');
        if (commentPos != std::string::npos) {
            line = line.substr(0, commentPos);
        }

        // Trim whitespace
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos) continue;
        size_t end = line.find_last_not_of(" \t\r\n");
        line = line.substr(start, end - start + 1);

        if (line.empty()) continue;

        if (line[0] == 'v' && line[1] == ' ') {
            // Vertex
            float x, y, z;
            if (sscanf(line.c_str(), "v %f %f %f", &x, &y, &z) == 3) {
                mesh.vertices.emplace_back(x, y, z);
            }
        } else if (line[0] == 'f' && line[1] == ' ') {
            // Face - can have v, v/vt, v/vt/vn, v//vn formats
            std::vector<int> indices;
            const char* ptr = line.c_str() + 2;

            while (*ptr) {
                while (*ptr == ' ') ptr++;
                if (!*ptr) break;

                int v;
                if (sscanf(ptr, "%d", &v) == 1) {
                    // OBJ indices are 1-based
                    indices.push_back(v > 0 ? v - 1 : static_cast<int>(mesh.vertices.size()) + v);
                }

                // Skip to next space or end
                while (*ptr && *ptr != ' ') ptr++;
            }

            // Triangulate polygon
            if (indices.size() >= 3) {
                for (size_t i = 1; i + 1 < indices.size(); ++i) {
                    mesh.faces.emplace_back(
                        static_cast<uint32_t>(indices[0]),
                        static_cast<uint32_t>(indices[i]),
                        static_cast<uint32_t>(indices[i + 1])
                    );
                }
            }
        }
    }

    return !mesh.isEmpty();
}

} // namespace topology
