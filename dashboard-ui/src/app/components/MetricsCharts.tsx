interface MetricPoint {
  timestamp: number;
  value: number;
}

interface MetricsChartsProps {
  throughput: MetricPoint[];
  queueDepth: MetricPoint[];
  workerUtilization: { idle: number; busy: number; overloaded: number }[];
}

export function MetricsCharts({ throughput, queueDepth, workerUtilization }: MetricsChartsProps) {
  const latestUtilization = workerUtilization[workerUtilization.length - 1] || { idle: 0, busy: 0, overloaded: 0 };
  const total = latestUtilization.idle + latestUtilization.busy + latestUtilization.overloaded || 1;

  return (
    <div className="space-y-4">
      <div className="bg-black/30 rounded-lg border border-cyan-500/20 p-4">
        <h4 className="text-xs text-gray-400 mb-3">Throughput (tasks/sec)</h4>
        <div className="h-20 relative">
          <svg className="w-full h-full" viewBox="0 0 100 100" preserveAspectRatio="none">
            {throughput.length > 1 && (
              <polyline
                points={throughput.map((p, i) => {
                  const x = (i / (throughput.length - 1)) * 100;
                  const y = 100 - Math.min(100, (p.value / 100) * 100);
                  return `${x},${y}`;
                }).join(' ')}
                fill="none"
                stroke="rgb(6, 182, 212)"
                strokeWidth="0.5"
                vectorEffect="non-scaling-stroke"
                className="drop-shadow-lg"
              />
            )}
          </svg>
        </div>
        <div className="text-right text-lg font-mono text-cyan-400 mt-2">
          {(throughput[throughput.length - 1]?.value || 0).toFixed(1)}
        </div>
      </div>

      <div className="bg-black/30 rounded-lg border border-cyan-500/20 p-4">
        <h4 className="text-xs text-gray-400 mb-3">Queue Depth</h4>
        <div className="h-20 relative">
          <svg className="w-full h-full" viewBox="0 0 100 100" preserveAspectRatio="none">
            <defs>
              <linearGradient id="queueGradient" x1="0%" y1="0%" x2="0%" y2="100%">
                <stop offset="0%" stopColor="rgb(251, 146, 60)" stopOpacity="0.6" />
                <stop offset="100%" stopColor="rgb(251, 146, 60)" stopOpacity="0.1" />
              </linearGradient>
            </defs>
            {queueDepth.length > 1 && (
              <polygon
                points={`0,100 ${queueDepth.map((p, i) => {
                  const x = (i / (queueDepth.length - 1)) * 100;
                  const y = 100 - Math.min(100, (p.value / 100) * 100);
                  return `${x},${y}`;
                }).join(' ')} 100,100`}
                fill="url(#queueGradient)"
                stroke="rgb(251, 146, 60)"
                strokeWidth="0.5"
                vectorEffect="non-scaling-stroke"
              />
            )}
          </svg>
        </div>
        <div className="text-right text-lg font-mono text-amber-400 mt-2">
          {queueDepth[queueDepth.length - 1]?.value || 0}
        </div>
      </div>

      <div className="bg-black/30 rounded-lg border border-cyan-500/20 p-4">
        <h4 className="text-xs text-gray-400 mb-3">Worker Utilization</h4>
        <div className="space-y-2">
          <div className="flex items-center gap-2">
            <span className="text-xs text-gray-500 w-20">Idle</span>
            <div className="flex-1 h-4 bg-black/40 rounded-full overflow-hidden">
              <div
                className="h-full bg-gray-500/60 transition-all duration-300"
                style={{ width: `${(latestUtilization.idle / total) * 100}%` }}
              />
            </div>
            <span className="text-xs text-gray-400 w-12 text-right">{latestUtilization.idle}</span>
          </div>
          <div className="flex items-center gap-2">
            <span className="text-xs text-gray-500 w-20">Busy</span>
            <div className="flex-1 h-4 bg-black/40 rounded-full overflow-hidden">
              <div
                className="h-full bg-blue-500/60 transition-all duration-300"
                style={{ width: `${(latestUtilization.busy / total) * 100}%` }}
              />
            </div>
            <span className="text-xs text-gray-400 w-12 text-right">{latestUtilization.busy}</span>
          </div>
          <div className="flex items-center gap-2">
            <span className="text-xs text-gray-500 w-20">Overloaded</span>
            <div className="flex-1 h-4 bg-black/40 rounded-full overflow-hidden">
              <div
                className="h-full bg-red-500/60 transition-all duration-300"
                style={{ width: `${(latestUtilization.overloaded / total) * 100}%` }}
              />
            </div>
            <span className="text-xs text-gray-400 w-12 text-right">{latestUtilization.overloaded}</span>
          </div>
        </div>
      </div>
    </div>
  );
}
