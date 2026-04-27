import { writable } from 'svelte/store';

export type EventType = 'task.created' | 'task.started' | 'task.completed' | 'task.failed' |
                        'worker.scaled_up' | 'worker.scaled_down' | 'retry.triggered' |
                        'alert.queue_backlog' | 'alert.worker_saturation';

export type Severity = 'info' | 'warning' | 'error' | 'critical';

export interface SystemEvent {
  id: string;
  type: EventType;
  severity: Severity;
  timestamp: number;
  message: string;
  metadata?: Record<string, any>;
}

function createEventsStore() {
  const { subscribe, update } = writable<SystemEvent[]>([]);

  return {
    subscribe,
    addEvent: (event: SystemEvent) => update(events =>
      [event, ...events].slice(0, 100)
    ),
    clear: () => update(() => [])
  };
}

export const eventsStore = createEventsStore();
