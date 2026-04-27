import { useEffect, useState } from 'react';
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

export default function App() {
  const [tasks, setTasks] = useState<Task[]>([]);
  const [workers, setWorkers] = useState<Worker[]>([]);
  const [heatmapData, setHeatmapData] = useState<number[][]>([]);
  const [throughput, setThroughput] = useState<MetricPoint[]>([]);
  const [queueDepth, setQueueDepth] = useState<MetricPoint[]>([]);
  const [workerUtilization, setWorkerUtilization] = useState<{ idle: number; busy: number; overloaded: number }[]>([]);
  const [events, setEvents] = useState<SystemEvent[]>([]);
  const [alerts, setAlerts] = useState<Alert[]>([]);
  const [insights, setInsights] = useState<string[]>([]);
  const [liveMode, setLiveMode] = useState(true);
  const [totalTasks, setTotalTasks] = useState(0);

  useEffect(() => {
    const initialWorkers: Worker[] = Array.from({ length: 12 }, (_, i) => ({
      id: `W-${(i + 1).toString().padStart(3, '0')}`,
      state: 'idle',
      cpuUsage: Math.random() * 30,
      memoryUsage: Math.random() * 40,
      load: 0
    }));
    setWorkers(initialWorkers);

    const initialHeatmap = Array.from({ length: 6 }, () =>
      Array.from({ length: 5 }, () => Math.random() * 60)
    );
    setHeatmapData(initialHeatmap);

    setInsights([
      'System operating within normal parameters',
      'Worker scaling threshold at 75% utilization',
      'Auto-scaling enabled for worker pool'
    ]);
  }, []);

  useEffect(() => {
    if (!liveMode) return;

    const interval = setInterval(() => {
      setTasks(prev => {
        const newTasks = [...prev];

        if (Math.random() > 0.3) {
          const newTask: Task = {
            id: `T-${Date.now()}-${Math.random().toString(36).substr(2, 5)}`,
            status: 'queued',
            x: Math.random(),
            y: Math.random(),
            priority: Math.floor(Math.random() * 11),
            createdAt: Date.now()
          };
          newTasks.push(newTask);
          setTotalTasks(t => t + 1);

          setEvents(prev => [{
            id: `E-${Date.now()}`,
            type: 'task.created',
            severity: 'info',
            timestamp: Date.now(),
            message: `Task ${newTask.id} created with priority ${newTask.priority}`
          }, ...prev].slice(0, 50));
        }

        return newTasks
          .map(task => {
            if (task.status === 'queued') {
              const availableWorker = workers.find(w => w.state === 'idle');
              if (availableWorker && Math.random() > 0.5) {
                setWorkers(w => w.map(worker =>
                  worker.id === availableWorker.id
                    ? { ...worker, state: 'busy', currentTaskId: task.id }
                    : worker
                ));
                return { ...task, status: 'running' as const, workerId: availableWorker.id };
              }
            } else if (task.status === 'running') {
              if (Math.random() > 0.7) {
                const finalStatus = Math.random() > 0.9 ? 'failed' : 'completed';
                if (task.workerId) {
                  setWorkers(w => w.map(worker =>
                    worker.id === task.workerId
                      ? { ...worker, state: 'idle', currentTaskId: undefined }
                      : worker
                  ));
                }

                setEvents(prev => [{
                  id: `E-${Date.now()}`,
                  type: finalStatus === 'failed' ? 'task.failed' : 'task.completed',
                  severity: finalStatus === 'failed' ? 'error' : 'info',
                  timestamp: Date.now(),
                  message: `Task ${task.id} ${finalStatus}`
                }, ...prev].slice(0, 50));

                return { ...task, status: finalStatus as const };
              }
            } else if (task.status === 'completed' || task.status === 'failed') {
              if (Date.now() - task.createdAt > 5000) {
                return null;
              }
            }
            return task;
          })
          .filter((t): t is Task => t !== null)
          .slice(0, 100);
      });

      setWorkers(prev => prev.map(worker => ({
        ...worker,
        cpuUsage: worker.state === 'busy'
          ? Math.min(95, worker.cpuUsage + (Math.random() - 0.3) * 10)
          : Math.max(5, worker.cpuUsage - Math.random() * 5),
        memoryUsage: worker.state === 'busy'
          ? Math.min(90, worker.memoryUsage + (Math.random() - 0.4) * 8)
          : Math.max(10, worker.memoryUsage - Math.random() * 3),
        state: worker.cpuUsage > 85 ? 'overloaded' : worker.state
      })));

      const currentThroughput = Math.random() * 50 + 20;
      const currentQueueDepth = tasks.filter(t => t.status === 'queued').length;

      setThroughput(prev => [...prev.slice(-60), {
        timestamp: Date.now(),
        value: currentThroughput
      }]);

      setQueueDepth(prev => [...prev.slice(-60), {
        timestamp: Date.now(),
        value: currentQueueDepth
      }]);

      const idle = workers.filter(w => w.state === 'idle').length;
      const busy = workers.filter(w => w.state === 'busy').length;
      const overloaded = workers.filter(w => w.state === 'overloaded').length;

      setWorkerUtilization(prev => [...prev.slice(-60), { idle, busy, overloaded }]);

      if (currentQueueDepth > 50) {
        setAlerts(prev => {
          const exists = prev.find(a => a.type === 'queue_backlog');
          if (!exists) {
            return [...prev, {
              id: `A-${Date.now()}`,
              type: 'queue_backlog',
              message: `Queue depth critical: ${currentQueueDepth} tasks waiting`,
              severity: 'critical' as const
            }];
          }
          return prev;
        });
        setInsights(prev => {
          if (!prev.includes('Queue overflow predicted in ~45s at current rate')) {
            return ['Queue overflow predicted in ~45s at current rate', ...prev.slice(0, 2)];
          }
          return prev;
        });
      } else {
        setAlerts(prev => prev.filter(a => a.type !== 'queue_backlog'));
      }

      if (overloaded > 3) {
        setAlerts(prev => {
          const exists = prev.find(a => a.type === 'worker_saturation');
          if (!exists) {
            return [...prev, {
              id: `A-${Date.now()}`,
              type: 'worker_saturation',
              message: `${overloaded} workers overloaded`,
              severity: 'warning' as const
            }];
          }
          return prev;
        });
      } else {
        setAlerts(prev => prev.filter(a => a.type !== 'worker_saturation'));
      }

      setHeatmapData(prev => prev.map(row =>
        row.map(val => Math.max(0, Math.min(100, val + (Math.random() - 0.5) * 20)))
      ));

    }, 1000);

    return () => clearInterval(interval);
  }, [liveMode, tasks.length, workers]);

  const runningCount = tasks.filter(t => t.status === 'running').length;
  const queuedCount = tasks.filter(t => t.status === 'queued').length;
  const failedCount = tasks.filter(t => t.status === 'failed').length;
  const currentThroughput = throughput[throughput.length - 1]?.value || 0;
  const activeWorkers = workers.filter(w => w.state !== 'idle').length;
  const avgUtilization = workers.reduce((sum, w) => sum + w.cpuUsage, 0) / workers.length;
  const systemLoad = Math.min(100, (activeWorkers / workers.length) * 100 + avgUtilization / 3);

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
            onPriorityChange={() => {}}
            onTaskTypeChange={() => {}}
            onTimeWindowChange={() => {}}
            onLiveModeToggle={() => setLiveMode(!liveMode)}
            onForceScaleUp={() => {
              setWorkers(prev => [...prev, {
                id: `W-${(prev.length + 1).toString().padStart(3, '0')}`,
                state: 'scaling',
                cpuUsage: 0,
                memoryUsage: 0,
                load: 0
              }]);
              setEvents(prev => [{
                id: `E-${Date.now()}`,
                type: 'worker.scaled_up',
                severity: 'info',
                timestamp: Date.now(),
                message: 'New worker added to cluster'
              }, ...prev].slice(0, 50));
            }}
            onForceScaleDown={() => {
              setWorkers(prev => prev.slice(0, -1));
              setEvents(prev => [{
                id: `E-${Date.now()}`,
                type: 'worker.scaled_down',
                severity: 'warning',
                timestamp: Date.now(),
                message: 'Worker removed from cluster'
              }, ...prev].slice(0, 50));
            }}
            onPauseScheduler={() => {
              setLiveMode(!liveMode);
            }}
            onInjectLoad={() => {
              const newTasks = Array.from({ length: 20 }, (_, i) => ({
                id: `T-INJECT-${Date.now()}-${i}`,
                status: 'queued' as const,
                x: Math.random(),
                y: Math.random(),
                priority: Math.floor(Math.random() * 11),
                createdAt: Date.now()
              }));
              setTasks(prev => [...prev, ...newTasks]);
              setTotalTasks(t => t + 20);
            }}
            liveMode={liveMode}
          />

          <div className="flex-1 p-4 space-y-4 overflow-y-auto">
            <div className="h-[400px]">
              <TaskGraph tasks={tasks} />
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
          />
        </div>
      </div>
    </div>
  );
}