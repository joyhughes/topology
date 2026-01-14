#ifndef MESH_H
#define MESH_H

#include <vector>
#include <array>
#include <string>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>

namespace topology {

struct Vec3 {
    double x, y, z;

    Vec3() : x(0), y(0), z(0) {}
    Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator-(const Vec3& other) const {
        return Vec3(x - other.x, y - other.y, z - other.z);
    }

    double length() const;
    double dot(const Vec3& other) const;
    Vec3 cross(const Vec3& other) const;
};

struct Triangle {
    uint32_t v[3];  // vertex indices

    Triangle() { v[0] = v[1] = v[2] = 0; }
    Triangle(uint32_t v0, uint32_t v1, uint32_t v2) {
        v[0] = v0; v[1] = v1; v[2] = v2;
    }
};

struct Edge {
    uint32_t v0, v1;

    Edge(uint32_t a, uint32_t b) {
        // Store in canonical order for hashing
        if (a < b) { v0 = a; v1 = b; }
        else { v0 = b; v1 = a; }
    }

    bool operator==(const Edge& other) const {
        return v0 == other.v0 && v1 == other.v1;
    }
};

struct EdgeHash {
    size_t operator()(const Edge& e) const {
        return std::hash<uint64_t>()(
            (static_cast<uint64_t>(e.v0) << 32) | e.v1
        );
    }
};

// Simple mesh representation for topology analysis
class SimpleMesh {
public:
    std::vector<Vec3> vertices;
    std::vector<Triangle> faces;

    void clear() {
        vertices.clear();
        faces.clear();
    }

    bool isEmpty() const {
        return vertices.empty() || faces.empty();
    }

    // Compute number of unique edges
    size_t countEdges() const;

    // Get all edges
    std::unordered_set<Edge, EdgeHash> getEdges() const;

    // Find boundary edges (edges with only one adjacent face)
    std::vector<Edge> findBoundaryEdges() const;

    // Count boundary loops
    int countBoundaryLoops() const;

    // Count connected components
    int countConnectedComponents() const;

    // Check if mesh is closed (no boundary edges)
    bool isClosed() const;

    // Compute edge length
    double edgeLength(const Edge& e) const;

    // Get neighbors of a vertex
    std::vector<uint32_t> getVertexNeighbors(uint32_t v) const;

    // Build adjacency information
    void buildAdjacency();

private:
    // Adjacency maps (built on demand)
    std::unordered_map<uint32_t, std::vector<uint32_t>> vertex_neighbors_;
    std::unordered_map<Edge, std::vector<uint32_t>, EdgeHash> edge_faces_;
    bool adjacency_built_ = false;
};

// Mesh file parsers
class MeshParser {
public:
    static bool parseSTL(const uint8_t* data, size_t size, SimpleMesh& mesh);
    static bool parsePLY(const uint8_t* data, size_t size, SimpleMesh& mesh);
    static bool parseOBJ(const uint8_t* data, size_t size, SimpleMesh& mesh);

private:
    static bool parseSTLBinary(const uint8_t* data, size_t size, SimpleMesh& mesh);
    static bool parseSTLAscii(const uint8_t* data, size_t size, SimpleMesh& mesh);
};

} // namespace topology

#endif // MESH_H
