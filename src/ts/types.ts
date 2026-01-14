// Types for the topology analyzer

export interface Cycle {
  vertices: number[];
  length: number;
}

export interface TopologyResult {
  success: boolean;
  genus: number;
  eulerCharacteristic: number;
  numVertices: number;
  numEdges: number;
  numFaces: number;
  numBoundaryLoops: number;
  numConnectedComponents: number;
  isClosed: boolean;
  isOrientable: boolean;
  systoles: Cycle[];
  errorMessage: string;
}

export interface TopologyAnalyzerInstance {
  loadSTL(data: string): boolean;
  loadPLY(data: string): boolean;
  loadOBJ(data: string): boolean;
  analyze(): TopologyResult;
  getLastError(): string;
  hasMesh(): boolean;
  delete(): void;
}

export interface TopologyModule {
  TopologyAnalyzer: new () => TopologyAnalyzerInstance;
}

declare global {
  function createTopologyModule(): Promise<TopologyModule>;
}
