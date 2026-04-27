import { useEffect, useRef, useState } from 'react';

interface Task {
  id: string;
  status: 'queued' | 'running' | 'completed' | 'failed';
  x: number;
  y: number;
  workerId?: string;
}

interface TaskGraphProps {
  tasks: Task[];
  onTaskClick?: (taskId: string) => void;
}

export function TaskGraph({ tasks, onTaskClick }: TaskGraphProps) {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const [hoveredTask, setHoveredTask] = useState<string | null>(null);

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;

    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    const width = canvas.width;
    const height = canvas.height;

    ctx.clearRect(0, 0, width, height);

    ctx.fillStyle = '#0B0F1A';
    ctx.fillRect(0, 0, width, height);

    for (let x = 0; x < width; x += 40) {
      ctx.strokeStyle = 'rgba(6, 182, 212, 0.05)';
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x, height);
      ctx.stroke();
    }
    for (let y = 0; y < height; y += 40) {
      ctx.strokeStyle = 'rgba(6, 182, 212, 0.05)';
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.moveTo(0, y);
      ctx.lineTo(width, y);
      ctx.stroke();
    }

    tasks.forEach(task => {
      const colors = {
        queued: '#F59E0B',
        running: '#3B82F6',
        completed: '#10B981',
        failed: '#EF4444'
      };

      const nodeX = task.x * width;
      const nodeY = task.y * height;

      ctx.shadowBlur = task.status === 'failed' ? 20 : 10;
      ctx.shadowColor = colors[task.status];

      ctx.beginPath();
      ctx.arc(nodeX, nodeY, 8, 0, Math.PI * 2);
      ctx.fillStyle = colors[task.status];
      ctx.fill();

      if (task.status === 'running') {
        ctx.strokeStyle = colors[task.status];
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.arc(nodeX, nodeY, 12, 0, Math.PI * 2);
        ctx.stroke();
      }

      if (hoveredTask === task.id) {
        ctx.strokeStyle = '#06B6D4';
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.arc(nodeX, nodeY, 15, 0, Math.PI * 2);
        ctx.stroke();
      }

      ctx.shadowBlur = 0;
    });

  }, [tasks, hoveredTask]);

  const handleMouseMove = (e: React.MouseEvent<HTMLCanvasElement>) => {
    const canvas = canvasRef.current;
    if (!canvas) return;

    const rect = canvas.getBoundingClientRect();
    const mouseX = e.clientX - rect.left;
    const mouseY = e.clientY - rect.top;

    let found = false;
    for (const task of tasks) {
      const nodeX = task.x * canvas.width;
      const nodeY = task.y * canvas.height;
      const distance = Math.sqrt((mouseX - nodeX) ** 2 + (mouseY - nodeY) ** 2);

      if (distance < 15) {
        setHoveredTask(task.id);
        found = true;
        break;
      }
    }

    if (!found) {
      setHoveredTask(null);
    }
  };

  return (
    <div className="relative w-full h-full bg-black/30 rounded-lg border border-cyan-500/20 overflow-hidden">
      <div className="absolute top-2 left-2 z-10">
        <h3 className="text-sm text-cyan-400 uppercase tracking-wider">Live Task Flow</h3>
      </div>
      <canvas
        ref={canvasRef}
        width={800}
        height={400}
        className="w-full h-full cursor-crosshair"
        onMouseMove={handleMouseMove}
        onClick={() => hoveredTask && onTaskClick?.(hoveredTask)}
      />
      <div className="absolute bottom-2 right-2 flex gap-4 text-xs">
        <div className="flex items-center gap-1">
          <div className="w-2 h-2 rounded-full bg-amber-500" />
          <span className="text-gray-400">Queued</span>
        </div>
        <div className="flex items-center gap-1">
          <div className="w-2 h-2 rounded-full bg-blue-500" />
          <span className="text-gray-400">Running</span>
        </div>
        <div className="flex items-center gap-1">
          <div className="w-2 h-2 rounded-full bg-green-500" />
          <span className="text-gray-400">Completed</span>
        </div>
        <div className="flex items-center gap-1">
          <div className="w-2 h-2 rounded-full bg-red-500" />
          <span className="text-gray-400">Failed</span>
        </div>
      </div>
    </div>
  );
}
