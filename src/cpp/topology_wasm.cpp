// WASM-specific topology analyzer (doesn't depend on CGAL for basic operations)

#ifdef __EMSCRIPTEN__

#include "mesh.h"
#include <emscripten/bind.h>
#include <emscripten/val.h>
#include <vector>
#include <queue>
#include <limits>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

using namespace emscripten;
using namespace topology;

struct SystoleResult {
    std::vector<uint32_t> vertices;
    double length;
};

// Find shortest noncontractible cycle using tree-cotree decomposition
// This is a simplified algorithm for WASM
class SystoleFinder {
public:
    SystoleFinder(const SimpleMesh& mesh) : mesh_(mesh) {}

    std::vector<SystoleResult> findSystoles(int maxSystoles = 10) {
        std::vector<SystoleResult> results;

        if (!mesh_.isClosed()) {
            // Can't find systoles on open meshes
            return results;
        }

        // For a closed surface, find shortest noncontractible cycles
        // Using a simplified approach: for each vertex, find shortest cycle through it
        // and check if it's noncontractible

        auto edges = mesh_.getEdges();
        buildGraph();

        // Compute genus to know how many systoles to expect
        int V = static_cast<int>(mesh_.vertices.size());
        int E = static_cast<int>(edges.size());
        int F = static_cast<int>(mesh_.faces.size());
        int chi = V - E + F;
        int genus = (2 - chi) / 2;

        if (genus == 0) {
            return results;  // Sphere topology, no noncontractible cycles
        }

        // Find spanning tree
        std::unordered_set<Edge, EdgeHash> tree_edges;
        buildSpanningTree(tree_edges);

        // Cotree edges are those not in the tree
        std::vector<Edge> cotree_edges;
        for (const auto& e : edges) {
            if (tree_edges.find(e) == tree_edges.end()) {
                cotree_edges.push_back(e);
            }
        }

        // For each cotree edge, adding it to the tree creates a fundamental cycle
        // Find the shortest such cycles
        std::vector<SystoleResult> candidates;

        for (const auto& e : cotree_edges) {
            auto cycle = findFundamentalCycle(e, tree_edges);
            if (!cycle.empty()) {
                SystoleResult result;
                result.vertices = cycle;
                result.length = computeCycleLength(cycle);
                candidates.push_back(result);
            }
        }

        // Sort by length and take distinct ones
        std::sort(candidates.begin(), candidates.end(),
                  [](const SystoleResult& a, const SystoleResult& b) {
                      return a.length < b.length;
                  });

        // Take up to maxSystoles distinct cycles
        for (const auto& c : candidates) {
            if (static_cast<int>(results.size()) >= maxSystoles) break;

            // Check if this is distinct from existing results
            bool isDuplicate = false;
            for (const auto& existing : results) {
                if (std::abs(existing.length - c.length) < 1e-6) {
                    // Same length, check vertices
                    std::unordered_set<uint32_t> s1(existing.vertices.begin(), existing.vertices.end());
                    std::unordered_set<uint32_t> s2(c.vertices.begin(), c.vertices.end());
                    if (s1 == s2) {
                        isDuplicate = true;
                        break;
                    }
                }
            }

            if (!isDuplicate) {
                results.push_back(c);
            }
        }

        return results;
    }

private:
    const SimpleMesh& mesh_;
    std::unordered_map<uint32_t, std::vector<std::pair<uint32_t, double>>> adj_;

    void buildGraph() {
        adj_.clear();
        auto edges = mesh_.getEdges();
        for (const auto& e : edges) {
            double len = mesh_.edgeLength(e);
            adj_[e.v0].push_back({e.v1, len});
            adj_[e.v1].push_back({e.v0, len});
        }
    }

    void buildSpanningTree(std::unordered_set<Edge, EdgeHash>& tree_edges) {
        if (mesh_.vertices.empty()) return;

        std::unordered_set<uint32_t> visited;
        std::queue<uint32_t> q;
        q.push(0);
        visited.insert(0);

        while (!q.empty()) {
            uint32_t v = q.front();
            q.pop();

            for (const auto& [neighbor, _] : adj_[v]) {
                if (visited.find(neighbor) == visited.end()) {
                    visited.insert(neighbor);
                    tree_edges.insert(Edge(v, neighbor));
                    q.push(neighbor);
                }
            }
        }
    }

    std::vector<uint32_t> findFundamentalCycle(const Edge& cotree_edge,
                                                const std::unordered_set<Edge, EdgeHash>& tree_edges) {
        // Find path from cotree_edge.v0 to cotree_edge.v1 using only tree edges
        std::unordered_map<uint32_t, uint32_t> parent;
        std::queue<uint32_t> q;
        q.push(cotree_edge.v0);
        parent[cotree_edge.v0] = cotree_edge.v0;

        while (!q.empty()) {
            uint32_t v = q.front();
            q.pop();

            if (v == cotree_edge.v1) break;

            for (const auto& [neighbor, _] : adj_[v]) {
                if (parent.find(neighbor) == parent.end()) {
                    Edge e(v, neighbor);
                    if (tree_edges.find(e) != tree_edges.end()) {
                        parent[neighbor] = v;
                        q.push(neighbor);
                    }
                }
            }
        }

        // Reconstruct path
        std::vector<uint32_t> cycle;
        if (parent.find(cotree_edge.v1) != parent.end()) {
            uint32_t v = cotree_edge.v1;
            while (v != cotree_edge.v0) {
                cycle.push_back(v);
                v = parent[v];
            }
            cycle.push_back(cotree_edge.v0);
        }

        return cycle;
    }

    double computeCycleLength(const std::vector<uint32_t>& cycle) {
        double length = 0.0;
        for (size_t i = 0; i < cycle.size(); ++i) {
            uint32_t v0 = cycle[i];
            uint32_t v1 = cycle[(i + 1) % cycle.size()];
            length += mesh_.edgeLength(Edge(v0, v1));
        }
        return length;
    }
};

// Main analyzer class for WASM
class TopologyAnalyzerWasm {
public:
    TopologyAnalyzerWasm() {}

    bool loadSTL(const std::string& data) {
        return MeshParser::parseSTL(
            reinterpret_cast<const uint8_t*>(data.data()),
            data.size(),
            mesh_
        );
    }

    bool loadPLY(const std::string& data) {
        return MeshParser::parsePLY(
            reinterpret_cast<const uint8_t*>(data.data()),
            data.size(),
            mesh_
        );
    }

    bool loadOBJ(const std::string& data) {
        return MeshParser::parseOBJ(
            reinterpret_cast<const uint8_t*>(data.data()),
            data.size(),
            mesh_
        );
    }

    val analyze() {
        val result = val::object();

        if (mesh_.isEmpty()) {
            result.set("success", false);
            result.set("errorMessage", "No mesh loaded");
            return result;
        }

        int V = static_cast<int>(mesh_.vertices.size());
        int E = static_cast<int>(mesh_.countEdges());
        int F = static_cast<int>(mesh_.faces.size());
        int chi = V - E + F;
        int boundary_loops = mesh_.countBoundaryLoops();
        int components = mesh_.countConnectedComponents();
        bool is_closed = mesh_.isClosed();

        // Genus calculation: chi = 2*c - 2*g - b
        // g = c - (chi + b) / 2
        int genus = components - (chi + boundary_loops) / 2;
        genus = std::max(0, genus);

        result.set("success", true);
        result.set("genus", genus);
        result.set("eulerCharacteristic", chi);
        result.set("numVertices", V);
        result.set("numEdges", E);
        result.set("numFaces", F);
        result.set("numBoundaryLoops", boundary_loops);
        result.set("numConnectedComponents", components);
        result.set("isClosed", is_closed);
        result.set("isOrientable", true);  // Assume orientable for now
        result.set("errorMessage", std::string(""));

        // Find systoles
        val systoles = val::array();
        if (genus > 0 && is_closed) {
            SystoleFinder finder(mesh_);
            auto found_systoles = finder.findSystoles(2 * genus);

            for (const auto& s : found_systoles) {
                val cycle = val::object();
                cycle.set("length", s.length);

                val vertices = val::array();
                for (size_t i = 0; i < s.vertices.size(); ++i) {
                    vertices.call<void>("push", s.vertices[i]);
                }
                cycle.set("vertices", vertices);

                systoles.call<void>("push", cycle);
            }
        }
        result.set("systoles", systoles);

        return result;
    }

    bool hasMesh() const {
        return !mesh_.isEmpty();
    }

    std::string getLastError() const {
        return last_error_;
    }

private:
    SimpleMesh mesh_;
    std::string last_error_;
};

EMSCRIPTEN_BINDINGS(topology_module) {
    class_<TopologyAnalyzerWasm>("TopologyAnalyzer")
        .constructor<>()
        .function("loadSTL", &TopologyAnalyzerWasm::loadSTL)
        .function("loadPLY", &TopologyAnalyzerWasm::loadPLY)
        .function("loadOBJ", &TopologyAnalyzerWasm::loadOBJ)
        .function("analyze", &TopologyAnalyzerWasm::analyze)
        .function("getLastError", &TopologyAnalyzerWasm::getLastError)
        .function("hasMesh", &TopologyAnalyzerWasm::hasMesh);
}

#endif // __EMSCRIPTEN__
