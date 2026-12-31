# PackCheck — Documentation

This folder is the single source of truth for all project documentation: product requirements, technical specs, component references, routing details, and a full chronological change log.

---

## Files

### 📋 [`changelog.md`](changelog.md)
**The main change log and AI execution guide.**

The most detailed document in this folder. Tracks every production change made to the frontend — what was added, removed, or redesigned, and in which file. Also written as a structured AI execution guide so any AI coding assistant can reproduce changes identically. Updated each session with a summary of modifications.

> Start here if you want to understand what changed and why.

---

### 📖 [`frontend.md`](frontend.md)
**Master frontend technical reference (v4.0.0).**

The authoritative architecture document for the frontend. Covers:
- Product overview and target users
- Full Next.js App Router architecture
- Technology stack (Next.js 16, React 19, TypeScript, TailwindCSS v4, Three.js)
- Theme system and design tokens
- Authentication flow (`AuthContext`, JWT, Google OAuth2)
- Operational state engine and data flow
- API integration strategy

> Read this before touching the frontend codebase.

---

### 🧩 [`components.md`](components.md)
**Technical specification for every React component.**

Documents all active frontend components with:
- File location
- Purpose and responsibility
- Which pages/components use it
- Dependencies
- Current status (Active / Deprecated)
- Key props and sub-views

Companion to [`frontend.md`](frontend.md).

---

### 🗺️ Routes & Page Architecture
All routing information — route inventory, access rules, auth-redirect behavior, and the global layout provider cascade — is documented in **[`frontend.md`](frontend.md) §4 (Application Routes), §5 (Pre-Login Experience), §6 (Post-Login Experience), and §3 (Global Layout)**.

---

### 🔌 [`firmware.md`](firmware.md)
**Cart firmware architecture & device guide (ESP-IDF v0.15).**

Feature comparison with the old Arduino firmware, task and module architecture, how a task flows on the cart, power management, connectivity, signed OTA updates, provisioning, test status and known limitations.

> Read this before touching `firmware/`.

---

### 📡 [`mqtt-contract.md`](mqtt-contract.md)
**MQTT contract between carts and backend.**

Topics, payloads, retain rules, when the cart sends status, OTA states and the backend checklist.

---

### 🔐 [`mqtt-security.md`](mqtt-security.md)
**Per-cart MQTT identities, broker ACLs & credential lifecycle.**

Deterministic naming (`cart-h<hotelId>-<cartId>`), deny-by-default EMQX/Mosquitto ACL matrix, provisioning, credential rotation (`mqtt-rotate`), revocation, and live broker acceptance checklist.

---

### 🏗️ [`structure.md`](structure.md)
**File system and directory architecture specification.**

A full annotated directory tree of the entire repository explaining the role of every folder and key file. Covers all three sub-projects: [`backend/`](../backend/), [`firmware/`](../firmware/), and [`frontend/`](../frontend/).

---

### 📄 [`prd.txt`](prd.txt)
**Product Requirements Document — plain text copy.**

Extracted text of the PRD (v1.3, 11 August 2026). Contains the full product vision, problem statement, target users, functional and non-functional requirements, success metrics, hardware baseline, and risk register. Use this as the ground truth for *what* PackCheck is supposed to do.

> 🔒 **Do not edit.** This is a reference copy. The canonical source is [`prd.docx`](prd.docx).

---

### 📎 [`prd.docx`](prd.docx)
**Product Requirements Document — original Word document.**

The locked, formatted source of the PRD. Open in Microsoft Word or Google Docs to view formatting, diagrams, and appendices that may not survive plain text extraction.

> 🔒 **Do not edit.**

---

## Suggested Reading Order

| Goal | Read |
|---|---|
| Understand what the product does | [`prd.txt`](prd.txt) |
| Understand the frontend codebase | [`frontend.md`](frontend.md) |
| Find routes & page behavior | [`frontend.md`](frontend.md) §4–6 |
| Find a specific component | [`components.md`](components.md) |
| Understand the cart firmware | [`firmware.md`](firmware.md) |
| Integrate with a cart over MQTT | [`mqtt-contract.md`](mqtt-contract.md) |
| Find where a file lives | [`structure.md`](structure.md) |
| See what changed recently | [`changelog.md`](changelog.md) |
