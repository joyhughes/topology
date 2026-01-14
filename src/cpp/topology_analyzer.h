#ifndef TOPOLOGY_ANALYZER_H
#define TOPOLOGY_ANALYZER_H

#include <vector>
#include <string>
#include <memory>
#include <cstdint>

namespace topology {

// Represents a cycle (systole) in the mesh as a sequence of vertex indices
struct Cycle {
    std::vector<uint32_t> vertices;  // Vertex indices forming the cycle
    double length;                    // Total edge length of the cycle

    Cycle() : length(0.0) {}
    Cycle(std::vector<uint32_t> v, double l) : vertices(std::move(v)), length(l) {}
};

// Result of topological analysis
struct TopologyResult {
    int genus;                           // Topological genus (number of handles)
    int euler_characteristic;            // V - E + F
    int num_vertices;
    int num_edges;
    int num_faces;
    int num_boundary_loops;              // Number of boundary components
    int num_connected_components;        // Number of connected components
    bool is_closed;                      // True if mesh has no boundary
    bool is_orientable;                  // True if mesh is orientable
    std::vector<Cycle> systoles;         // Distinct noncontractible systoles
    std::string error_message;           // Error message if analysis failed
    bool success;

    TopologyResult() : genus(0), euler_characteristic(0), num_vertices(0),
                       num_edges(0), num_faces(0), num_boundary_loops(0),
                       num_connected_components(1), is_closed(true),
                       is_orientable(true), success(false) {}
};

// Main topology analyzer class
class TopologyAnalyzer {
public:
    TopologyAnalyzer();
    ~TopologyAnalyzer();

    // Load mesh from file data in memory
    bool loadFromSTL(const uint8_t* data, size_t size);
    bool loadFromPLY(const uint8_t* data, size_t size);
    bool loadFromOBJ(const uint8_t* data, size_t size);

    // Load mesh from file path (for testing)
    bool loadFromFile(const std::string& filepath);

    // Perform topological analysis
    TopologyResult analyze();

    // Get last error message
    std::string getLastError() const { return last_error_; }

    // Check if mesh is loaded
    bool hasMesh() const;

    // Generate test meshes
    static bool generateTorus(const std::string& filepath,
                              double major_radius = 2.0,
                              double minor_radius = 0.5,
                              int major_segments = 32,
                              int minor_segments = 16);

    static bool generateDoubleTorus(const std::string& filepath,
                                    double radius = 1.0,
                                    int segments = 24);

    static bool generateLopsidedTorus(const std::string& filepath,
                                      double major_radius = 2.0,
                                      double minor_radius1 = 0.3,
                                      double minor_radius2 = 0.7,
                                      int major_segments = 32,
                                      int minor_segments = 16);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::string last_error_;

    // Internal analysis methods
    int computeGenus();
    int computeEulerCharacteristic();
    int countBoundaryLoops();
    int countConnectedComponents();
    bool checkOrientability();
    std::vector<Cycle> findSystoles();

    // Helper to find shortest noncontractible cycle from a given vertex
    Cycle findShortestNoncontractibleCycle(uint32_t start_vertex);

    // Check if a cycle is contractible (bounds a disk)
    bool isContractible(const std::vector<uint32_t>& cycle);
};

} // namespace topology

#endif // TOPOLOGY_ANALYZER_H
