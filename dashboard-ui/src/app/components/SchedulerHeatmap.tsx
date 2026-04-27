interface SchedulerHeatmapProps {
  data: number[][];
}

export function SchedulerHeatmap({ data }: SchedulerHeatmapProps) {
  const getColor = (value: number) => {
    if (value > 80) return 'bg-red-500/80';
    if (value > 50) return 'bg-amber-500/80';
    if (value > 20) return 'bg-yellow-500/60';
    return 'bg-green-500/40';
  };

  return (
    <div className="space-y-3">
      <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Scheduler Pressure Map</h3>
      <div className="bg-black/30 rounded-lg border border-cyan-500/20 p-4">
        <div className="flex items-start gap-4">
          <div className="flex flex-col gap-1 text-xs text-gray-400 pt-4">
            <span>P10</span>
            <span>P8</span>
            <span>P6</span>
            <span>P4</span>
            <span>P2</span>
            <span>P0</span>
          </div>
          <div className="flex-1 space-y-1">
            {data.map((row, i) => (
              <div key={i} className="flex gap-1">
                {row.map((value, j) => (
                  <div
                    key={j}
                    className={`flex-1 h-6 rounded transition-all ${getColor(value)}`}
                    title={`Priority ${10 - i * 2}, Wait time: ${j * 10}s, Load: ${value}%`}
                  />
                ))}
              </div>
            ))}
          </div>
        </div>
        <div className="flex justify-between text-xs text-gray-400 mt-2 px-10">
          <span>0s</span>
          <span>30s</span>
          <span>60s</span>
          <span>90s</span>
          <span>120s+</span>
        </div>
        <div className="flex items-center gap-2 mt-4 justify-end">
          <span className="text-xs text-gray-400">Load:</span>
          <div className="flex items-center gap-1">
            <div className="w-3 h-3 rounded bg-green-500/40" />
            <span className="text-xs text-gray-500">Low</span>
          </div>
          <div className="flex items-center gap-1">
            <div className="w-3 h-3 rounded bg-amber-500/80" />
            <span className="text-xs text-gray-500">Medium</span>
          </div>
          <div className="flex items-center gap-1">
            <div className="w-3 h-3 rounded bg-red-500/80" />
            <span className="text-xs text-gray-500">Critical</span>
          </div>
        </div>
      </div>
    </div>
  );
}
