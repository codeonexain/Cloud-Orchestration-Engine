interface Worker {
  id: string;
  state: 'idle' | 'busy' | 'overloaded' | 'scaling';
  currentTaskId?: string;
  cpuUsage: number;
  memoryUsage: number;
  load: number;
}

interface WorkerGridProps {
  workers: Worker[];
  onWorkerClick?: (workerId: string) => void;
}

export function WorkerGrid({ workers, onWorkerClick }: WorkerGridProps) {
  const stateStyles = {
    idle: 'border-gray-500/50 bg-gray-500/5',
    busy: 'border-blue-500/80 bg-blue-500/10 shadow-lg shadow-blue-500/20',
    overloaded: 'border-red-500/80 bg-red-500/10 shadow-lg shadow-red-500/20 animate-pulse',
    scaling: 'border-cyan-500/80 bg-cyan-500/10 shadow-lg shadow-cyan-500/20'
  };

  return (
    <div className="space-y-3">
      <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Worker Cluster</h3>
      <div className="grid grid-cols-4 gap-3">
        {workers.map(worker => (
          <div
            key={worker.id}
            onClick={() => onWorkerClick?.(worker.id)}
            className={`p-3 rounded-lg border transition-all cursor-pointer hover:scale-105 ${stateStyles[worker.state]}`}
          >
            <div className="flex items-center justify-between mb-2">
              <span className="text-xs font-mono text-gray-300">{worker.id}</span>
              <div className={`w-2 h-2 rounded-full ${
                worker.state === 'idle' ? 'bg-gray-400' :
                worker.state === 'busy' ? 'bg-blue-400' :
                worker.state === 'overloaded' ? 'bg-red-400' :
                'bg-cyan-400'
              }`} />
            </div>

            {worker.currentTaskId && (
              <div className="text-xs text-gray-400 mb-2 truncate">
                Task: {worker.currentTaskId}
              </div>
            )}

            <div className="space-y-1">
              <div>
                <div className="flex justify-between text-xs mb-1">
                  <span className="text-gray-500">CPU</span>
                  <span className="text-gray-300">{worker.cpuUsage.toFixed(0)}%</span>
                </div>
                <div className="h-1 bg-black/40 rounded-full overflow-hidden">
                  <div
                    className={`h-full transition-all duration-300 ${
                      worker.cpuUsage > 80 ? 'bg-red-500' :
                      worker.cpuUsage > 60 ? 'bg-amber-500' :
                      'bg-green-500'
                    }`}
                    style={{ width: `${worker.cpuUsage}%` }}
                  />
                </div>
              </div>

              <div>
                <div className="flex justify-between text-xs mb-1">
                  <span className="text-gray-500">Memory</span>
                  <span className="text-gray-300">{worker.memoryUsage.toFixed(0)}%</span>
                </div>
                <div className="h-1 bg-black/40 rounded-full overflow-hidden">
                  <div
                    className={`h-full transition-all duration-300 ${
                      worker.memoryUsage > 80 ? 'bg-red-500' :
                      worker.memoryUsage > 60 ? 'bg-amber-500' :
                      'bg-blue-500'
                    }`}
                    style={{ width: `${worker.memoryUsage}%` }}
                  />
                </div>
              </div>
            </div>
          </div>
        ))}
      </div>
    </div>
  );
}
