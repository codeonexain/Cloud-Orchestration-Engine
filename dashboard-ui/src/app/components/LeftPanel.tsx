import { useState } from 'react';

interface LeftPanelProps {
  onPriorityChange: (min: number, max: number) => void;
  onTaskTypeChange: (types: string[]) => void;
  onTimeWindowChange: (window: string) => void;
  onLiveModeToggle: () => void;
  onForceScaleUp: () => void;
  onForceScaleDown: () => void;
  onPauseScheduler: () => void;
  onSubmitTask: (payload: {
    taskType: 'sleep' | 'cpu_burst' | 'io_sim';
    priority: number;
    runtimeMs: number;
    timeoutMs: number;
    params?: { cpuIterations?: number; ioSizeKb?: number };
  }) => Promise<void> | void;
  liveMode: boolean;
}

export function LeftPanel({
  onPriorityChange,
  onTaskTypeChange,
  onTimeWindowChange,
  onLiveModeToggle,
  onForceScaleUp,
  onForceScaleDown,
  onPauseScheduler,
  onSubmitTask,
  liveMode
}: LeftPanelProps) {
  const taskTypes = ['batch', 'realtime', 'system'];
  const [selectedTaskTypes, setSelectedTaskTypes] = useState<string[]>(taskTypes);
  const [submitType, setSubmitType] = useState<'sleep' | 'cpu_burst' | 'io_sim'>('sleep');
  const [submitPriority, setSubmitPriority] = useState(5);
  const [submitRuntime, setSubmitRuntime] = useState(5000);
  const [submitTimeout, setSubmitTimeout] = useState(10000);
  const [submitCpuIterations, setSubmitCpuIterations] = useState(500000);
  const [submitIoSizeKb, setSubmitIoSizeKb] = useState(64);
  const [submitStatus, setSubmitStatus] = useState<string>('');
  const [submitting, setSubmitting] = useState(false);
  return (
    <div className="w-64 bg-[#0B0F1A]/60 backdrop-blur-xl border-r border-cyan-500/20 p-4 space-y-6 overflow-y-auto">
      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Filters</h3>

        <div className="space-y-2">
          <label className="text-xs text-gray-400">Priority Range</label>
          <div className="flex items-center gap-2">
            <input
              type="range"
              min="0"
              max="10"
              defaultValue="0"
              className="flex-1 accent-cyan-500"
              onChange={(e) => onPriorityChange(0, parseInt(e.target.value))}
            />
            <span className="text-xs text-gray-300 w-8">0-10</span>
          </div>
        </div>

        <div className="space-y-2">
          <label className="text-xs text-gray-400">Task Type</label>
          <div className="space-y-1">
            {taskTypes.map(type => (
              <label key={type} className="flex items-center gap-2 text-sm text-gray-300 hover:text-cyan-400 cursor-pointer">
                <input
                  type="checkbox"
                  defaultChecked
                  className="accent-cyan-500"
                  onChange={(e) => {
                    const enabled = e.target.checked
                      ? Array.from(new Set([...selectedTaskTypes, type]))
                      : selectedTaskTypes.filter(candidate => candidate !== type);
                    setSelectedTaskTypes(enabled);
                    onTaskTypeChange(enabled);
                  }}
                />
                <span>{type}</span>
              </label>
            ))}
          </div>
        </div>
      </div>

      <div className="h-px bg-cyan-500/20" />

      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Time Controls</h3>

        <div className="flex items-center justify-between">
          <span className="text-xs text-gray-400">Live Mode</span>
          <button
            onClick={onLiveModeToggle}
            className={`px-3 py-1 rounded text-xs transition-all ${
              liveMode
                ? 'bg-green-500/20 text-green-400 border border-green-500/50'
                : 'bg-gray-500/20 text-gray-400 border border-gray-500/50'
            }`}
          >
            {liveMode ? 'ON' : 'OFF'}
          </button>
        </div>

        <div className="space-y-2">
          <label className="text-xs text-gray-400">Time Window</label>
          <select
            className="w-full bg-black/40 border border-cyan-500/20 rounded px-2 py-1 text-sm text-gray-300"
            onChange={(e) => onTimeWindowChange(e.target.value)}
          >
            <option value="1m">1 minute</option>
            <option value="5m">5 minutes</option>
            <option value="1h">1 hour</option>
            <option value="custom">Custom</option>
          </select>
        </div>
      </div>

      <div className="h-px bg-cyan-500/20" />

      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">System Controls</h3>

        <div className="space-y-2">
          <button
            onClick={onForceScaleUp}
            className="w-full px-3 py-2 bg-blue-500/10 hover:bg-blue-500/20 border border-blue-500/50 rounded text-xs text-blue-300 transition-all"
          >
            Force Scale Up
          </button>
          <button
            onClick={onForceScaleDown}
            className="w-full px-3 py-2 bg-amber-500/10 hover:bg-amber-500/20 border border-amber-500/50 rounded text-xs text-amber-300 transition-all"
          >
            Force Scale Down
          </button>
          <button
            onClick={onPauseScheduler}
            className="w-full px-3 py-2 bg-red-500/10 hover:bg-red-500/20 border border-red-500/50 rounded text-xs text-red-300 transition-all"
          >
            Pause Scheduler
          </button>
        </div>
      </div>

      <div className="h-px bg-cyan-500/20" />

      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Create Task</h3>
        <div className="space-y-2">
          <label className="text-xs text-gray-400">Task Type</label>
          <select
            value={submitType}
            onChange={(e) => setSubmitType(e.target.value as 'sleep' | 'cpu_burst' | 'io_sim')}
            className="w-full bg-black/40 border border-cyan-500/20 rounded px-2 py-1 text-sm text-gray-300"
          >
            <option value="sleep">sleep</option>
            <option value="cpu_burst">cpu_burst</option>
            <option value="io_sim">io_sim</option>
          </select>
        </div>
        <div className="grid grid-cols-2 gap-2">
          <label className="text-xs text-gray-400">
            Priority
            <input
              type="number"
              min={0}
              max={10}
              value={submitPriority}
              onChange={(e) => setSubmitPriority(Number(e.target.value))}
              className="mt-1 w-full bg-black/40 border border-cyan-500/20 rounded px-2 py-1 text-sm text-gray-300"
            />
          </label>
          <label className="text-xs text-gray-400">
            Runtime (ms)
            <input
              type="number"
              min={2000}
              max={30000}
              value={submitRuntime}
              onChange={(e) => setSubmitRuntime(Number(e.target.value))}
              className="mt-1 w-full bg-black/40 border border-cyan-500/20 rounded px-2 py-1 text-sm text-gray-300"
            />
          </label>
        </div>
        <label className="text-xs text-gray-400 block">
          Timeout (ms)
          <input
            type="number"
            min={3000}
            value={submitTimeout}
            onChange={(e) => setSubmitTimeout(Number(e.target.value))}
            className="mt-1 w-full bg-black/40 border border-cyan-500/20 rounded px-2 py-1 text-sm text-gray-300"
          />
        </label>
        {submitType === 'cpu_burst' && (
          <label className="text-xs text-gray-400 block">
            CPU Iterations
            <input
              type="number"
              min={1000}
              max={5000000}
              value={submitCpuIterations}
              onChange={(e) => setSubmitCpuIterations(Number(e.target.value))}
              className="mt-1 w-full bg-black/40 border border-cyan-500/20 rounded px-2 py-1 text-sm text-gray-300"
            />
          </label>
        )}
        {submitType === 'io_sim' && (
          <label className="text-xs text-gray-400 block">
            IO Size (KB)
            <input
              type="number"
              min={1}
              max={2048}
              value={submitIoSizeKb}
              onChange={(e) => setSubmitIoSizeKb(Number(e.target.value))}
              className="mt-1 w-full bg-black/40 border border-cyan-500/20 rounded px-2 py-1 text-sm text-gray-300"
            />
          </label>
        )}
        <button
          disabled={submitting}
          onClick={async () => {
            setSubmitting(true);
            setSubmitStatus('');
            try {
              const payload = {
                taskType: submitType,
                priority: submitPriority,
                runtimeMs: submitRuntime,
                timeoutMs: submitTimeout,
                params: submitType === 'cpu_burst'
                  ? { cpuIterations: submitCpuIterations }
                  : submitType === 'io_sim'
                    ? { ioSizeKb: submitIoSizeKb }
                    : undefined,
              };
              await onSubmitTask(payload);
              setSubmitStatus('Task submitted');
            } catch {
              setSubmitStatus('Submission failed');
            } finally {
              setSubmitting(false);
            }
          }}
          className="w-full px-3 py-2 bg-indigo-500/10 hover:bg-indigo-500/20 border border-indigo-500/50 rounded text-xs text-indigo-300 transition-all disabled:opacity-60"
        >
          {submitting ? 'Submitting...' : 'Submit Task'}
        </button>
        {submitStatus && <div className="text-xs text-gray-300">{submitStatus}</div>}
      </div>

      <div className="h-px bg-cyan-500/20" />

      <div className="space-y-3">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Debug Tools</h3>

        <div className="space-y-1">
          {['Verbose Logging', 'Show Hidden Tasks', 'Replay Event Stream'].map(tool => (
            <label key={tool} className="flex items-center gap-2 text-xs text-gray-300 hover:text-cyan-400 cursor-pointer">
              <input type="checkbox" className="accent-cyan-500" />
              <span>{tool}</span>
            </label>
          ))}
        </div>
      </div>
    </div>
  );
}
