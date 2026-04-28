
# Real-time Control Dashboard

This dashboard is a React + TypeScript + Vite frontend for the orchestrator backend.

## Running the code

- Install dependencies with `npm ci` (or `npm install` if lockfile is missing).
- Start dev server: `npm run dev`
- Build for CI/production: `npm run build`

## Notes

- The app entrypoint is React (`src/main.tsx`, `src/app/App.tsx`).
- `src/stores/*` intentionally use Svelte stores for reactive store utilities and are kept as part of this codebase.
  