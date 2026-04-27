import { useEffect, useMemo, useRef, useState } from 'react';
import { TopBar } from './components/TopBar';
import { LeftPanel } from './components/LeftPanel';
import { TaskGraph } from './components/TaskGraph';
import { WorkerGrid } from './components/WorkerGrid';
import { SchedulerHeatmap } from './components/SchedulerHeatmap';
import { MetricsCharts } from './components/MetricsCharts';
import { RightPanel } from './components/RightPanel';

interface Task {
  id: string;
  status: 'queued' | 'running' | 'completed' | 'failed';
  x: number;
  y: number;
  workerId?: string;
  priority: number;
  createdAt: number;
}

interface Worker {
  id: string;
  state: 'idle' | 'busy' | 'overloaded' | 'scaling';
  currentTaskId?: string;
  cpuUsage: number;
  memoryUsage: number;
  load: number;
}

interface MetricPoint {
  timestamp: number;
  value: number;
}

interface SystemEvent {
  id: string;
  type: string;
  severity: 'info' | 'warning' | 'error' | 'critical';
  timestamp: number;
  message: string;
}

interface Alert {
  id: string;
  type: string;
  message: string;
  severity: 'warning' | 'error' | 'critical';
}

interface TaskResult {
  taskId: number;
  taskType: string;
  status: string;
  result: string;
  createdAtMs: number;
  endedAtMs: number;
}

export default function App() {
  const API_BASE_URL = import.meta.env.VITE_API_BASE_URL ?? '/api';
  const WS_URL = import.meta.env.VITE_WS_URL
    ?? `${window.location.protocol === 'https:' ? 'wss' : 'ws'}://${window.location.host}/ws`;
  const [tasks, setTasks] = useState<Task[]>([]);
  const [workers, setWorkers] = useState<Worker[]>([]);
  const [heatmapData, setHeatmapData] = useState<number[][]>(
    Array.from({ length: 6 }, () => Array.from({ length: 5 }, () => 0)),
  );
  const [throughput, setThroughput] = useState<MetricPoint[]>([]);
  const [queueDepth, setQueueDepth] = useState<MetricPoint[]>([]);
  const [workerUtilization, setWorkerUtilization] = useState<{ idle: number; busy: number; overloaded: number }[]>([]);
  const [events, setEvents] = useState<SystemEvent[]>([]);
  const [alerts, setAlerts] = useState<Alert[]>([]);
  const [insights, setInsights] = useState<string[]>(['Connecting to orchestrator runtime...']);
  const [taskResults, setTaskResults] = useState<TaskResult[]>([]);
  const [liveMode, setLiveMode] = useState(true);
  const [totalTasks, setTotalTasks] = useState(0);
  const [priorityRange, setPriorityRange] = useState<[number, number]>([0, 10]);
  const [taskTypes, setTaskTypes] = useState<string[]>(['batch', 'realtime', 'system']);
  const [timeWindow, setTimeWindow] = useState('1m');
  const wsRef = useRef<WebSocket | null>(null);
  const lastCompletedRef = useRef(0);
  const lastPollAtRef = useRef(Date.now());

  const windowPoints = useMemo(() => {
    if (timeWindow === '5m') return 300;
    if (timeWindow === '1h') return 600;
    return 60;
  }, [timeWindow]);

  const hashCoordinate = (id: string, salt: number) => {
    let hash = salt;
    for (let i = 0; i < id.length; i += 1) hash = (hash * 31 + id.charCodeAt(i)) % 9973;
    return (hash % 1000) / 1000;
  };

  const pushEvent = (type: string, severity: SystemEvent['severity'], message: string, timestamp = Date.now()) => {
    setEvents(prev => [{ id: `E-${timestamp}-${Math.random().toString(36).slice(2, 7)}`, type, severity, timestamp, message }, ...prev].slice(0, 100));
  };

  const post = async (path: string, body?: unknown) => {
    const response = await fetch(`${API_BASE_URL}${path}`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: body ? JSON.stringify(body) : undefined,
    });
    if (!response.ok) throw new Error(await response.text());
    return response.json().catch(() => ({}));
  };

  const submitTask = async (payload: {
    taskType: 'sleep' | 'cpu_burst' | 'io_sim';
    priority: number;
    runtimeMs: number;
    timeoutMs: number;
    params?: { cpuIterations?: number; ioSizeKb?: number };
  }) => {
    const response = await post('/task', payload) as { accepted?: boolean; task?: TaskResult; error?: string };
    if (!response.accepted || !response.task) {
      throw new Error(response.error ?? 'Task submission rejected');
    }
    setTaskResults(prev => [response.task!, ...prev].slice(0, 50));
    pushEvent('task.submitted', 'info', `Task #${response.task.taskId} (${response.task.taskType}) accepted`);
  };

  useEffect(() => {
    const severityFromType = (eventType: number): SystemEvent['severity'] => {
      if (eventType === 4 || eventType === 10) return 'error';
      if (eventType === 7 || eventType === 9) return 'warning';
      return 'info';
    };

    const typeName = (eventType: number) => {
      const lookup: Record<number, string> = {
        1: 'task.enqueued',
        2: 'task.started',
        3: 'task.completed',
        4: 'task.failed',
        5: 'worker.started',
        6: 'worker.idle',
        7: 'worker.stopped',
        8: 'metric.update',
        9: 'log.message',
        10: 'monitor.anomaly',
      };
      return lookup[eventType] ?? `event.${eventType}`;
    };

    if (!liveMode) {
      wsRef.current?.close();
      wsRef.current = null;
      return;
    }

    const ws = new WebSocket(WS_URL);
    wsRef.current = ws;
    ws.onopen = () => setInsights(['Connected to WebSocket event stream', 'Runtime data is live', 'HTTP snapshots enabled']);
    ws.onmessage = (message) => {
      try {
        const parsed = JSON.parse(message.data as string) as { type: number; timestamp: number; id: number; data: string };
        const name = typeName(parsed.type);
        const severity = severityFromType(parsed.type);
        const timestampMs = parsed.timestamp > 1_000_000_000_000 ? parsed.timestamp : parsed.timestamp * 1000;
        pushEvent(name, severity, parsed.data || `${name}#${parsed.id}`, timestampMs);

        if (parsed.type === 1) {
          const id = String(parsed.id);
          const priority = Number((parsed.data.match(/priority=(\d+)/) ?? [])[1] ?? 5);
          setTasks(prev => [{ id, status: 'queued', x: hashCoordinate(id, 17), y: hashCoordinate(id, 29), priority, createdAt: Date.now() }, ...prev].slice(0, 180));
          setTotalTasks(t => t + 1);
        } else if (parsed.type === 2) {
          setTasks(prev => prev.map(t => (t.id === String(parsed.id) ? { ...t, status: 'running' } : t)));
        } else if (parsed.type === 3 || parsed.type === 4) {
          setTasks(prev => prev.map(t => (t.id === String(parsed.id) ? { ...t, status: parsed.type === 3 ? 'completed' : 'failed' } : t)));
        } else if (parsed.type === 10) {
          setAlerts(prev => [{ id: `A-${Date.now()}`, type: 'monitor.anomaly', message: parsed.data || 'Anomaly detected', severity: 'error' }, ...prev].slice(0, 8));
        }
      } catch {
        pushEvent('stream.parse_error', 'warning', 'Unable to parse event payload');
      }
    };
    ws.onerror = () => pushEvent('stream.error', 'error', 'WebSocket connection error');
    ws.onclose = () => pushEvent('stream.closed', 'warning', 'WebSocket disconnected');
    return () => ws.close();
  }, [liveMode, WS_URL]);

  useEffect(() => {
    let mounted = true;
    const poll = async () => {
      const controller = new AbortController();
      const timer = window.setTimeout(() => controller.abort(), 2000);
      try {
        const [metricsRes, queueRes, workersRes, tasksRes] = await Promise.all([
          fetch(`${API_BASE_URL}/metrics`, { signal: controller.signal }),
          fetch(`${API_BASE_URL}/queue`, { signal: controller.signal }),
          fetch(`${API_BASE_URL}/workers`, { signal: controller.signal }),
          fetch(`${API_BASE_URL}/tasks?limit=20`, { signal: controller.signal }),
        ]);
        if (!metricsRes.ok || !queueRes.ok || !workersRes.ok || !tasksRes.ok) throw new Error('snapshot unavailable');
        const metrics = await metricsRes.json();
        const queue = await queueRes.json();
        const workersSummary = await workersRes.json();
        const tasksPayload = await tasksRes.json() as { tasks?: TaskResult[] };
        if (!mounted) return;

        const now = Date.now();
        const completed = Number(metrics.tasksCompleted ?? 0);
        const deltaCompleted = Math.max(0, completed - lastCompletedRef.current);
        const deltaSeconds = Math.max(0.2, (now - lastPollAtRef.current) / 1000);
        const instantThroughput = deltaCompleted / deltaSeconds;
        lastCompletedRef.current = completed;
        lastPollAtRef.current = now;

        setTotalTasks(Number(metrics.tasksStarted ?? 0));
        setThroughput(prev => [...prev.slice(-(windowPoints - 1)), { timestamp: now, value: instantThroughput }]);
        setQueueDepth(prev => [...prev.slice(-(windowPoints - 1)), { timestamp: Date.now(), value: Number(queue.size ?? 0) }]);

        const live = Number(workersSummary.live ?? 0);
        const active = Number(workersSummary.active ?? 0);
        const overloaded = Math.max(0, active - Math.ceil(live * 0.7));
        const generatedWorkers: Worker[] = Array.from({ length: live }, (_, i) => {
          const busy = i < active;
          const isOverloaded = i < overloaded;
          return {
            id: `W-${String(i + 1).padStart(3, '0')}`,
            state: isOverloaded ? 'overloaded' : busy ? 'busy' : 'idle',
            cpuUsage: isOverloaded ? 92 : busy ? 70 : 25,
            memoryUsage: isOverloaded ? 88 : busy ? 62 : 32,
            load: busy ? 70 : 20,
          };
        });
        setWorkers(generatedWorkers);
        setWorkerUtilization(prev => [...prev.slice(-(windowPoints - 1)), { idle: Math.max(0, live - active), busy: Math.max(0, active - overloaded), overloaded }]);

        setHeatmapData(Array.from({ length: 6 }, (_, row) =>
          Array.from({ length: 5 }, (_, col) => {
            const pressure = Number(queue.size ?? 0) * (1 + row * 0.12) + col * 6 + overloaded * 10;
            return Math.max(0, Math.min(100, pressure));
          }),
        ));

        const nextAlerts: Alert[] = [];
        if (Number(queue.size ?? 0) > 60) nextAlerts.push({ id: 'queue_backlog', type: 'queue_backlog', message: `Queue depth is ${queue.size}`, severity: 'critical' });
        if (overloaded > 0) nextAlerts.push({ id: 'worker_saturation', type: 'worker_saturation', message: `${overloaded} workers overloaded`, severity: 'warning' });
        if (Number(metrics.tasksTimedOut ?? 0) > 0) nextAlerts.push({ id: 'watchdog_timeouts', type: 'watchdog_timeouts', message: `${metrics.tasksTimedOut} timed out tasks`, severity: 'error' });
        setAlerts(nextAlerts);
        setTaskResults((tasksPayload.tasks ?? []).slice(0, 20));
        setInsights([
          'Connected to orchestrator runtime',
          `Queue depth: ${Number(queue.size ?? 0)} | Live workers: ${live}`,
          `Completed: ${Number(metrics.tasksCompleted ?? 0)} | Failed: ${Number(metrics.tasksFailed ?? 0)}`,
        ]);
      } catch {
        if (mounted) setInsights(['API not reachable at ' + API_BASE_URL, 'Start orchestrator.exe before dashboard', 'Live controls require /control endpoints']);
      } finally {
        window.clearTimeout(timer);
      }
    };

    poll();
    const id = window.setInterval(poll, 1000);
    return () => {
      mounted = false;
      window.clearInterval(id);
    };
  }, [API_BASE_URL, windowPoints]);

  const visibleTasks = useMemo(
    () => tasks.filter(t => t.priority >= priorityRange[0] && t.priority <= priorityRange[1]).slice(0, 120),
    [tasks, priorityRange, taskTypes],
  );

  const runningCount = visibleTasks.filter(t => t.status === 'running').length;
  const queuedCount = visibleTasks.filter(t => t.status === 'queued').length;
  const failedCount = visibleTasks.filter(t => t.status === 'failed').length;
  const currentThroughput = throughput[throughput.length - 1]?.value || 0;
  const activeWorkers = workers.filter(w => w.state !== 'idle').length;
  const avgUtilization = workers.length > 0 ? workers.reduce((sum, w) => sum + w.cpuUsage, 0) / workers.length : 0;
  const systemLoad = workers.length > 0 ? Math.min(100, (activeWorkers / workers.length) * 100 + avgUtilization / 3) : 0;

  const healthStatus: 'healthy' | 'warning' | 'critical' =
    systemLoad > 80 ? 'critical' :
    systemLoad > 60 ? 'warning' :
    'healthy';

  return (
    <div className="size-full bg-[#0B0F1A] overflow-hidden">
      <div className="absolute inset-0 opacity-10" style={{
        backgroundImage: 'linear-gradient(rgba(6, 182, 212, 0.1) 1px, transparent 1px), linear-gradient(90deg, rgba(6, 182, 212, 0.1) 1px, transparent 1px)',
        backgroundSize: '40px 40px'
      }} />

      <div className="relative h-full flex flex-col">
        <TopBar
          totalTasks={totalTasks}
          runningTasks={runningCount}
          queuedTasks={queuedCount}
          failedTasks={failedCount}
          throughput={currentThroughput}
          healthStatus={healthStatus}
          activeWorkers={activeWorkers}
          avgUtilization={avgUtilization}
          systemLoad={systemLoad}
        />

        <div className="flex-1 flex overflow-hidden">
          <LeftPanel
            onPriorityChange={(min, max) => setPriorityRange([min, max])}
            onTaskTypeChange={(types) => setTaskTypes(types)}
            onTimeWindowChange={(window) => setTimeWindow(window)}
            onLiveModeToggle={() => setLiveMode(!liveMode)}
            onForceScaleUp={() => post('/control/scale_up').then(() => pushEvent('worker.scaled_up', 'info', 'Scale up requested')).catch(() => pushEvent('worker.scale_failed', 'error', 'Scale up request failed'))}
            onForceScaleDown={() => post('/control/scale_down').then(() => pushEvent('worker.scaled_down', 'warning', 'Scale down requested')).catch(() => pushEvent('worker.scale_failed', 'error', 'Scale down request failed'))}
            onPauseScheduler={async () => {
              try {
                const health = await fetch(`${API_BASE_URL}/health`).then(r => r.json());
                const nextPath = health.schedulerPaused ? '/control/resume' : '/control/pause';
                await post(nextPath);
                pushEvent('scheduler.toggle', 'warning', `Scheduler ${health.schedulerPaused ? 'resumed' : 'paused'}`);
              } catch {
                pushEvent('scheduler.toggle_failed', 'error', 'Unable to toggle scheduler');
              }
            }}
            onSubmitTask={submitTask}
            liveMode={liveMode}
          />

          <div className="flex-1 p-4 space-y-4 overflow-y-auto">
            <div className="h-[400px]">
              <TaskGraph tasks={visibleTasks} />
            </div>

            <div className="grid grid-cols-2 gap-4">
              <WorkerGrid workers={workers} />
              <SchedulerHeatmap data={heatmapData} />
            </div>

            <MetricsCharts
              throughput={throughput}
              queueDepth={queueDepth}
              workerUtilization={workerUtilization}
            />
          </div>

          <RightPanel
            events={events}
            alerts={alerts}
            insights={insights}
            taskResults={taskResults}
          />
        </div>
      </div>
    </div>
  );
}