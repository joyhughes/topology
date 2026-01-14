# Topology Analyzer - Claude Code Guidelines

## Project Overview

This is a web application for topological analysis of 3D meshes, computing genus and noncontractible systoles. Built with C++/CGAL compiled to WebAssembly via Emscripten, with a TypeScript frontend.

## Important File Policies

### Prompt.md
- **APPEND ONLY**: This file must only be appended to, never edited or modified in any other way
- Contains all prompts from the development conversation
- Must be committed to GitHub after each new prompt is added
- Format: Each prompt is numbered and dated, separated by `---`

## Build Instructions

```bash
# Source emscripten environment
source ~/emsdk/emsdk_env.sh

# Build the WASM module
cd build
emcmake cmake ..
emmake make

# Install npm dependencies and build frontend
npm install
npm run build

# Start development server
npm run dev
```

## Project Structure

```
topology/
├── src/
│   ├── cpp/           # C++ source files for topology algorithms
│   ├── ts/            # TypeScript frontend source
│   └── wasm/          # Emscripten bindings
├── test-meshes/       # Generated test meshes
├── public/            # Static assets
├── build/             # Build output
├── Prompt.md          # Conversation prompts (APPEND ONLY)
├── CLAUDE.md          # This file
└── CMakeLists.txt     # CMake build configuration
```

## Key Algorithms

1. **Genus Computation**: Uses Euler characteristic (V - E + F = 2 - 2g for closed surfaces)
2. **Systole Computation**: Finds shortest noncontractible cycles using graph algorithms on the mesh dual

## Dependencies

- CGAL 5.6.1 (installed via Homebrew)
- Emscripten (emsdk at ~/emsdk)
- Node.js/npm for TypeScript build
