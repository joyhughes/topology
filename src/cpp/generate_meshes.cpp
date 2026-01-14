// Command-line tool for generating test meshes
#include "topology_analyzer.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    std::string output_dir = "./test-meshes";

    if (argc > 1) {
        output_dir = argv[1];
    }

    std::cout << "Generating test meshes in: " << output_dir << std::endl;

    // Generate standard torus (genus 1)
    std::string torus_path = output_dir + "/torus.stl";
    if (topology::TopologyAnalyzer::generateTorus(torus_path, 2.0, 0.5, 48, 24)) {
        std::cout << "Generated: " << torus_path << std::endl;
    } else {
        std::cerr << "Failed to generate torus" << std::endl;
    }

    // Generate double torus (genus 2)
    std::string double_torus_path = output_dir + "/double_torus.stl";
    if (topology::TopologyAnalyzer::generateDoubleTorus(double_torus_path, 1.5, 32)) {
        std::cout << "Generated: " << double_torus_path << std::endl;
    } else {
        std::cerr << "Failed to generate double torus" << std::endl;
    }

    // Generate lopsided torus (genus 1, asymmetric)
    std::string lopsided_path = output_dir + "/lopsided_torus.stl";
    if (topology::TopologyAnalyzer::generateLopsidedTorus(lopsided_path, 2.0, 0.3, 0.8, 48, 24)) {
        std::cout << "Generated: " << lopsided_path << std::endl;
    } else {
        std::cerr << "Failed to generate lopsided torus" << std::endl;
    }

    std::cout << "Mesh generation complete!" << std::endl;
    return 0;
}
