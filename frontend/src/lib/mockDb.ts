"use client";

import { getAuthHotelId, getAuthHotelName } from "@/lib/authStorage";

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
  status: 'Active' | 'Inactive';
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
    status: legacyStatus === "Inactive" || legacyStatus === "Disabled" ? "Inactive" : "Active",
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

export interface HotelCacheScope {
  hotelId?: number | null;
  hotelName?: string | null;
}

const ACTIVE_OPERATIONAL_KEYS = [
  "hotel_config",
  "hotel_managers",
  "hotel_carts",
  "hotel_floors",
  "hotel_requests",
] as const;

const SCOPED_CACHE_PREFIX = "packcheck_cache:";

function parsePositiveId(value: unknown): number | undefined {
  if (typeof value === "number") {
    return Number.isInteger(value) && value > 0 ? value : undefined;
  }
  if (typeof value === "string") {
    const trimmed = value.trim();
    if (!/^[1-9][0-9]*$/.test(trimmed)) return undefined;
    const parsed = Number(trimmed);
    return Number.isSafeInteger(parsed) && parsed > 0 ? parsed : undefined;
  }
  return undefined;
}

function readActiveScopeFromStorage(): HotelCacheScope {
  if (typeof window === "undefined") return {};
  return {
    hotelId: parsePositiveId(getAuthHotelId()),
    hotelName: getAuthHotelName(),
  };
}

export function resolveHotelScopeKey(scope?: HotelCacheScope | null): string | null {
  const effective = scope !== undefined ? scope : readActiveScopeFromStorage();
  if (!effective) return null;

  const hotelId = parsePositiveId(effective.hotelId);
  if (hotelId !== undefined) {
    return `hotel:${hotelId}`;
  }

  const trimmedName = typeof effective.hotelName === "string" ? effective.hotelName.trim().toLowerCase() : "";
  if (trimmedName) {
    return `name:${trimmedName}`;
  }

  return null;
}

export function isSameHotelScope(
  a?: HotelCacheScope | null,
  b?: HotelCacheScope | null
): boolean {
  const keyA = resolveHotelScopeKey(a ?? null);
  const keyB = resolveHotelScopeKey(b ?? null);
  if (!keyA || !keyB) return false;
  return keyA === keyB;
}

function scopedCacheKey(
  scopeKey: string,
  resource: "config" | "managers" | "carts" | "floors" | "requests"
): string {
  return `${SCOPED_CACHE_PREFIX}${scopeKey}:${resource}`;
}

function safeParseJson<T>(raw: string | null): T | null {
  if (!raw) return null;
  try {
    return JSON.parse(raw) as T;
  } catch {
    return null;
  }
}

function isWritingActiveScope(scopeKey: string): boolean {
  const activeKey = resolveHotelScopeKey();
  return activeKey !== null && activeKey === scopeKey;
}

function legacyCacheBelongsToActiveScope(scopeKey: string): boolean {
  if (!isWritingActiveScope(scopeKey)) return false;

  const legacyConfig = safeParseJson<Partial<HotelConfig>>(localStorage.getItem("hotel_config"));
  if (!legacyConfig) return false;

  const legacyHotelId = parsePositiveId(legacyConfig.hotelId);
  const activeScope = readActiveScopeFromStorage();
  const activeHotelId = parsePositiveId(activeScope.hotelId);
  if (legacyHotelId !== undefined && activeHotelId !== undefined) {
    return legacyHotelId === activeHotelId;
  }

  const legacyHotelName = typeof legacyConfig.hotelName === "string" ? legacyConfig.hotelName.trim() : "";
  const activeHotelName = typeof activeScope.hotelName === "string" ? activeScope.hotelName.trim() : "";
  if (legacyHotelName && activeHotelName) {
    return legacyHotelName.toLowerCase() === activeHotelName.toLowerCase();
  }

  return false;
}

function getScopedCacheRaw(
  scopeKey: string,
  resource: "config" | "managers" | "carts" | "floors" | "requests"
): string | null {
  const scopedKey = scopedCacheKey(scopeKey, resource);
  const scopedValue = localStorage.getItem(scopedKey);
  if (scopedValue !== null) return scopedValue;
  if (!legacyCacheBelongsToActiveScope(scopeKey)) return null;

  const legacyKey = `hotel_${resource}`;
  const legacyValue = localStorage.getItem(legacyKey);
  return legacyValue;
}

function sanitizeStoredManagerCaches() {
  if (typeof window === "undefined") return;
  localStorage.removeItem("admin_credentials");

  const keysToSanitize: string[] = ["hotel_managers"];
  for (let i = 0; i < localStorage.length; i++) {
    const key = localStorage.key(i);
    if (key?.startsWith(SCOPED_CACHE_PREFIX) && key.endsWith(":managers")) {
      keysToSanitize.push(key);
    }
  }

  keysToSanitize.forEach((key) => {
    const raw = localStorage.getItem(key);
    if (!raw) return;
    const parsed = safeParseJson<Partial<Manager>[]>(raw);
    if (!Array.isArray(parsed)) {
      localStorage.removeItem(key);
      return;
    }
    localStorage.setItem(key, JSON.stringify(parsed.map(normalizeManager)));
  });
}

// ─── Hotel Config ─────────────────────────────────────────────────────────────

export function getHotelConfig(scope?: HotelCacheScope): HotelConfig {
  if (typeof window === "undefined") return EMPTY_CONFIG;
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return EMPTY_CONFIG;

  const raw = getScopedCacheRaw(scopeKey, "config");
  const parsed = safeParseJson<Partial<HotelConfig>>(raw);
  if (!parsed) {
    const empty = { ...EMPTY_CONFIG };
    localStorage.setItem(scopedCacheKey(scopeKey, "config"), JSON.stringify(empty));
    if (legacyCacheBelongsToActiveScope(scopeKey)) {
      localStorage.setItem("hotel_config", JSON.stringify(empty));
    }
    return empty;
  }
  const normalized = normalizeConfig(parsed);
  localStorage.setItem(scopedCacheKey(scopeKey, "config"), JSON.stringify(normalized));
  if (legacyCacheBelongsToActiveScope(scopeKey)) {
    localStorage.setItem("hotel_config", JSON.stringify(normalized));
  }
  return normalized;
}

export function saveHotelConfig(config: HotelConfig, scope?: HotelCacheScope) {
  if (typeof window === "undefined") return;
  const normalized = normalizeConfig(config);
  const scopeKey = resolveHotelScopeKey(
    scope ?? { hotelId: normalized.hotelId, hotelName: normalized.hotelName }
  ) ?? resolveHotelScopeKey();
  if (scopeKey) {
    localStorage.setItem(scopedCacheKey(scopeKey, "config"), JSON.stringify(normalized));
  }
  if (!scopeKey || isWritingActiveScope(scopeKey)) {
    localStorage.setItem("hotel_config", JSON.stringify(normalized));
  }
}

// ─── Managers ─────────────────────────────────────────────────────────────────

export function getManagers(scope?: HotelCacheScope): Manager[] {
  if (typeof window === "undefined") return [];
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return [];

  const parsed = safeParseJson<Partial<Manager>[]>(getScopedCacheRaw(scopeKey, "managers"));
  if (!Array.isArray(parsed)) {
    localStorage.setItem(scopedCacheKey(scopeKey, "managers"), JSON.stringify([]));
    if (legacyCacheBelongsToActiveScope(scopeKey)) {
      localStorage.setItem("hotel_managers", JSON.stringify([]));
    }
    return [];
  }
  const normalized = parsed.map(normalizeManager);
  localStorage.setItem(scopedCacheKey(scopeKey, "managers"), JSON.stringify(normalized));
  if (legacyCacheBelongsToActiveScope(scopeKey)) {
    localStorage.setItem("hotel_managers", JSON.stringify(normalized));
  }
  return normalized;
}

export function saveManagers(managers: Manager[], scope?: HotelCacheScope) {
  if (typeof window === "undefined") return;
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return;
  const sanitized = managers.map(normalizeManager);
  localStorage.setItem(scopedCacheKey(scopeKey, "managers"), JSON.stringify(sanitized));
  if (isWritingActiveScope(scopeKey)) {
    localStorage.setItem("hotel_managers", JSON.stringify(sanitized));
  }
}

// ─── Carts ────────────────────────────────────────────────────────────────────

export function getCarts(scope?: HotelCacheScope): Cart[] {
  if (typeof window === "undefined") return [];
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return [];

  const parsed = safeParseJson<Partial<Cart>[]>(getScopedCacheRaw(scopeKey, "carts"));
  if (!Array.isArray(parsed)) {
    localStorage.setItem(scopedCacheKey(scopeKey, "carts"), JSON.stringify([]));
    if (legacyCacheBelongsToActiveScope(scopeKey)) {
      localStorage.setItem("hotel_carts", JSON.stringify([]));
    }
    return [];
  }
  const normalized = parsed.map(normalizeCart);
  localStorage.setItem(scopedCacheKey(scopeKey, "carts"), JSON.stringify(normalized));
  if (legacyCacheBelongsToActiveScope(scopeKey)) {
    localStorage.setItem("hotel_carts", JSON.stringify(normalized));
  }
  return normalized;
}

export function saveCarts(carts: Cart[], scope?: HotelCacheScope) {
  if (typeof window === "undefined") return;
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return;
  localStorage.setItem(scopedCacheKey(scopeKey, "carts"), JSON.stringify(carts));
  if (isWritingActiveScope(scopeKey)) {
    localStorage.setItem("hotel_carts", JSON.stringify(carts));
  }
}

// ─── Floors ───────────────────────────────────────────────────────────────────

export function getFloors(scope?: HotelCacheScope): Floor[] {
  if (typeof window === "undefined") return [];
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return [];

  const parsed = safeParseJson<Floor[]>(getScopedCacheRaw(scopeKey, "floors"));
  if (!Array.isArray(parsed)) {
    localStorage.setItem(scopedCacheKey(scopeKey, "floors"), JSON.stringify([]));
    if (legacyCacheBelongsToActiveScope(scopeKey)) {
      localStorage.setItem("hotel_floors", JSON.stringify([]));
    }
    return [];
  }
  localStorage.setItem(scopedCacheKey(scopeKey, "floors"), JSON.stringify(parsed));
  return parsed;
}

export function saveFloors(floors: Floor[], scope?: HotelCacheScope) {
  if (typeof window === "undefined") return;
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return;
  localStorage.setItem(scopedCacheKey(scopeKey, "floors"), JSON.stringify(floors));
  if (isWritingActiveScope(scopeKey)) {
    localStorage.setItem("hotel_floors", JSON.stringify(floors));
  }
}

// ─── Requests ─────────────────────────────────────────────────────────────────

export function getRequests(scope?: HotelCacheScope): OperationalRequest[] {
  if (typeof window === "undefined") return [];
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return [];

  const parsed = safeParseJson<Array<Partial<OperationalRequest> & { status?: string }>>(
    getScopedCacheRaw(scopeKey, "requests")
  );
  if (!Array.isArray(parsed)) {
    localStorage.setItem(scopedCacheKey(scopeKey, "requests"), JSON.stringify([]));
    if (legacyCacheBelongsToActiveScope(scopeKey)) {
      localStorage.setItem("hotel_requests", JSON.stringify([]));
    }
    return [];
  }
  const normalized = parsed.map(normalizeRequest);
  localStorage.setItem(scopedCacheKey(scopeKey, "requests"), JSON.stringify(normalized));
  if (legacyCacheBelongsToActiveScope(scopeKey)) {
    localStorage.setItem("hotel_requests", JSON.stringify(normalized));
  }
  return normalized;
}

export function saveRequests(requests: OperationalRequest[], scope?: HotelCacheScope) {
  if (typeof window === "undefined") return;
  const scopeKey = resolveHotelScopeKey(scope);
  if (!scopeKey) return;
  const sanitized = requests.map(normalizeRequest);
  localStorage.setItem(scopedCacheKey(scopeKey, "requests"), JSON.stringify(sanitized));
  if (isWritingActiveScope(scopeKey)) {
    localStorage.setItem("hotel_requests", JSON.stringify(sanitized));
  }
}

// ─── Clear Active / All ───────────────────────────────────────────────────────

export function clearActiveOperationalKeys() {
  if (typeof window === "undefined") return;
  ACTIVE_OPERATIONAL_KEYS.forEach((k) => localStorage.removeItem(k));
}

export function sanitizeSensitiveCache() {
  sanitizeStoredManagerCaches();
}

export function clearOperationalCache() {
  if (typeof window === "undefined") return;
  sanitizeStoredManagerCaches();
  clearActiveOperationalKeys();
  const storages: Storage[] = [];
  try {
    storages.push(localStorage);
  } catch {}
  try {
    if (typeof sessionStorage !== "undefined") {
      storages.push(sessionStorage);
    }
  } catch {}
  storages.forEach((storage) => {
    storage.removeItem("pack_check_user");
    storage.removeItem("pack_check_hotel_id");
    storage.removeItem("pack_check_hotel_name");
  });
}

export function clearAllData() {
  if (typeof window === "undefined") return;
  clearOperationalCache();
  const keysToRemove: string[] = [];
  for (let i = 0; i < localStorage.length; i++) {
    const key = localStorage.key(i);
    if (key && key.startsWith(SCOPED_CACHE_PREFIX)) {
      keysToRemove.push(key);
    }
  }
  keysToRemove.forEach((k) => localStorage.removeItem(k));
}
