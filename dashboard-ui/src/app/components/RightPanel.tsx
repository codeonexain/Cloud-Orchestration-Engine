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

interface RightPanelProps {
  events: SystemEvent[];
  alerts: Alert[];
  insights: string[];
  taskResults: TaskResult[];
}

export function RightPanel({ events, alerts, insights, taskResults }: RightPanelProps) {
  const severityColors = {
    info: 'text-cyan-400 border-cyan-500/50',
    warning: 'text-amber-400 border-amber-500/50',
    error: 'text-red-400 border-red-500/50',
    critical: 'text-red-400 border-red-500/80 animate-pulse'
  };

  const formatTime = (timestamp: number) => {
    const date = new Date(timestamp);
    return `${date.getHours().toString().padStart(2, '0')}:${date.getMinutes().toString().padStart(2, '0')}:${date.getSeconds().toString().padStart(2, '0')}`;
  };

  return (
    <div className="w-80 bg-[#0B0F1A]/60 backdrop-blur-xl border-l border-cyan-500/20 p-4 space-y-6 overflow-y-auto">
      {alerts.length > 0 && (
        <div className="space-y-3">
          <h3 className="text-sm text-red-400 uppercase tracking-wider">Active Alerts</h3>
          <div className="space-y-2">
            {alerts.map(alert => (
              <div
                key={alert.id}
                className={`p-3 rounded-lg border bg-black/40 ${severityColors[alert.severity]}`}
              >
                <div className="flex items-start justify-between gap-2">
                  <div className="flex-1">
                    <div className="text-xs font-mono mb-1">{alert.type}</div>
                    <div className="text-xs text-gray-300">{alert.message}</div>
                  </div>
                  <div className={`w-2 h-2 rounded-full mt-1 ${
                    alert.severity === 'critical' ? 'bg-red-500 animate-pulse' :
                    alert.severity === 'error' ? 'bg-red-500' :
                    'bg-amber-500'
                  }`} />
                </div>
              </div>
            ))}
          </div>
        </div>
      )}

      {insights.length > 0 && (
        <div className="space-y-3">
          <h3 className="text-sm text-cyan-400 uppercase tracking-wider">System Insights</h3>
          <div className="space-y-2">
            {insights.map((insight, i) => (
              <div
                key={i}
                className="p-3 rounded-lg border border-cyan-500/30 bg-cyan-500/5 text-xs text-gray-300"
              >
                {insight}
              </div>
            ))}
          </div>
        </div>
      )}

      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Event Stream</h3>
        <div className="space-y-1 max-h-96 overflow-y-auto">
          {events.map(event => (
            <div
              key={event.id}
              className={`p-2 rounded border bg-black/20 ${severityColors[event.severity]}`}
            >
              <div className="flex items-start justify-between gap-2">
                <div className="flex-1">
                  <div className="flex items-center gap-2 mb-1">
                    <span className="text-xs font-mono">{event.type}</span>
                    <span className="text-xs text-gray-500">{formatTime(event.timestamp)}</span>
                  </div>
                  <div className="text-xs text-gray-400">{event.message}</div>
                </div>
              </div>
            </div>
          ))}
        </div>
      </div>

      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Recent Task Results</h3>
        <div className="space-y-1 max-h-56 overflow-y-auto">
          {taskResults.map((task) => (
            <div key={task.taskId} className="p-2 rounded border border-cyan-500/20 bg-black/20">
              <div className="flex items-center justify-between">
                <span className="text-xs font-mono text-cyan-300">#{task.taskId} {task.taskType}</span>
                <span className={`text-xs ${task.status === 'completed' ? 'text-green-400' : task.status === 'failed' ? 'text-red-400' : 'text-amber-400'}`}>{task.status}</span>
              </div>
              <div className="text-xs text-gray-400 mt-1">{task.result || 'No result payload'}</div>
            </div>
          ))}
          {taskResults.length === 0 && <div className="text-xs text-gray-500">No task results yet</div>}
        </div>
      </div>

      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Quick Stats</h3>
        <div className="grid grid-cols-2 gap-2">
          <div className="p-2 rounded bg-black/40 border border-cyan-500/20">
            <div className="text-xs text-gray-400">Events/min</div>
            <div className="text-lg font-mono text-cyan-400">{events.length}</div>
          </div>
          <div className="p-2 rounded bg-black/40 border border-cyan-500/20">
            <div className="text-xs text-gray-400">Alerts</div>
            <div className="text-lg font-mono text-red-400">{alerts.length}</div>
          </div>
        </div>
      </div>
    </div>
  );
}
