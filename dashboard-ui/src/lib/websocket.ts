// Simple WebSocket utility for Svelte dashboard
export function createWebSocket(url: string, onMessage: (data: any) => void) {
  const ws = new WebSocket(url);
  ws.onmessage = (event) => {
    try {
      const data = JSON.parse(event.data);
      onMessage(data);
    } catch (e) {
      // fallback: send raw data
      onMessage(event.data);
    }
  };
  return ws;
}
