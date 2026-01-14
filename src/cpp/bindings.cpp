#ifdef __EMSCRIPTEN__

#include "topology_analyzer.h"
#include <emscripten/bind.h>
#include <emscripten/val.h>

using namespace emscripten;
using namespace topology;

// Wrapper class to handle JavaScript interactions
class TopologyAnalyzerJS {
public:
    TopologyAnalyzerJS() : analyzer_() {}

    bool loadSTL(const std::string& data) {
        return analyzer_.loadFromSTL(
            reinterpret_cast<const uint8_t*>(data.data()),
            data.size()
        );
    }

    bool loadPLY(const std::string& data) {
        return analyzer_.loadFromPLY(
            reinterpret_cast<const uint8_t*>(data.data()),
            data.size()
        );
    }

    bool loadOBJ(const std::string& data) {
        return analyzer_.loadFromOBJ(
            reinterpret_cast<const uint8_t*>(data.data()),
            data.size()
        );
    }

    val analyze() {
        TopologyResult result = analyzer_.analyze();

        val obj = val::object();
        obj.set("success", result.success);
        obj.set("genus", result.genus);
        obj.set("eulerCharacteristic", result.euler_characteristic);
        obj.set("numVertices", result.num_vertices);
        obj.set("numEdges", result.num_edges);
        obj.set("numFaces", result.num_faces);
        obj.set("numBoundaryLoops", result.num_boundary_loops);
        obj.set("numConnectedComponents", result.num_connected_components);
        obj.set("isClosed", result.is_closed);
        obj.set("isOrientable", result.is_orientable);
        obj.set("errorMessage", result.error_message);

        // Convert systoles to JavaScript array
        val systoles = val::array();
        for (size_t i = 0; i < result.systoles.size(); ++i) {
            val cycle = val::object();
            cycle.set("length", result.systoles[i].length);

            val vertices = val::array();
            for (size_t j = 0; j < result.systoles[i].vertices.size(); ++j) {
                vertices.call<void>("push", result.systoles[i].vertices[j]);
            }
            cycle.set("vertices", vertices);

            systoles.call<void>("push", cycle);
        }
        obj.set("systoles", systoles);

        return obj;
    }

    std::string getLastError() const {
        return analyzer_.getLastError();
    }

    bool hasMesh() const {
        return analyzer_.hasMesh();
    }

private:
    TopologyAnalyzer analyzer_;
};

EMSCRIPTEN_BINDINGS(topology_module) {
    class_<TopologyAnalyzerJS>("TopologyAnalyzer")
        .constructor<>()
        .function("loadSTL", &TopologyAnalyzerJS::loadSTL)
        .function("loadPLY", &TopologyAnalyzerJS::loadPLY)
        .function("loadOBJ", &TopologyAnalyzerJS::loadOBJ)
        .function("analyze", &TopologyAnalyzerJS::analyze)
        .function("getLastError", &TopologyAnalyzerJS::getLastError)
        .function("hasMesh", &TopologyAnalyzerJS::hasMesh);
}

#endif // __EMSCRIPTEN__
