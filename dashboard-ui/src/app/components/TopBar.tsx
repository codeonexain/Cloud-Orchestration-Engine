import { useEffect, useState } from 'react';

interface TopBarProps {
  totalTasks: number;
  runningTasks: number;
  queuedTasks: number;
  failedTasks: number;
  throughput: number;
  healthStatus: 'healthy' | 'warning' | 'critical';
  activeWorkers: number;
  avgUtilization: number;
  systemLoad: number;
}

export function TopBar({
  totalTasks,
  runningTasks,
  queuedTasks,
  failedTasks,
  throughput,
  healthStatus,
  activeWorkers,
  avgUtilization,
  systemLoad
}: TopBarProps) {
  const [animatedTotal, setAnimatedTotal] = useState(0);
  const [animatedRunning, setAnimatedRunning] = useState(0);
  const [animatedQueued, setAnimatedQueued] = useState(0);

  useEffect(() => {
    const interval = setInterval(() => {
      setAnimatedTotal(t => t + Math.ceil((totalTasks - t) * 0.2));
      setAnimatedRunning(r => r + Math.ceil((runningTasks - r) * 0.2));
      setAnimatedQueued(q => q + Math.ceil((queuedTasks - q) * 0.2));
    }, 50);
    return () => clearInterval(interval);
  }, [totalTasks, runningTasks, queuedTasks]);

  const healthColors = {
    healthy: 'bg-green-500',
    warning: 'bg-amber-500',
    critical: 'bg-red-500'
  };

  return (
    <div className="h-16 bg-[#0B0F1A]/80 backdrop-blur-xl border-b border-cyan-500/20 flex items-center px-6 gap-8">
      <div className="flex items-center gap-6">
        <div className="flex flex-col">
          <span className="text-xs text-gray-400">Total Tasks</span>
          <span className="text-xl font-mono text-cyan-400">{animatedTotal.toLocaleString()}</span>
        </div>
        <div className="flex flex-col">
          <span className="text-xs text-gray-400">Running</span>
          <span className="text-xl font-mono text-blue-400">{animatedRunning.toLocaleString()}</span>
        </div>
        <div className="flex flex-col">
          <span className="text-xs text-gray-400">Queued</span>
          <span className="text-xl font-mono text-amber-400">{animatedQueued.toLocaleString()}</span>
        </div>
        <div className="flex flex-col">
          <span className="text-xs text-gray-400">Failed</span>
          <span className="text-xl font-mono text-red-400">{failedTasks.toLocaleString()}</span>
        </div>
      </div>

      <div className="w-px h-8 bg-cyan-500/20" />

      <div className="flex items-center gap-3">
        <span className="text-xs text-gray-400">Throughput</span>
        <div className="flex items-center gap-2">
          <span className="text-lg font-mono text-cyan-300">{throughput.toFixed(1)}</span>
          <span className="text-xs text-gray-500">tasks/sec</span>
        </div>
        <div className="w-24 h-8 bg-black/30 rounded overflow-hidden">
          <div className="h-full bg-gradient-to-r from-cyan-500/20 to-cyan-500/40" style={{ width: `${Math.min(100, throughput * 2)}%` }} />
        </div>
      </div>

      <div className="w-px h-8 bg-cyan-500/20" />

      <div className="flex items-center gap-3">
        <span className="text-xs text-gray-400">Cluster Health</span>
        <div className={`w-3 h-3 rounded-full ${healthColors[healthStatus]} animate-pulse shadow-lg shadow-${healthStatus === 'healthy' ? 'green' : healthStatus === 'warning' ? 'amber' : 'red'}-500/50`} />
      </div>

      <div className="w-px h-8 bg-cyan-500/20" />

      <div className="flex items-center gap-6">
        <div className="flex flex-col">
          <span className="text-xs text-gray-400">Active Workers</span>
          <span className="text-lg font-mono text-green-400">{activeWorkers}</span>
        </div>
        <div className="flex flex-col">
          <span className="text-xs text-gray-400">Avg Utilization</span>
          <span className="text-lg font-mono text-blue-400">{avgUtilization.toFixed(1)}%</span>
        </div>
      </div>

      <div className="w-px h-8 bg-cyan-500/20" />

      <div className="flex items-center gap-3 ml-auto">
        <span className="text-xs text-gray-400">System Load</span>
        <div className="w-32 h-6 bg-black/30 rounded-full overflow-hidden border border-cyan-500/20">
          <div
            className={`h-full transition-all duration-300 ${
              systemLoad > 80 ? 'bg-red-500/60' :
              systemLoad > 60 ? 'bg-amber-500/60' :
              'bg-green-500/60'
            }`}
            style={{ width: `${systemLoad}%` }}
          />
        </div>
        <span className="text-sm font-mono text-gray-300">{systemLoad.toFixed(0)}%</span>
      </div>
    </div>
  );
}
