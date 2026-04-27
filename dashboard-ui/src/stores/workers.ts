import { writable } from 'svelte/store';

export type WorkerState = 'idle' | 'busy' | 'overloaded' | 'scaling';

export interface Worker {
  id: string;
  state: WorkerState;
  currentTaskId?: string;
  cpuUsage: number;
  memoryUsage: number;
  load: number;
  taskHistory: string[];
  startedAt: number;
}

function createWorkersStore() {
  const { subscribe, set, update } = writable<Map<string, Worker>>(new Map());

  return {
    subscribe,
    addWorker: (worker: Worker) => update(workers => {
      workers.set(worker.id, worker);
      return new Map(workers);
    }),
    updateWorker: (id: string, updates: Partial<Worker>) => update(workers => {
      const worker = workers.get(id);
      if (worker) {
        workers.set(id, { ...worker, ...updates });
      }
      return new Map(workers);
    }),
    removeWorker: (id: string) => update(workers => {
      workers.delete(id);
      return new Map(workers);
    }),
    reset: () => set(new Map())
  };
}

export const workersStore = createWorkersStore();
