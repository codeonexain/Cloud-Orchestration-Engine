// WebSocket client for backend event stream
export type BackendEvent = {
	type: number;
	timestamp: number;
	id: number;
	data: string;
};
export type EventCallback = (event: BackendEvent) => void;
let ws: WebSocket | null = null;
let listeners: EventCallback[] = [];
export function connectWebSocket(url = 'ws://localhost:9001') {
	if (ws) return;
	ws = new WebSocket(url);
	ws.onmessage = (msg) => {
		try {
			const event: BackendEvent = JSON.parse(msg.data);
			listeners.forEach((cb) => cb(event));
		} catch (e) {
			// Optionally log JSON parse errors
		}
	};
	ws.onclose = () => {
		ws = null;
		listeners = []
	};
}
export function onEvent(cb: EventCallback) {
	listeners.push(cb);
}

export function disconnectWebSocket() {
	if (ws) ws.close();
	ws = null;
	listeners = [];
}
