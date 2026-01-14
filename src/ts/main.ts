import { TopologyModule, TopologyAnalyzerInstance, TopologyResult } from './types';

let module: TopologyModule | null = null;
let analyzer: TopologyAnalyzerInstance | null = null;

// DOM elements
const fileInput = document.getElementById('file-input') as HTMLInputElement;
const dropZone = document.getElementById('drop-zone') as HTMLDivElement;
const loadingIndicator = document.getElementById('loading') as HTMLDivElement;
const resultsSection = document.getElementById('results') as HTMLDivElement;
const errorSection = document.getElementById('error') as HTMLDivElement;
const errorMessage = document.getElementById('error-message') as HTMLParagraphElement;
const testMeshButtons = document.querySelectorAll('.test-mesh-btn');

// Result display elements
const genusValue = document.getElementById('genus-value') as HTMLSpanElement;
const eulerValue = document.getElementById('euler-value') as HTMLSpanElement;
const verticesValue = document.getElementById('vertices-value') as HTMLSpanElement;
const edgesValue = document.getElementById('edges-value') as HTMLSpanElement;
const facesValue = document.getElementById('faces-value') as HTMLSpanElement;
const boundaryValue = document.getElementById('boundary-value') as HTMLSpanElement;
const componentsValue = document.getElementById('components-value') as HTMLSpanElement;
const closedValue = document.getElementById('closed-value') as HTMLSpanElement;
const orientableValue = document.getElementById('orientable-value') as HTMLSpanElement;
const systolesList = document.getElementById('systoles-list') as HTMLDivElement;

async function initModule(): Promise<void> {
  try {
    showLoading('Initializing WebAssembly module...');
    // @ts-ignore - createTopologyModule is loaded from the WASM file
    module = await createTopologyModule();
    analyzer = new module!.TopologyAnalyzer();
    hideLoading();
    console.log('Topology module initialized successfully');
  } catch (error) {
    hideLoading();
    showError(`Failed to initialize module: ${error}`);
  }
}

function showLoading(message: string = 'Processing...'): void {
  loadingIndicator.querySelector('p')!.textContent = message;
  loadingIndicator.classList.remove('hidden');
  resultsSection.classList.add('hidden');
  errorSection.classList.add('hidden');
}

function hideLoading(): void {
  loadingIndicator.classList.add('hidden');
}

function showError(message: string): void {
  errorMessage.textContent = message;
  errorSection.classList.remove('hidden');
  resultsSection.classList.add('hidden');
}

function showResults(result: TopologyResult): void {
  genusValue.textContent = result.genus.toString();
  eulerValue.textContent = result.eulerCharacteristic.toString();
  verticesValue.textContent = result.numVertices.toLocaleString();
  edgesValue.textContent = result.numEdges.toLocaleString();
  facesValue.textContent = result.numFaces.toLocaleString();
  boundaryValue.textContent = result.numBoundaryLoops.toString();
  componentsValue.textContent = result.numConnectedComponents.toString();
  closedValue.textContent = result.isClosed ? 'Yes' : 'No';
  closedValue.className = result.isClosed ? 'value-yes' : 'value-no';
  orientableValue.textContent = result.isOrientable ? 'Yes' : 'No';
  orientableValue.className = result.isOrientable ? 'value-yes' : 'value-no';

  // Display systoles
  systolesList.innerHTML = '';
  if (result.systoles.length === 0) {
    const noSystoles = document.createElement('p');
    noSystoles.className = 'no-systoles';
    noSystoles.textContent = result.genus === 0
      ? 'No noncontractible cycles exist on a genus-0 surface.'
      : 'No systoles found.';
    systolesList.appendChild(noSystoles);
  } else {
    result.systoles.forEach((systole, index) => {
      const systoleDiv = document.createElement('div');
      systoleDiv.className = 'systole-item';
      systoleDiv.innerHTML = `
        <span class="systole-number">Systole ${index + 1}</span>
        <span class="systole-length">Length: ${systole.length.toFixed(4)}</span>
        <span class="systole-vertices">${systole.vertices.length} vertices</span>
      `;
      systolesList.appendChild(systoleDiv);
    });
  }

  resultsSection.classList.remove('hidden');
  errorSection.classList.add('hidden');
}

function getFileExtension(filename: string): string {
  return filename.split('.').pop()?.toLowerCase() || '';
}

async function processFile(file: File): Promise<void> {
  if (!module || !analyzer) {
    showError('Module not initialized. Please refresh the page.');
    return;
  }

  showLoading('Loading mesh file...');

  try {
    const arrayBuffer = await file.arrayBuffer();
    const data = new Uint8Array(arrayBuffer);
    // Convert to string for WASM (embind limitation)
    const dataStr = String.fromCharCode(...data);

    const ext = getFileExtension(file.name);
    let loaded = false;

    switch (ext) {
      case 'stl':
        loaded = analyzer.loadSTL(dataStr);
        break;
      case 'ply':
        loaded = analyzer.loadPLY(dataStr);
        break;
      case 'obj':
        loaded = analyzer.loadOBJ(dataStr);
        break;
      default:
        showError(`Unsupported file format: ${ext}. Please use STL, PLY, or OBJ.`);
        hideLoading();
        return;
    }

    if (!loaded) {
      showError(`Failed to load file: ${analyzer.getLastError()}`);
      hideLoading();
      return;
    }

    showLoading('Analyzing topology...');
    const result = analyzer.analyze();

    hideLoading();

    if (result.success) {
      showResults(result);
    } else {
      showError(`Analysis failed: ${result.errorMessage}`);
    }
  } catch (error) {
    hideLoading();
    showError(`Error processing file: ${error}`);
  }
}

async function loadTestMesh(meshName: string): Promise<void> {
  showLoading(`Loading ${meshName}...`);

  try {
    const response = await fetch(`/test-meshes/${meshName}`);
    if (!response.ok) {
      throw new Error(`HTTP error! status: ${response.status}`);
    }

    const blob = await response.blob();
    const file = new File([blob], meshName, { type: 'application/octet-stream' });
    await processFile(file);
  } catch (error) {
    hideLoading();
    showError(`Failed to load test mesh: ${error}`);
  }
}

// Event listeners
fileInput.addEventListener('change', async (e) => {
  const target = e.target as HTMLInputElement;
  if (target.files && target.files[0]) {
    await processFile(target.files[0]);
  }
});

dropZone.addEventListener('dragover', (e) => {
  e.preventDefault();
  dropZone.classList.add('drag-over');
});

dropZone.addEventListener('dragleave', () => {
  dropZone.classList.remove('drag-over');
});

dropZone.addEventListener('drop', async (e) => {
  e.preventDefault();
  dropZone.classList.remove('drag-over');

  const files = e.dataTransfer?.files;
  if (files && files[0]) {
    await processFile(files[0]);
  }
});

dropZone.addEventListener('click', () => {
  fileInput.click();
});

testMeshButtons.forEach((btn) => {
  btn.addEventListener('click', async () => {
    const meshName = btn.getAttribute('data-mesh');
    if (meshName) {
      await loadTestMesh(meshName);
    }
  });
});

// Initialize on page load
document.addEventListener('DOMContentLoaded', () => {
  initModule();
});
