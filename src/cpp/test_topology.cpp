// Test program for topology analyzer
#include "topology_analyzer.h"
#include <iostream>
#include <iomanip>
#include <string>
#include <vector>

void printResult(const std::string& name, const topology::TopologyResult& result) {
    std::cout << "\n========================================" << std::endl;
    std::cout << "Mesh: " << name << std::endl;
    std::cout << "========================================" << std::endl;

    if (!result.success) {
        std::cout << "Analysis FAILED: " << result.error_message << std::endl;
        return;
    }

    std::cout << "Vertices:           " << result.num_vertices << std::endl;
    std::cout << "Edges:              " << result.num_edges << std::endl;
    std::cout << "Faces:              " << result.num_faces << std::endl;
    std::cout << "Euler Characteristic: " << result.euler_characteristic << std::endl;
    std::cout << "Boundary Loops:     " << result.num_boundary_loops << std::endl;
    std::cout << "Connected Components: " << result.num_connected_components << std::endl;
    std::cout << "Is Closed:          " << (result.is_closed ? "Yes" : "No") << std::endl;
    std::cout << "Is Orientable:      " << (result.is_orientable ? "Yes" : "No") << std::endl;
    std::cout << "----------------------------------------" << std::endl;
    std::cout << "GENUS:              " << result.genus << std::endl;
    std::cout << "----------------------------------------" << std::endl;

    if (result.systoles.empty()) {
        std::cout << "No noncontractible systoles found (genus 0 surface)" << std::endl;
    } else {
        std::cout << "Noncontractible Systoles (" << result.systoles.size() << " found):" << std::endl;
        for (size_t i = 0; i < result.systoles.size(); ++i) {
            std::cout << "  Systole " << (i + 1) << ": length = "
                      << std::fixed << std::setprecision(4) << result.systoles[i].length
                      << ", vertices = " << result.systoles[i].vertices.size() << std::endl;
        }
    }
}

int main(int argc, char* argv[]) {
    std::string mesh_dir = "./test-meshes";

    if (argc > 1) {
        mesh_dir = argv[1];
    }

    topology::TopologyAnalyzer analyzer;

    // Test files to analyze
    std::vector<std::string> test_files = {
        mesh_dir + "/torus.stl",
        mesh_dir + "/double_torus.stl",
        mesh_dir + "/lopsided_torus.stl",
        mesh_dir + "/teapot.stl"
    };

    std::cout << "Topology Analyzer Test Suite" << std::endl;
    std::cout << "============================\n" << std::endl;

    for (const auto& filepath : test_files) {
        if (analyzer.loadFromFile(filepath)) {
            topology::TopologyResult result = analyzer.analyze();
            printResult(filepath, result);
        } else {
            std::cout << "\nFailed to load: " << filepath << std::endl;
            std::cout << "Error: " << analyzer.getLastError() << std::endl;
        }
    }

    std::cout << "\n\nExpected Results:" << std::endl;
    std::cout << "- Torus: genus = 1" << std::endl;
    std::cout << "- Double Torus: genus = 2" << std::endl;
    std::cout << "- Lopsided Torus: genus = 1" << std::endl;
    std::cout << "- Teapot: genus = 0 (if closed) or check topology" << std::endl;

    return 0;
}
