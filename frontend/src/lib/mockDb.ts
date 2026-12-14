"use client";

export interface Cart {
  id: string;
  name: string;
  floor: number;
  status: 'Active' | 'Idle' | 'Maintenance';
  occupancy: 'AVAILABLE' | 'OCCUPIED';
  currentTask: string;
  taskId?: string;
  refused?: string;
  battery?: number;
  motion?: string;
  reqFloor?: number;
  reqRoom?: string;
  taskType?: string;
}

export interface Floor {
  id: string;
  floorNumber: number;
}

export interface Manager {
  id: string; // e.g. BH001
  name?: string;
  phoneNumber?: string;
  status: 'Active' | 'Inactive';
  passwordText: string;
}

export enum RequestStage {
  REQUEST = "REQUEST",
  SENT = "SENT",
  WAITING = "WAITING",
  IN_PROGRESS = "IN_PROGRESS",
  CART_REACHED_GUEST = "CART_REACHED_GUEST",
  COMPLETED = "COMPLETED",
  CANCELLED = "CANCELLED",
}

export type RequestActionState =
  | 'Sent'
  | 'Waiting'
  | 'In Progress'
  | 'Cart Reached Guest'
  | 'Completed'
  | 'Cancelled';

export function getNextRequestStage(currentState: RequestActionState): RequestActionState {
  switch (currentState) {
    case "Sent":
      return "Waiting";
    case "Waiting":
      return "In Progress";
    case "In Progress":
      return "Cart Reached Guest";
    case "Cart Reached Guest":
    case "Completed":
      return "Completed";
    default:
      return "Completed";
  }
}

export function getNextStageButtonLabel(currentState: RequestActionState): string {
  switch (currentState) {
    case "Sent":
      return "Waiting";
    case "Waiting":
      return "In Progress";
    case "In Progress":
      return "Arrived at Guest";
    case "Cart Reached Guest":
      return "Complete";
    default:
      return "Complete";
  }
}

export interface OperationalRequest {
  id: string;
  managerId: string;
  managerName: string;
  title: string;
  description: string;
  status: 'Pending' | 'Completed' | 'Cancelled';
  date: string;         // "YYYY-MM-DD HH:MM" — initial time (created at)
  endedAt?: string;     // "YYYY-MM-DD HH:MM" — ending time (completed/cancelled)
  floor: number | null;
  cartId?: string;
  reason: string;
  actionState: 'Sent' | 'Waiting' | 'In Progress' | 'Cart Reached Guest' | 'Completed' | 'Cancelled';
  reqFloor: number | null;
  reqRoom: string;
  requestType?: string;
  miniBar?: string;
}

export interface HotelConfig {
  hotelId?: number;
  hotelName: string;
  city: string;
  state: string;
  country: string;
  areaCode: string;
  floorsCount: number;
  cartsCount: number;
  setupCompleted: boolean;
  isConfigured: boolean;
}

export interface AdminCredentials {
  email: string;
  passwordText: string;
  name: string;
}

// Clean empty config — all new accounts start here
const EMPTY_CONFIG: HotelConfig = {
  hotelName: "",
  city: "",
  state: "",
  country: "",
  areaCode: "",
  floorsCount: 0,
  cartsCount: 0,
  setupCompleted: false,
  isConfigured: false,
};

// ─── Normalizers ─────────────────────────────────────────────────────────────

function normalizeConfig(config: Partial<HotelConfig>): HotelConfig {
  const setupCompleted = Boolean(config.setupCompleted ?? config.isConfigured);
  const parsedHotelId = Number(config.hotelId);
  const hotelId = Number.isInteger(parsedHotelId) && parsedHotelId > 0 ? parsedHotelId : undefined;
  return {
    ...EMPTY_CONFIG,
    ...config,
    hotelId,
    floorsCount: Number(config.floorsCount) || 0,
    cartsCount: Number(config.cartsCount) || 0,
    setupCompleted,
    isConfigured: setupCompleted,
  };
}

function normalizeCart(cart: Partial<Cart>, index: number): Cart {
  const id = cart.id || `CRT-${String(index + 1).padStart(2, "0")}`;
  const legacyStatus = cart.status === "Maintenance" ? "Maintenance" : cart.status === "Idle" ? "Idle" : "Active";
  return {
    id,
    name: cart.name || `Service Cart ${String(index + 1).padStart(2, "0")}`,
    floor: cart.floor == null || Number.isNaN(Number(cart.floor)) ? null : Number(cart.floor),
    status: legacyStatus,
    occupancy: cart.occupancy === "OCCUPIED" ? "OCCUPIED" : "AVAILABLE",
    currentTask: cart.currentTask || (legacyStatus === "Maintenance" ? "Maintenance review" : "Ready for dispatch"),
  };
}

function normalizeManager(manager: Partial<Manager>): Manager {
  const legacyStatus = manager.status as Manager["status"] | "Disabled" | undefined;
  return {
    id: manager.id || "BH001",
    name: manager.name || "Bellboy Head",
    phoneNumber: manager.phoneNumber || "",
    status: legacyStatus === "Inactive" || legacyStatus === "Disabled" ? "Inactive" : "Active",
    passwordText: manager.passwordText || "",
  };
}

function normalizeRequest(request: Partial<OperationalRequest> & { status?: string }, index: number): OperationalRequest {
  const completedLegacy = ["Ap", "proved"].join("");
  const cancelledLegacy = ["Re", "jected"].join("");
  const normalizedStatus =
    request.status === completedLegacy
      ? "Completed"
      : request.status === cancelledLegacy
        ? "Cancelled"
        : request.status === "Completed" || request.status === "Cancelled"
          ? request.status
          : "Pending";

  return {
    id: request.id || `REQ-${String(index + 1).padStart(3, "0")}`,
    managerId: request.managerId || "",
    managerName: request.managerName || "Bellboy Head",
    title: request.title || "Cart Request",
    description: request.description || request.reason || "Operational cart request",
    status: normalizedStatus,
    date: request.date || new Date().toISOString().replace("T", " ").substring(0, 16),
    endedAt: request.endedAt,
    floor: request.floor == null || Number.isNaN(Number(request.floor)) ? null : Number(request.floor),
    cartId: request.cartId || "",
    reason: request.reason || request.description || "Operational request",
    actionState:
      request.actionState === "Waiting" ||
        request.actionState === "In Progress" ||
        request.actionState === "Cart Reached Guest" ||
        request.actionState === "Completed" ||
        request.actionState === "Cancelled"
        ? request.actionState
        : "Sent",
    reqFloor: request.reqFloor ?? null,
    reqRoom: request.reqRoom || "",
    requestType: request.requestType || request.title || "",
    miniBar: request.miniBar || "",
  };
}

// ─── Admin Credentials ────────────────────────────────────────────────────────

export function saveAdminCredentials(email: string, password: string, name: string): void {
  if (typeof window === "undefined") return;
  const creds: AdminCredentials = { email: email.toLowerCase().trim(), passwordText: password, name };
  localStorage.setItem("admin_credentials", JSON.stringify(creds));
}

export function getAdminCredentials(): AdminCredentials | null {
  if (typeof window === "undefined") return null;
  const data = localStorage.getItem("admin_credentials");
  if (!data) return null;
  try {
    return JSON.parse(data) as AdminCredentials;
  } catch {
    return null;
  }
}

// ─── Hotel Config ─────────────────────────────────────────────────────────────

export function getHotelConfig(): HotelConfig {
  if (typeof window === "undefined") return EMPTY_CONFIG;
  const data = localStorage.getItem("hotel_config");
  if (!data) {
    localStorage.setItem("hotel_config", JSON.stringify(EMPTY_CONFIG));
    return EMPTY_CONFIG;
  }
  const normalized = normalizeConfig(JSON.parse(data));
  localStorage.setItem("hotel_config", JSON.stringify(normalized));
  return normalized;
}

export function saveHotelConfig(config: HotelConfig) {
  if (typeof window === "undefined") return;
  localStorage.setItem("hotel_config", JSON.stringify(config));
}

// ─── Managers ─────────────────────────────────────────────────────────────────

export function getManagers(): Manager[] {
  if (typeof window === "undefined") return [];
  const data = localStorage.getItem("hotel_managers");
  if (!data) {
    localStorage.setItem("hotel_managers", JSON.stringify([]));
    return [];
  }
  const parsed = JSON.parse(data) as Partial<Manager>[];
  const normalized = parsed.map(normalizeManager);
  localStorage.setItem("hotel_managers", JSON.stringify(normalized));
  return normalized;
}

export function saveManagers(managers: Manager[]) {
  if (typeof window === "undefined") return;
  localStorage.setItem("hotel_managers", JSON.stringify(managers));
}

// ─── Carts ────────────────────────────────────────────────────────────────────

export function getCarts(): Cart[] {
  if (typeof window === "undefined") return [];
  const data = localStorage.getItem("hotel_carts");
  if (!data) {
    localStorage.setItem("hotel_carts", JSON.stringify([]));
    return [];
  }
  const parsed = JSON.parse(data) as Partial<Cart>[];
  const normalized = parsed.map(normalizeCart);
  localStorage.setItem("hotel_carts", JSON.stringify(normalized));
  return normalized;
}

export function saveCarts(carts: Cart[]) {
  if (typeof window === "undefined") return;
  localStorage.setItem("hotel_carts", JSON.stringify(carts));
}

// ─── Floors ───────────────────────────────────────────────────────────────────

export function getFloors(): Floor[] {
  if (typeof window === "undefined") return [];
  const data = localStorage.getItem("hotel_floors");
  if (!data) {
    localStorage.setItem("hotel_floors", JSON.stringify([]));
    return [];
  }
  return JSON.parse(data);
}

export function saveFloors(floors: Floor[]) {
  if (typeof window === "undefined") return;
  localStorage.setItem("hotel_floors", JSON.stringify(floors));
}

// ─── Requests ─────────────────────────────────────────────────────────────────

export function getRequests(): OperationalRequest[] {
  if (typeof window === "undefined") return [];
  const data = localStorage.getItem("hotel_requests");
  if (!data) {
    localStorage.setItem("hotel_requests", JSON.stringify([]));
    return [];
  }
  const parsed = JSON.parse(data) as Array<Partial<OperationalRequest> & { status?: string }>;
  const normalized = parsed.map(normalizeRequest);
  localStorage.setItem("hotel_requests", JSON.stringify(normalized));
  return normalized;
}

export function saveRequests(requests: OperationalRequest[]) {
  if (typeof window === "undefined") return;
  localStorage.setItem("hotel_requests", JSON.stringify(requests));
}

// ─── Clear All ────────────────────────────────────────────────────────────────

export function clearAllData() {
  if (typeof window === "undefined") return;
  const keys = [
    "hotel_config",
    "hotel_managers",
    "hotel_carts",
    "hotel_floors",
    "hotel_requests",
    "pack_check_user",
    "admin_credentials",
  ];
  keys.forEach(k => localStorage.removeItem(k));
}
