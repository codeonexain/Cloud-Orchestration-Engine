import { writable } from 'svelte/store';

export type TaskStatus = 'queued' | 'running' | 'completed' | 'failed';

export interface Task {
  id: string;
  type: 'batch' | 'realtime' | 'system';
  priority: number;
  status: TaskStatus;
  workerId?: string;
  createdAt: number;
  startedAt?: number;
  completedAt?: number;
  retryCount: number;
  executionTime?: number;
  error?: string;
}

function createTasksStore() {
  const { subscribe, set, update } = writable<Map<string, Task>>(new Map());

  return {
    subscribe,
    addTask: (task: Task) => update(tasks => {
      tasks.set(task.id, task);
      return new Map(tasks);
    }),
    updateTask: (id: string, updates: Partial<Task>) => update(tasks => {
      const task = tasks.get(id);
      if (task) {
        tasks.set(id, { ...task, ...updates });
      }
      return new Map(tasks);
    }),
    removeTask: (id: string) => update(tasks => {
      tasks.delete(id);
      return new Map(tasks);
    }),
    reset: () => set(new Map())
  };
}

export const tasksStore = createTasksStore();
