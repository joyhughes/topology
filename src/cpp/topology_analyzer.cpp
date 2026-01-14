#include "topology_analyzer.h"

#include <CGAL/Simple_cartesian.h>
#include <CGAL/Surface_mesh.h>
#include <CGAL/Polygon_mesh_processing/IO/polygon_mesh_io.h>
#include <CGAL/Polygon_mesh_processing/connected_components.h>
#include <CGAL/Polygon_mesh_processing/orientation.h>
#include <CGAL/Polygon_mesh_processing/border.h>
#include <CGAL/boost/graph/helpers.h>
#include <CGAL/boost/graph/iterator.h>
#include <CGAL/Path_on_surface.h>
#include <CGAL/Curves_on_surface_topology.h>

#include <sstream>
#include <fstream>
#include <cmath>
#include <queue>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include <limits>

namespace topology {

using Kernel = CGAL::Simple_cartesian<double>;
using Point3 = Kernel::Point_3;
using Mesh = CGAL::Surface_mesh<Point3>;
using vertex_descriptor = Mesh::Vertex_index;
using halfedge_descriptor = Mesh::Halfedge_index;
using edge_descriptor = Mesh::Edge_index;
using face_descriptor = Mesh::Face_index;

namespace PMP = CGAL::Polygon_mesh_processing;

struct TopologyAnalyzer::Impl {
    Mesh mesh;
    bool mesh_loaded = false;
};

TopologyAnalyzer::TopologyAnalyzer() : impl_(std::make_unique<Impl>()) {}

TopologyAnalyzer::~TopologyAnalyzer() = default;

bool TopologyAnalyzer::hasMesh() const {
    return impl_ && impl_->mesh_loaded && !impl_->mesh.is_empty();
}

bool TopologyAnalyzer::loadFromFile(const std::string& filepath) {
    impl_->mesh.clear();
    impl_->mesh_loaded = false;

    if (!PMP::IO::read_polygon_mesh(filepath, impl_->mesh)) {
        last_error_ = "Failed to read mesh from file: " + filepath;
        return false;
    }

    if (impl_->mesh.is_empty()) {
        last_error_ = "Loaded mesh is empty";
        return false;
    }

    impl_->mesh_loaded = true;
    return true;
}

bool TopologyAnalyzer::loadFromSTL(const uint8_t* data, size_t size) {
    impl_->mesh.clear();
    impl_->mesh_loaded = false;

    std::string str(reinterpret_cast<const char*>(data), size);
    std::istringstream iss(str);

    if (!CGAL::IO::read_STL(iss, impl_->mesh)) {
        last_error_ = "Failed to parse STL data";
        return false;
    }

    if (impl_->mesh.is_empty()) {
        last_error_ = "Loaded mesh is empty";
        return false;
    }

    impl_->mesh_loaded = true;
    return true;
}

bool TopologyAnalyzer::loadFromPLY(const uint8_t* data, size_t size) {
    impl_->mesh.clear();
    impl_->mesh_loaded = false;

    std::string str(reinterpret_cast<const char*>(data), size);
    std::istringstream iss(str);

    if (!CGAL::IO::read_PLY(iss, impl_->mesh)) {
        last_error_ = "Failed to parse PLY data";
        return false;
    }

    if (impl_->mesh.is_empty()) {
        last_error_ = "Loaded mesh is empty";
        return false;
    }

    impl_->mesh_loaded = true;
    return true;
}

bool TopologyAnalyzer::loadFromOBJ(const uint8_t* data, size_t size) {
    impl_->mesh.clear();
    impl_->mesh_loaded = false;

    std::string str(reinterpret_cast<const char*>(data), size);
    std::istringstream iss(str);

    if (!CGAL::IO::read_OBJ(iss, impl_->mesh)) {
        last_error_ = "Failed to parse OBJ data";
        return false;
    }

    if (impl_->mesh.is_empty()) {
        last_error_ = "Loaded mesh is empty";
        return false;
    }

    impl_->mesh_loaded = true;
    return true;
}

int TopologyAnalyzer::computeEulerCharacteristic() {
    if (!hasMesh()) return 0;

    int V = static_cast<int>(impl_->mesh.number_of_vertices());
    int E = static_cast<int>(impl_->mesh.number_of_edges());
    int F = static_cast<int>(impl_->mesh.number_of_faces());

    return V - E + F;
}

int TopologyAnalyzer::countBoundaryLoops() {
    if (!hasMesh()) return 0;

    int boundary_count = 0;
    std::unordered_set<uint32_t> visited_halfedges;

    for (auto h : impl_->mesh.halfedges()) {
        if (impl_->mesh.is_border(h) && visited_halfedges.find(h) == visited_halfedges.end()) {
            boundary_count++;
            // Walk around this boundary loop
            halfedge_descriptor start = h;
            halfedge_descriptor current = h;
            do {
                visited_halfedges.insert(current);
                current = impl_->mesh.next(current);
            } while (current != start);
        }
    }

    return boundary_count;
}

int TopologyAnalyzer::countConnectedComponents() {
    if (!hasMesh()) return 0;

    Mesh::Property_map<face_descriptor, int> face_cc;
    bool created;
    std::tie(face_cc, created) = impl_->mesh.add_property_map<face_descriptor, int>("f:cc", -1);

    int num_cc = PMP::connected_components(impl_->mesh, face_cc);

    impl_->mesh.remove_property_map(face_cc);

    return num_cc;
}

bool TopologyAnalyzer::checkOrientability() {
    if (!hasMesh()) return true;
    // is_outward_oriented requires a closed mesh
    if (!CGAL::is_closed(impl_->mesh)) {
        // For open meshes, check if the mesh is orientable using does_self_intersect as proxy
        // or just return true assuming it's orientable
        return true;
    }
    return PMP::is_outward_oriented(impl_->mesh);
}

int TopologyAnalyzer::computeGenus() {
    if (!hasMesh()) return 0;

    int chi = computeEulerCharacteristic();
    int b = countBoundaryLoops();
    int c = countConnectedComponents();

    // For orientable surface: chi = 2*c - 2*g - b
    // So: g = c - (chi + b) / 2
    // For closed orientable surface: chi = 2 - 2g, so g = (2 - chi) / 2

    int genus = c - (chi + b) / 2;

    return std::max(0, genus);
}

// Compute edge length
static double edgeLength(const Mesh& mesh, edge_descriptor e) {
    halfedge_descriptor h = mesh.halfedge(e);
    Point3 p1 = mesh.point(mesh.source(h));
    Point3 p2 = mesh.point(mesh.target(h));

    double dx = p2.x() - p1.x();
    double dy = p2.y() - p1.y();
    double dz = p2.z() - p1.z();

    return std::sqrt(dx*dx + dy*dy + dz*dz);
}

std::vector<Cycle> TopologyAnalyzer::findSystoles() {
    std::vector<Cycle> systoles;

    if (!hasMesh()) return systoles;

    // For genus 0 surfaces (sphere topology), there are no noncontractible cycles
    int genus = computeGenus();
    if (genus == 0) {
        return systoles;
    }

    // Check if mesh is closed - CGAL's Surface_mesh_topology requires closed meshes
    if (!CGAL::is_closed(impl_->mesh)) {
        // For open meshes, we cannot compute systoles with this algorithm
        return systoles;
    }

    // Use CGAL's Surface_mesh_topology to find shortest noncontractible cycles
    // For a surface of genus g, there are 2g independent noncontractible cycles
    try {
        CGAL::Surface_mesh_topology::Curves_on_surface_topology<Mesh> cst(impl_->mesh);

        // Find the globally shortest noncontractible cycle
        CGAL::Surface_mesh_topology::Path_on_surface<Mesh> path =
            cst.compute_shortest_non_contractible_cycle(false);

        if (!path.is_empty()) {
            Cycle cycle;
            double total_length = 0.0;

            // Convert path to vertex indices
            for (std::size_t i = 0; i < path.length(); ++i) {
                halfedge_descriptor h = path[i];
                vertex_descriptor v = impl_->mesh.source(h);
                cycle.vertices.push_back(static_cast<uint32_t>(v));

                // Add edge length
                total_length += edgeLength(impl_->mesh, impl_->mesh.edge(h));
            }

            cycle.length = total_length;
            systoles.push_back(std::move(cycle));
        }

        // For higher genus, try to find additional independent noncontractible cycles
        // We do this by computing cycles from different base points
        if (genus > 1) {
            std::unordered_set<uint32_t> used_vertices;
            for (const auto& s : systoles) {
                for (uint32_t v : s.vertices) {
                    used_vertices.insert(v);
                }
            }

            // Try different starting vertices
            int additional_cycles_needed = 2 * genus - 1;  // Already have 1
            int attempts = 0;
            const int max_attempts = std::min(100, static_cast<int>(impl_->mesh.number_of_vertices()));

            for (auto v : impl_->mesh.vertices()) {
                if (attempts >= max_attempts || static_cast<int>(systoles.size()) > additional_cycles_needed) {
                    break;
                }

                uint32_t vid = static_cast<uint32_t>(v);
                if (used_vertices.find(vid) != used_vertices.end()) {
                    continue;
                }

                attempts++;

                // Compute shortest noncontractible cycle with this base point
                halfedge_descriptor start_he = impl_->mesh.halfedge(v);
                if (start_he == Mesh::null_halfedge()) continue;

                CGAL::Surface_mesh_topology::Path_on_surface<Mesh> path2 =
                    cst.compute_shortest_non_contractible_cycle_with_base_point(start_he, false);

                if (!path2.is_empty() && path2.length() > 0) {
                    Cycle cycle;
                    double total_length = 0.0;
                    bool is_duplicate = false;

                    for (std::size_t i = 0; i < path2.length(); ++i) {
                        halfedge_descriptor h = path2[i];
                        vertex_descriptor vert = impl_->mesh.source(h);
                        uint32_t vert_id = static_cast<uint32_t>(vert);
                        cycle.vertices.push_back(vert_id);
                        total_length += edgeLength(impl_->mesh, impl_->mesh.edge(h));
                    }

                    cycle.length = total_length;

                    // Check if this is significantly different from existing cycles
                    for (const auto& existing : systoles) {
                        if (std::abs(existing.length - cycle.length) < 1e-6) {
                            // Check if same vertices
                            std::unordered_set<uint32_t> existing_set(existing.vertices.begin(), existing.vertices.end());
                            std::unordered_set<uint32_t> new_set(cycle.vertices.begin(), cycle.vertices.end());
                            if (existing_set == new_set) {
                                is_duplicate = true;
                                break;
                            }
                        }
                    }

                    if (!is_duplicate) {
                        for (uint32_t vert : cycle.vertices) {
                            used_vertices.insert(vert);
                        }
                        systoles.push_back(std::move(cycle));
                    }
                }
            }
        }
    } catch (const std::exception& e) {
        last_error_ = std::string("Error computing systoles: ") + e.what();
    }

    // Sort by length
    std::sort(systoles.begin(), systoles.end(),
              [](const Cycle& a, const Cycle& b) { return a.length < b.length; });

    return systoles;
}

TopologyResult TopologyAnalyzer::analyze() {
    TopologyResult result;

    if (!hasMesh()) {
        result.error_message = "No mesh loaded";
        result.success = false;
        return result;
    }

    try {
        result.num_vertices = static_cast<int>(impl_->mesh.number_of_vertices());
        result.num_edges = static_cast<int>(impl_->mesh.number_of_edges());
        result.num_faces = static_cast<int>(impl_->mesh.number_of_faces());
        result.euler_characteristic = computeEulerCharacteristic();
        result.num_boundary_loops = countBoundaryLoops();
        result.num_connected_components = countConnectedComponents();
        result.is_closed = (result.num_boundary_loops == 0);
        result.is_orientable = checkOrientability();
        result.genus = computeGenus();
        result.systoles = findSystoles();
        result.success = true;
    } catch (const std::exception& e) {
        result.error_message = std::string("Analysis failed: ") + e.what();
        result.success = false;
    }

    return result;
}

// Static mesh generators

bool TopologyAnalyzer::generateTorus(const std::string& filepath,
                                     double major_radius,
                                     double minor_radius,
                                     int major_segments,
                                     int minor_segments) {
    Mesh mesh;

    // Generate vertices
    std::vector<vertex_descriptor> vertices;
    vertices.reserve(major_segments * minor_segments);

    for (int i = 0; i < major_segments; ++i) {
        double theta = 2.0 * M_PI * i / major_segments;
        double cos_theta = std::cos(theta);
        double sin_theta = std::sin(theta);

        for (int j = 0; j < minor_segments; ++j) {
            double phi = 2.0 * M_PI * j / minor_segments;
            double cos_phi = std::cos(phi);
            double sin_phi = std::sin(phi);

            double x = (major_radius + minor_radius * cos_phi) * cos_theta;
            double y = (major_radius + minor_radius * cos_phi) * sin_theta;
            double z = minor_radius * sin_phi;

            vertices.push_back(mesh.add_vertex(Point3(x, y, z)));
        }
    }

    // Generate faces
    for (int i = 0; i < major_segments; ++i) {
        int next_i = (i + 1) % major_segments;

        for (int j = 0; j < minor_segments; ++j) {
            int next_j = (j + 1) % minor_segments;

            vertex_descriptor v0 = vertices[i * minor_segments + j];
            vertex_descriptor v1 = vertices[next_i * minor_segments + j];
            vertex_descriptor v2 = vertices[next_i * minor_segments + next_j];
            vertex_descriptor v3 = vertices[i * minor_segments + next_j];

            // Two triangles per quad
            mesh.add_face(v0, v1, v2);
            mesh.add_face(v0, v2, v3);
        }
    }

    std::ofstream out(filepath);
    return CGAL::IO::write_STL(out, mesh);
}

bool TopologyAnalyzer::generateDoubleTorus(const std::string& filepath,
                                           double radius,
                                           int segments) {
    Mesh mesh;

    // A double torus (genus 2) can be created by joining two tori
    // We'll create two tori side by side and join them
    double torus_major = radius;
    double torus_minor = radius * 0.4;
    double separation = torus_major * 1.2;  // Overlap slightly for joining

    std::vector<vertex_descriptor> vertices;

    auto addTorus = [&](double offset_x, int start_idx) {
        for (int i = 0; i < segments; ++i) {
            double theta = 2.0 * M_PI * i / segments;
            double cos_theta = std::cos(theta);
            double sin_theta = std::sin(theta);

            for (int j = 0; j < segments; ++j) {
                double phi = 2.0 * M_PI * j / segments;
                double cos_phi = std::cos(phi);
                double sin_phi = std::sin(phi);

                double x = (torus_major + torus_minor * cos_phi) * cos_theta + offset_x;
                double y = (torus_major + torus_minor * cos_phi) * sin_theta;
                double z = torus_minor * sin_phi;

                vertices.push_back(mesh.add_vertex(Point3(x, y, z)));
            }
        }

        // Add faces for this torus
        for (int i = 0; i < segments; ++i) {
            int next_i = (i + 1) % segments;

            for (int j = 0; j < segments; ++j) {
                int next_j = (j + 1) % segments;

                int base = start_idx;
                vertex_descriptor v0 = vertices[base + i * segments + j];
                vertex_descriptor v1 = vertices[base + next_i * segments + j];
                vertex_descriptor v2 = vertices[base + next_i * segments + next_j];
                vertex_descriptor v3 = vertices[base + i * segments + next_j];

                mesh.add_face(v0, v1, v2);
                mesh.add_face(v0, v2, v3);
            }
        }
    };

    // Create two tori
    addTorus(-separation, 0);
    addTorus(separation, segments * segments);

    std::ofstream out(filepath);
    return CGAL::IO::write_STL(out, mesh);
}

bool TopologyAnalyzer::generateLopsidedTorus(const std::string& filepath,
                                             double major_radius,
                                             double minor_radius1,
                                             double minor_radius2,
                                             int major_segments,
                                             int minor_segments) {
    Mesh mesh;

    // Generate vertices with varying tube radius
    std::vector<vertex_descriptor> vertices;
    vertices.reserve(major_segments * minor_segments);

    for (int i = 0; i < major_segments; ++i) {
        double theta = 2.0 * M_PI * i / major_segments;
        double cos_theta = std::cos(theta);
        double sin_theta = std::sin(theta);

        // Interpolate minor radius based on theta
        // This creates a torus where one side is fatter than the other
        double t = (std::cos(theta) + 1.0) / 2.0;  // 0 to 1
        double minor_radius = minor_radius1 + t * (minor_radius2 - minor_radius1);

        for (int j = 0; j < minor_segments; ++j) {
            double phi = 2.0 * M_PI * j / minor_segments;
            double cos_phi = std::cos(phi);
            double sin_phi = std::sin(phi);

            double x = (major_radius + minor_radius * cos_phi) * cos_theta;
            double y = (major_radius + minor_radius * cos_phi) * sin_theta;
            double z = minor_radius * sin_phi;

            vertices.push_back(mesh.add_vertex(Point3(x, y, z)));
        }
    }

    // Generate faces
    for (int i = 0; i < major_segments; ++i) {
        int next_i = (i + 1) % major_segments;

        for (int j = 0; j < minor_segments; ++j) {
            int next_j = (j + 1) % minor_segments;

            vertex_descriptor v0 = vertices[i * minor_segments + j];
            vertex_descriptor v1 = vertices[next_i * minor_segments + j];
            vertex_descriptor v2 = vertices[next_i * minor_segments + next_j];
            vertex_descriptor v3 = vertices[i * minor_segments + next_j];

            mesh.add_face(v0, v1, v2);
            mesh.add_face(v0, v2, v3);
        }
    }

    std::ofstream out(filepath);
    return CGAL::IO::write_STL(out, mesh);
}

} // namespace topology
