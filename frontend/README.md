# PackCheck — Frontend

**Next.js 16 web dashboard** for the PackCheck smart hotel luggage-cart management system.

> **Full technical documentation:** [`documentation/frontend.md`](../documentation/frontend.md)  
> **Component reference:** [`documentation/components.md`](../documentation/components.md)  
> **Project root:** [`README.md`](../README.md)

---

## Stack

| | |
|---|---|
| Framework | Next.js 16 (App Router) |
| Language | TypeScript |
| Styling | TailwindCSS v4 |
| 3D / WebGL | Three.js + React Three Fiber |
| Auth | JWT + `AuthContext` (mock) |
| Scroll | Lenis |

---

## Quick Start

**Prerequisites:** Node.js ≥ 18

```bash
npm install
```

Copy the env template and configure:

```bash
cp .env.example .env.local
# Set NEXT_PUBLIC_API_BASE_URL=http://localhost:8080
```

> See [`.env.example`](.env.example) for all available variables.

Run the dev server:

```bash
npm run dev
```

Dashboard opens at **http://localhost:3000**

---

## Key Scripts

| Command | Description |
|---|---|
| `npm run dev` | Start development server (hot reload) |
| `npm run build` | Production build |
| `npm run start` | Start production server |
| `npm run lint` | ESLint check |
| `npm run test` | Run tests (watch mode) |
| `npm run test:ci` | Run tests (single pass, CI) |

---

## Deployment

See [`DEPLOYMENT.md`](DEPLOYMENT.md) for full deployment instructions and environment variable requirements.
