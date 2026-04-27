import { writable } from 'svelte/store';

export interface MetricPoint {
  timestamp: number;
  value: number;
}

export interface Metrics {
  throughput: MetricPoint[];
  queueDepth: MetricPoint[];
  workerUtilization: { idle: number; busy: number; overloaded: number }[];
  latencyDistribution: number[];
}

function createMetricsStore() {
  const initialMetrics: Metrics = {
    throughput: [],
    queueDepth: [],
    workerUtilization: [],
    latencyDistribution: []
  };

  const { subscribe, update } = writable<Metrics>(initialMetrics);

  return {
    subscribe,
    addThroughput: (value: number) => update(m => ({
      ...m,
      throughput: [...m.throughput.slice(-60), { timestamp: Date.now(), value }]
    })),
    addQueueDepth: (value: number) => update(m => ({
      ...m,
      queueDepth: [...m.queueDepth.slice(-60), { timestamp: Date.now(), value }]
    })),
    addWorkerUtilization: (idle: number, busy: number, overloaded: number) => update(m => ({
      ...m,
      workerUtilization: [...m.workerUtilization.slice(-60), { idle, busy, overloaded }]
    })),
    updateLatency: (distribution: number[]) => update(m => ({
      ...m,
      latencyDistribution: distribution
    }))
  };
}

export const metricsStore = createMetricsStore();
