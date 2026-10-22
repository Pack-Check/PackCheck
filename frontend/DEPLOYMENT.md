# Deployment Guide

> **See also:** [README.md](README.md) · [documentation/frontend.md](../documentation/frontend.md) · [Root README](../README.md)

## Framework Detected
- **Framework:** Next.js
- **Node.js Requirement:** 20.x or later (recommended)

## Commands
- **Install dependencies:** `npm install`
- **Development server:** `npm run dev`
- **Production build:** `npm run build`

## Output Directory
- The static files will be generated in the `out/` directory. This folder should be served by your static web server.

## Environment Variables
The application requires the following environment variables. A [`.env.example`](.env.example) has been provided.
- `NEXT_PUBLIC_API_BASE_URL`: The backend API endpoint (Currently `http://13.60.10.2`)

## SPA Routing / Fallback Configuration
Because this is a Next.js application exported as static HTML files (`output: "export"`), the web server (Nginx, Apache, AWS S3/CloudFront, etc.) needs to map clean URLs to `.html` files. 
For example, `/dashboard` should serve `/dashboard.html`. If a route is missing, it should fall back to `/404.html`.

## Security
No API keys, credentials, or secrets have been hardcoded. Authentication passes JWT tokens in the `Authorization` header securely via the API base URL.

## Clean Deployment Package
A clean deployment ZIP file `packcheck-frontend-deploy-ready.zip` has been generated containing only source code and configuration files. It explicitly excludes `node_modules`, `.next`, and other cache folders.
