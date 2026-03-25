<script lang="ts">
import MetricsPanel from './components/MetricsPanel.svelte';
import TaskQueuePanel from './components/TaskQueuePanel.svelte';
import LogsPanel from './components/LogsPanel.svelte';
import WorkerStatusPanel from './components/WorkerStatusPanel.svelte';
</script>

<main>
  <h1>Orchestration Engine Dashboard</h1>
  <div class="dashboard-grid">
    <MetricsPanel />
    <TaskQueuePanel />
    <LogsPanel />
    <WorkerStatusPanel />
  </div>
</main>

<style>
main {
  padding: 2rem;
}
.dashboard-grid {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 2rem;
}
</style>
