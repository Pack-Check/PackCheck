"use client";

import React, { createContext, useContext, useState, useEffect, useRef } from "react";
import { ref, onValue, off, update, type DataSnapshot } from "firebase/database";
import { rtdb } from "@/lib/firebase";
import {
  Cart,
  Floor,
  Manager,
  OperationalRequest,
  HotelConfig,
  getHotelConfig,
  saveHotelConfig,
  getManagers,
  saveManagers,
  getCarts,
  saveCarts,
  getFloors,
  saveFloors,
  getRequests,
  saveRequests,
  getNextRequestStage
} from "@/lib/mockDb";
import { DEFAULT_ROYAL_RITIS_HOTEL_DATA, parseRoyalRitisHotelRequests } from "@/lib/hotelData";
import { createAliasCoordinator } from "@/lib/receptionAlerts";
import {
  getCartStatusPath,
  getCartStatusRootPath,
  getLegacyCartStatusPath,
  isRecord,
  parsePositiveHotelId,
} from "@/lib/cartStatus";
import { API_BASE_URL } from "@/lib/apiConfig";

export interface User {
  id: string; // email for admin, managerId for manager
  name: string;
  role: "admin" | "manager";
}

interface AuthContextType {
  user: User | null;
  isAuthenticated: boolean;
  isAuthOpen: boolean;
  setIsAuthOpen: (open: boolean) => void;
  login: (id: string, name: string, role: "admin" | "manager", hotelName?: string, hotelId?: number) => void;
  logout: () => void;

  // Hotel Setup
  hotelConfig: HotelConfig;
  setupHotel: (profile: Pick<HotelConfig, "hotelName" | "city" | "state" | "country" | "areaCode">, floorsCount: number) => void;
  updateHotelConfig: (config: HotelConfig) => void;

  // Carts Operations
  carts: Cart[];
  addCart: (id: string) => void;
  removeCart: (id: string) => void;
  updateCartStatus: (id: string, status: Cart["status"]) => void;

  // Floors Operations
  floors: Floor[];
  addFloor: (floorNumber: number) => void;
  removeFloor: (id: string) => void;

  // Managers Operations
  managers: Manager[];
  createManager: (managerId: string, password: string, name?: string) => Manager;
  editManager: (id: string, managerId: string, password: string) => void;
  disableManager: (id: string) => void;
  enableManager: (id: string) => void;
  deleteManager: (id: string) => void;
  resetManagerPassword: (id: string, password?: string) => string;

  // Requests & Notifications Operations
  requests: OperationalRequest[];
  latestFirebaseNotification: OperationalRequest | null;
  createRequest: (cart: Cart, reqFloor: number, reqRoom: string) => void;
  addNotification: (reqFloor: number, reqRoom: string, typeOrReason?: string) => OperationalRequest;
  advanceRequestForCart: (cartId: string) => void;
  updateRequestStatus: (id: string, status: "Completed" | "Cancelled") => void;
  assignCartToRequest: (requestId: string, cartId: string) => void;
  clearRoomRequestInFirebase: (floorNum: number | null, roomStr: string | null | undefined) => Promise<void>;
}

const AuthContext = createContext<AuthContextType | undefined>(undefined);

// Module-level constant — not recreated on every render
const DEFAULT_CONFIG: HotelConfig = {
  hotelName: "", city: "", state: "", country: "", areaCode: "",
  floorsCount: 0, cartsCount: 0, setupCompleted: false, isConfigured: false,
};

function isBackendCart(value: unknown): value is { cartId: string; mode?: string } {
  return isRecord(value)
    && typeof value.cartId === "string"
    && (value.mode === undefined || typeof value.mode === "string");
}

export function AuthProvider({ children }: { children: React.ReactNode }) {
  const [user, setUser] = useState<User | null>(null);
  const [isAuthOpen, setIsAuthOpen] = useState(false);

  // Operations state
  const [hotelConfig, setHotelConfigState] = useState<HotelConfig>(DEFAULT_CONFIG);
  const [carts, setCartsState] = useState<Cart[]>([]);
  const [floors, setFloorsState] = useState<Floor[]>([]);
  const [managers, setManagersState] = useState<Manager[]>([]);
  const [requests, setRequestsState] = useState<OperationalRequest[]>([]);
  const [latestFirebaseNotification, setLatestFirebaseNotification] = useState<OperationalRequest | null>(null);
  const clearingRoomsRef = useRef<Map<string, number>>(new Map());
  const cartListenersRef = useRef<Array<() => void>>([]);

  const resolveCurrentHotelId = (): number | undefined =>
    parsePositiveHotelId(hotelConfig.hotelId) ??
    (typeof window !== "undefined"
      ? parsePositiveHotelId(localStorage.getItem("pack_check_hotel_id"))
      : undefined);

  const resolveCartStatusPath = (cartId: string): string | null => {
    const namespacedPath = getCartStatusPath(resolveCurrentHotelId(), cartId);
    if (namespacedPath) return namespacedPath;
    if (process.env.NEXT_PUBLIC_LEGACY_CART_STATUS_FALLBACK === "true") {
      return getLegacyCartStatusPath(cartId);
    }
    return null;
  };

  const writeCartStatusUpdate = (
    cartId: string,
    updates: Record<string, unknown>,
    warnMessage?: string
  ) => {
    try {
      const cartPath = resolveCartStatusPath(cartId);
      if (cartPath) {
        update(ref(rtdb, cartPath), updates).catch(() => {});
      }
    } catch (e) {
      if (warnMessage) {
        console.warn(warnMessage, e);
      }
    }
  };

  useEffect(() => {
    return () => {
      cartListenersRef.current.forEach((unsub) => unsub());
      cartListenersRef.current = [];
    };
  }, []);

  // Load operational data and authentication on mount
  useEffect(() => {
    const loadStoredState = window.setTimeout(() => {
      // 1. Auth check
      const storedUser = localStorage.getItem("pack_check_user");
      if (storedUser) {
        try {
          setUser(JSON.parse(storedUser));
        } catch {
          localStorage.removeItem("pack_check_user");
        }
      }

      // 2. Load DB values
      const loadedRequests = getRequests();
      const initialRequests = loadedRequests.length > 0
        ? loadedRequests
        : parseRoyalRitisHotelRequests(DEFAULT_ROYAL_RITIS_HOTEL_DATA, []);

      const loadedCarts = getCarts();
      const reconciledCarts = loadedCarts.map(cart => {
        const hasPending = initialRequests.some(r => r.cartId === cart.id && r.status === "Pending");
        if (!hasPending && cart.occupancy === "OCCUPIED") {
          return { ...cart, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch" };
        }
        return cart;
      });

      const loadedConfig = getHotelConfig();
      const storedHotelId = parsePositiveHotelId(localStorage.getItem("pack_check_hotel_id"));
      if (!loadedConfig.hotelId && storedHotelId !== undefined) {
        loadedConfig.hotelId = storedHotelId;
      }
      const storedHotelName = localStorage.getItem("pack_check_hotel_name");
      if (!loadedConfig.hotelName && storedHotelName) {
        loadedConfig.hotelName = storedHotelName;
      }
      if (!loadedConfig.hotelName) {
        loadedConfig.hotelName = "RoyalRitis";
      }

      setHotelConfigState(loadedConfig);
      setCartsState(reconciledCarts);
      setFloorsState(getFloors());
      setManagersState(getManagers());
      setRequestsState(initialRequests);
      saveRequests(initialRequests);
      saveCarts(reconciledCarts);
    }, 0);

    return () => window.clearTimeout(loadStoredState);
  }, []);

  // Firebase listener for Hotels/[hotelName] room requests connected to Request Activity
  useEffect(() => {
    const rawHotelName = hotelConfig.hotelName || (typeof window !== "undefined" ? localStorage.getItem("pack_check_hotel_name") : null) || "RoyalRitis";
    const trimmedName = rawHotelName.trim();
    if (!trimmedName) return;

    // Primary key as received from backend, plus sanitized key without spaces
    const primaryKey = trimmedName.replace(/[\.\#\$\[\]]/g, "");
    const compactKey = primaryKey.replace(/\s+/g, "");
    const unsubscribes: Array<() => void> = [];

    const usesCompact = compactKey && compactKey !== primaryKey;
    const sourceCount = usesCompact ? 2 : 1;

    const coordinator = createAliasCoordinator({
      sourceCount,
      saveRequests,
      setRequestsState,
      clearingRooms: clearingRoomsRef.current,
      onAlert: (changedReq) => {
        setLatestFirebaseNotification({ ...changedReq });
        if (typeof window !== "undefined") {
          window.dispatchEvent(
            new CustomEvent("packcheck:firebase_notification", { detail: changedReq })
          );
        }
      },
    });

    const makeFirebaseHandler = (aliasIndex: number) => {
      const handle = coordinator.createAliasHandler(aliasIndex);
      return (snapshot: DataSnapshot) => handle(snapshot.val());
    };

    // Connect to Firebase Hotels -> primary hotel key
    const primaryRef = ref(rtdb, `Hotels/${primaryKey}`);
    const primaryListener = onValue(
      primaryRef,
      makeFirebaseHandler(0),
      (error) => {
        console.warn(`Hotels/${primaryKey} RTDB read error, using local dataset:`, error);
      }
    );
    unsubscribes.push(() => off(primaryRef, "value", primaryListener));

    // Also connect to compact key without spaces if different (e.g. Royal Ritis vs RoyalRitis)
    if (usesCompact) {
      const compactRef = ref(rtdb, `Hotels/${compactKey}`);
      const compactListener = onValue(
        compactRef,
        makeFirebaseHandler(1),
        (error) => {
          console.warn(`Hotels/${compactKey} RTDB read error, using local dataset:`, error);
        }
      );
      unsubscribes.push(() => off(compactRef, "value", compactListener));
    }

    return () => {
      unsubscribes.forEach((unsub) => unsub());
    };
  }, [hotelConfig.hotelName, user]);

  // Firebase integration for carts — hotel-namespaced Realtime Database cartStatus connection
  useEffect(() => {
    const unsubscribes: Array<() => void> = [];
    let activeSession = true;
    const abortController = new AbortController();
    let registeredCarts: Array<{ cartId: string; mode?: string }> = [];
    let registeredCartsLoaded = false;
    let latestCartStatusSnapshot: Record<string, unknown> = {};
    const liveStatusByCart = new Map<string, Record<string, unknown>>();
    const normalizeCartId = (value?: string) =>
      (value || "").trim().toUpperCase();

    const effectiveHotelId =
      parsePositiveHotelId(hotelConfig.hotelId) ??
      (typeof window !== "undefined"
        ? parsePositiveHotelId(localStorage.getItem("pack_check_hotel_id"))
        : undefined);
    const token = typeof window !== "undefined" ? localStorage.getItem("pack_check_token") : null;

    const reconcileRegisteredCarts = () => {
      setCartsState((prev) => {
        const reconciled = registeredCarts.map((apiCart) => {
          const norm = normalizeCartId(apiCart.cartId);
          const rawVal = liveStatusByCart.get(norm);
          const existing = prev.find((cart) =>
            normalizeCartId(cart.id) === norm
          );

          if (rawVal) {
            const occStr = String(rawVal.occupancy ?? "").trim().toUpperCase();
            const taskStatus = typeof rawVal.taskStatus === "string" ? rawVal.taskStatus : "";
            const taskId = typeof rawVal.taskId === "string" && rawVal.taskId.trim()
              ? rawVal.taskId.trim()
              : undefined;
            const refused = typeof rawVal.refused === "string" && rawVal.refused.trim()
              ? rawVal.refused.trim().toUpperCase()
              : undefined;
            const reqFloor =
              typeof rawVal.requestedFloor === "number"
                ? rawVal.requestedFloor
                : (typeof rawVal.reqFloor === "number" ? rawVal.reqFloor : existing?.reqFloor);
            const reqRoom =
              typeof rawVal.requestedRoom === "string" && rawVal.requestedRoom
                ? rawVal.requestedRoom
                : (typeof rawVal.reqRoom === "string" && rawVal.reqRoom ? rawVal.reqRoom : existing?.reqRoom);

            return {
              id: apiCart.cartId,
              name: apiCart.cartId,
              floor: typeof rawVal.floor === "number" ? rawVal.floor : (existing?.floor ?? 1),
              status: apiCart.mode === "MAINTENANCE" ||
                String(rawVal.status ?? "").toLowerCase() === "maintenance"
                ? "Maintenance" as const
                : "Active" as const,
              occupancy: occStr === "EMPTY" || occStr === "AVAILABLE"
                ? "AVAILABLE" as const
                : "OCCUPIED" as const,
              currentTask: taskStatus === "IDLE"
                ? "Ready for dispatch"
                : (taskStatus || existing?.currentTask || "Ready for dispatch"),
              taskId,
              refused,
              battery: typeof rawVal.battery === "number" ? rawVal.battery : (existing?.battery ?? 100),
              motion: rawVal.motion ? String(rawVal.motion).trim().toUpperCase() : (existing?.motion ?? "STATIONARY"),
              reqFloor: taskStatus === "IDLE" ? undefined : reqFloor,
              reqRoom: taskStatus === "IDLE" ? undefined : reqRoom,
            };
          }

          return existing ?? {
            id: apiCart.cartId,
            name: apiCart.cartId,
            floor: 1,
            status: apiCart.mode === "MAINTENANCE" ? "Maintenance" as const : "Active" as const,
            occupancy: "AVAILABLE" as const,
            currentTask: "Ready for dispatch",
            battery: 100
          };
        });

        saveCarts(reconciled);
        return reconciled;
      });
    };

    const refreshLiveCartStatuses = () => {
      if (!registeredCartsLoaded) return;

      const registeredIds = new Set(
        registeredCarts.map((cart) => normalizeCartId(cart.cartId))
      );
      liveStatusByCart.clear();

      const idleCartNorms = new Set<string>();
      Object.entries(latestCartStatusSnapshot).forEach(([cartKey, rawVal]) => {
        if (!isRecord(rawVal)) return;
        if (effectiveHotelId !== undefined && rawVal.hotelId !== undefined && rawVal.hotelId !== null) {
          if (parsePositiveHotelId(rawVal.hotelId) !== effectiveHotelId) return;
        }
        const cartId = typeof rawVal.cartId === "string" && rawVal.cartId ? rawVal.cartId : cartKey;
        const norm = normalizeCartId(cartId);
        if (!registeredIds.has(norm)) return;

        liveStatusByCart.set(norm, rawVal);
        const hasRefusal = typeof rawVal.refused === "string" && rawVal.refused.trim().length > 0;
        if (rawVal.taskStatus === "IDLE" && !hasRefusal) idleCartNorms.add(norm);
      });

      if (idleCartNorms.size > 0) {
        const currentReqs = getRequests();
        const hasActive = currentReqs.some((r) => {
          const rNorm = normalizeCartId(r.cartId);
          return rNorm && idleCartNorms.has(rNorm) && r.status === "Pending";
        });
        if (hasActive) {
          const updatedReqs = currentReqs.map((r) => {
            const rNorm = normalizeCartId(r.cartId);
            if (rNorm && idleCartNorms.has(rNorm) && r.status === "Pending") {
              return { ...r, status: "Completed" as const, actionState: "Completed" as const };
            }
            return r;
          });
          saveRequests(updatedReqs);
          setRequestsState(updatedReqs);
        }
      }
    };

    reconcileRegisteredCarts();

    // Direct RTDB subscription scoped to the hotel's cartStatus/{hotelId} namespace.
    const namespacedRootPath = getCartStatusRootPath(effectiveHotelId);
    const rtdbPath =
      namespacedRootPath ??
      (process.env.NEXT_PUBLIC_LEGACY_CART_STATUS_FALLBACK === "true" ? "cartStatus" : null);

    if (rtdbPath) {
      const hotelCartsRef = ref(rtdb, rtdbPath);
      const allCartsListener = onValue(
        hotelCartsRef,
        (snapshot) => {
          if (!activeSession) return;
          const data = snapshot.val();
          latestCartStatusSnapshot = isRecord(data) ? data : {};
          refreshLiveCartStatuses();
          reconcileRegisteredCarts();
        },
        (error) => {
          console.warn(`RTDB ${rtdbPath} subscription error:`, error);
        }
      );
      unsubscribes.push(() => off(hotelCartsRef, "value", allCartsListener));
    } else if (token && effectiveHotelId === undefined) {
      // Backfill hotelId for sessions signed in prior to hotel-namespaced RTDB paths
      fetch(`${API_BASE_URL}/packcheck/configuration/current`, {
        headers: { Authorization: `Bearer ${token}` },
        signal: abortController.signal
      })
        .then((res) => (res.ok ? res.json() : null))
        .then((cfg: unknown) => {
          if (!activeSession || !isRecord(cfg)) return;
          const discoveredHotelId = parsePositiveHotelId(cfg.hotelId);
          if (discoveredHotelId === undefined) return;
          localStorage.setItem("pack_check_hotel_id", String(discoveredHotelId));
          setHotelConfigState((prev) => {
            const updated: HotelConfig = {
              ...prev,
              hotelId: discoveredHotelId,
              ...(typeof cfg.hotelName === "string" && cfg.hotelName ? { hotelName: cfg.hotelName } : {}),
            };
            saveHotelConfig(updated);
            return updated;
          });
        })
        .catch(() => {});
    }

    // 2. Optional backend carts sync if token is available
    if (token) {
      fetch(`${API_BASE_URL}/packcheck/carts`, {
        headers: { Authorization: `Bearer ${token}` },
        signal: abortController.signal
      })
        .then((res) => (res.ok ? res.json() : null))
        .then((apiCarts: unknown) => {
          if (!activeSession) return;
          registeredCarts = Array.isArray(apiCarts)
            ? apiCarts.filter(isBackendCart)
            : [];
          registeredCartsLoaded = true;
          refreshLiveCartStatuses();
          reconcileRegisteredCarts();
        })
        .catch(() => {
          if (!activeSession) return;
          registeredCarts = [];
          registeredCartsLoaded = true;
          refreshLiveCartStatuses();
          reconcileRegisteredCarts();
        });
    } else {
      registeredCartsLoaded = true;
    }

    return () => {
      activeSession = false;
      abortController.abort();
      unsubscribes.forEach((unsub) => unsub());
    };
  }, [user, hotelConfig.hotelId]);

  const login = (id: string, name: string, role: "admin" | "manager", hotelName?: string, hotelId?: number) => {
    const newUser: User = { id, name, role };
    setUser(newUser);
    localStorage.setItem("pack_check_user", JSON.stringify(newUser));

    let effectiveHotelName = hotelName;
    if (!effectiveHotelName && typeof window !== "undefined") {
      effectiveHotelName = localStorage.getItem("pack_check_hotel_name") || undefined;
    }

    let effectiveHotelId = parsePositiveHotelId(hotelId);
    if (effectiveHotelId === undefined && typeof window !== "undefined") {
      effectiveHotelId = parsePositiveHotelId(localStorage.getItem("pack_check_hotel_id"));
    }

    if (effectiveHotelName || effectiveHotelId !== undefined) {
      if (effectiveHotelName) {
        localStorage.setItem("pack_check_hotel_name", effectiveHotelName);
      }
      if (effectiveHotelId !== undefined) {
        localStorage.setItem("pack_check_hotel_id", String(effectiveHotelId));
      }
      const currentConfig = getHotelConfig();
      const updatedConfig: HotelConfig = {
        ...currentConfig,
        ...(effectiveHotelId !== undefined ? { hotelId: effectiveHotelId } : {}),
        ...(effectiveHotelName ? { hotelName: effectiveHotelName } : {}),
        setupCompleted: true,
        isConfigured: true
      };
      saveHotelConfig(updatedConfig);
      setHotelConfigState(updatedConfig);
    } else {
      setHotelConfigState(getHotelConfig());
    }

    // Reload state for the new user session
    const loadedRequests = getRequests();
    const loadedCarts = getCarts();
    const reconciledCarts = loadedCarts.map(cart => {
      const hasPending = loadedRequests.some(r => r.cartId === cart.id && r.status === "Pending");
      if (!hasPending && cart.occupancy === "OCCUPIED") {
        return { ...cart, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch" };
      }
      return cart;
    });

    setCartsState(reconciledCarts);
    setFloorsState(getFloors());
    setManagersState(getManagers());
    setRequestsState(loadedRequests);
    saveCarts(reconciledCarts);
  };

  const logout = () => {
    cartListenersRef.current.forEach((unsub) => unsub());
    cartListenersRef.current = [];
    setUser(null);
    localStorage.removeItem("pack_check_user");
    localStorage.removeItem("pack_check_token");
    localStorage.removeItem("pack_check_hotel_id");
    // Clear state in memory
    setHotelConfigState(DEFAULT_CONFIG);
    setCartsState([]);
    setFloorsState([]);
    setManagersState([]);
    setRequestsState([]);
  };

  // Hotel Setup
  const setupHotel = (profile: Pick<HotelConfig, "hotelName" | "city" | "state" | "country" | "areaCode">, floorsCount: number) => {
    const cartsCount = 0;
    const newConfig: HotelConfig = {
      ...profile,
      floorsCount,
      cartsCount,
      setupCompleted: true,
      isConfigured: true
    };
    setHotelConfigState(newConfig);
    saveHotelConfig(newConfig);

    // Automatically seed floors based on floorsCount
    const newFloors: Floor[] = [];
    for (let i = 1; i <= floorsCount; i++) {
      newFloors.push({
        id: `FLR-${i}`,
        floorNumber: i
      });
    }
    setFloorsState(newFloors);
    saveFloors(newFloors);

    // Note: Carts are no longer automatically seeded; cartsCount is initialized to 0.
    setCartsState([]);
    saveCarts([]);
  };

  const updateHotelConfig = (config: HotelConfig) => {
    setHotelConfigState(config);
    saveHotelConfig(config);
  };

  // Carts Operations
  const addCart = (id: string) => {
    const newCart: Cart = {
      id,
      name: id,
      floor: 1,
      status: "Active",
      occupancy: "AVAILABLE",
      currentTask: "Ready for dispatch",
      battery: 100
    };
    setCartsState(prev => [...prev, newCart]);

    const cartPath = resolveCartStatusPath(id);
    if (cartPath) {
      const cartRef = ref(rtdb, cartPath);
      const listener = onValue(cartRef, (snapshot) => {
        const data = snapshot.val();
        if (data) {
          setCartsState(prev => prev.map(c => {
            if (c.id === id) {
              return {
                ...c,
                floor: data.floor ?? c.floor ?? 1,
                status: c.status === "Maintenance" ? "Maintenance" : "Active",
                occupancy: (String(data.occupancy).toUpperCase() === "EMPTY" || String(data.occupancy).toUpperCase() === "AVAILABLE") ? "AVAILABLE" : "OCCUPIED",
                currentTask: data.taskStatus === "IDLE" ? "Ready for dispatch" : (data.taskStatus || c.currentTask),
                battery: typeof data.battery === "number" ? data.battery : (c.battery || 100),
                motion: data.motion || "STATIONARY"
              };
            }
            return c;
          }));
        }
      });
      cartListenersRef.current.push(() => off(cartRef, "value", listener));
    }

    setHotelConfigState(prev => {
      const updatedConfig = { ...prev, cartsCount: prev.cartsCount + 1 };
      saveHotelConfig(updatedConfig);
      return updatedConfig;
    });
  };

  const removeCart = (id: string) => {
    const updated = carts.filter(c => c.id !== id);
    setCartsState(updated);
    saveCarts(updated);

    // Keep hotelConfig count synchronized
    const updatedConfig = { ...hotelConfig, cartsCount: updated.length };
    setHotelConfigState(updatedConfig);
    saveHotelConfig(updatedConfig);
  };

  const updateCartStatus = (id: string, status: Cart["status"]) => {
    const updated = carts.map(c => (
      c.id === id
        ? {
            ...c,
            status,
            currentTask: status === "Maintenance" ? "Maintenance review" : status === "Idle" ? "Awaiting assignment" : "Ready for dispatch"
          }
        : c
    ));
    setCartsState(updated);
    saveCarts(updated);
  };

  // Floors Operations
  const addFloor = (floorNumber: number) => {
    // Check if floor number already exists
    if (floors.some(f => f.floorNumber === floorNumber)) return;

    const newFloor: Floor = {
      id: `FLR-${floorNumber}`,
      floorNumber
    };
    // Sort floors by number
    const updated = [...floors, newFloor].sort((a, b) => a.floorNumber - b.floorNumber);
    setFloorsState(updated);
    saveFloors(updated);

    // Keep hotelConfig count synchronized
    const updatedConfig = { ...hotelConfig, floorsCount: updated.length };
    setHotelConfigState(updatedConfig);
    saveHotelConfig(updatedConfig);
  };

  const removeFloor = (id: string) => {
    const updated = floors.filter(f => f.id !== id);
    setFloorsState(updated);
    saveFloors(updated);

    // Keep hotelConfig count synchronized
    const updatedConfig = { ...hotelConfig, floorsCount: updated.length };
    setHotelConfigState(updatedConfig);
    saveHotelConfig(updatedConfig);
  };

  // Managers Operations
  const createManager = (managerId: string, password: string, name?: string) => {
    const normalizedId = managerId.trim();
    const newManager: Manager = {
      id: normalizedId,
      name: name || "Bellboy Head",
      phoneNumber: "",
      status: "Active",
      passwordText: password
    };

    const updated = managers.some((manager) => manager.id === normalizedId)
      ? managers.map((manager) => (manager.id === normalizedId ? newManager : manager))
      : [...managers, newManager];
    setManagersState(updated);
    saveManagers(updated);
    return newManager;
  };

  const editManager = (id: string, managerId: string, password: string) => {
    const normalizedId = managerId.trim();
    const updated = managers.map(m => (
      m.id === id
        ? { ...m, id: normalizedId, passwordText: password }
        : m
    ));
    setManagersState(updated);
    saveManagers(updated);
  };

  const disableManager = (id: string) => {
    const updated = managers.map(m => (m.id === id ? { ...m, status: "Inactive" as const } : m));
    setManagersState(updated);
    saveManagers(updated);
  };

  const enableManager = (id: string) => {
    const updated = managers.map(m => (m.id === id ? { ...m, status: "Active" as const } : m));
    setManagersState(updated);
    saveManagers(updated);
  };

  const deleteManager = (id: string) => {
    const updated = managers.filter(m => m.id !== id);
    setManagersState(updated);
    saveManagers(updated);
  };

  const resetManagerPassword = (id: string, password?: string) => {
    const chars = "abcdefghijklmnopqrstuvwxyz0123456789";
    let newPass = password || "";
    if (!newPass) {
      for (let i = 0; i < 8; i++) {
        newPass += chars.charAt(Math.floor(Math.random() * chars.length));
      }
    }

    const updated = managers.map(m => (m.id === id ? { ...m, passwordText: newPass } : m));
    setManagersState(updated);
    saveManagers(updated);
    return newPass;
  };

  // Requests Operations
  const createRequest = (cart: Cart, reqFloor: number, reqRoom: string) => {
    const nextId = requests.length + 1;
    const reason = `Floor ${reqFloor}, Room ${reqRoom}`;
    const newRequest: OperationalRequest = {
      id: `REQ-${String(nextId).padStart(3, "0")}`,
      managerId: user?.id || "ADMIN",
      managerName: user?.name || "Administrator",
      title: `Cart ${cart.id} requested`,
      description: reason,
      status: "Pending",
      date: new Date().toISOString().replace("T", " ").substring(0, 16),
      floor: cart.floor,
      cartId: cart.id,
      reason,
      actionState: "Sent",
      reqFloor,
      reqRoom,
    };

    const updated = [newRequest, ...requests];
    setRequestsState(updated);
    saveRequests(updated);

    const norm = (s: string) => s.trim().toUpperCase();
    const updatedCarts = carts.map(c =>
      c.id === cart.id || norm(c.id) === norm(cart.id)
        ? { ...c, occupancy: "OCCUPIED" as const, currentTask: "Sent", reqFloor, reqRoom }
        : c
    );
    setCartsState(updatedCarts);
    saveCarts(updatedCarts);

    writeCartStatusUpdate(cart.id, {
      taskStatus: "SENT",
      requestedFloor: reqFloor,
      requestedRoom: reqRoom
    });
  };

  const addNotification = (reqFloor: number, reqRoom: string, typeOrReason?: string): OperationalRequest => {
    const nextId = requests.length + 1;
    const reason = typeOrReason || `Floor ${reqFloor}, Room ${reqRoom}`;
    const newRequest: OperationalRequest = {
      id: `NOTIF-${String(nextId).padStart(3, "0")}`,
      managerId: user?.id || "ADMIN",
      managerName: user?.name || "Administrator",
      title: typeOrReason || "Guest Service Request",
      description: reason,
      status: "Pending",
      date: new Date().toISOString().replace("T", " ").substring(0, 16),
      floor: reqFloor,
      cartId: "",
      reason,
      actionState: "Sent",
      reqFloor,
      reqRoom,
    };

    const updated = [newRequest, ...requests];
    setRequestsState(updated);
    saveRequests(updated);
    return newRequest;
  };

  const advanceRequestForCart = (cartId: string) => {
    const norm = (s: string) => s.trim().toUpperCase();
    const activeRequest = requests.find(r => (r.cartId === cartId || norm(r.cartId || "") === norm(cartId)) && r.status === "Pending");
    if (!activeRequest) return;

    const nextState: OperationalRequest["actionState"] = getNextRequestStage(activeRequest.actionState);
    const isEnding = nextState === "Completed";
    const updatedRequests = requests.map(r =>
      r.id === activeRequest.id
        ? {
            ...r,
            actionState: nextState,
            status: isEnding ? "Completed" as const : "Pending" as const,
            ...(isEnding ? { endedAt: new Date().toISOString().replace("T", " ").substring(0, 16) } : {})
          }
        : r
    );
    setRequestsState(updatedRequests);
    saveRequests(updatedRequests);

    const updatedCarts = carts.map(c =>
      c.id === cartId || norm(c.id) === norm(cartId)
        ? {
            ...c,
            occupancy: nextState === "Completed" ? ("AVAILABLE" as const) : ("OCCUPIED" as const),
            currentTask: nextState === "Completed" ? (c.status === "Maintenance" ? "Maintenance review" : "Ready for dispatch") : nextState,
            reqFloor: nextState === "Completed" ? undefined : c.reqFloor,
            reqRoom: nextState === "Completed" ? undefined : c.reqRoom,
          }
        : c
    );
    setCartsState(updatedCarts);
    saveCarts(updatedCarts);

    if (isEnding) {
      writeCartStatusUpdate(cartId, {
        taskStatus: "IDLE",
        requestedFloor: null,
        requestedRoom: null
      });
    }
  };

  const clearRoomRequestInFirebase = async (floorNum: number | null, roomStr: string | null | undefined) => {
    if (!floorNum || !roomStr) return;
    try {
      const normalizedRoom = roomStr.trim().toLowerCase().replace(/^room/i, "");
      clearingRoomsRef.current.set(`floor${floorNum}-room${normalizedRoom}`, Date.now() + 8000);

      const hotelRaw = hotelConfig.hotelName || (typeof window !== "undefined" ? localStorage.getItem("pack_check_hotel_name") : null) || "RoyalRitis";
      const primaryKey = hotelRaw.trim().replace(/[\.\#\$\[\]]/g, "");
      const compactKey = primaryKey.replace(/\s+/g, "");

      const cleanRoom = roomStr.trim();
      const roomNum = cleanRoom.replace(/^room/i, "");
      const roomKey = `room${roomNum}`;

      const hotelKeys = Array.from(new Set([primaryKey, compactKey])).filter(Boolean);
      const floorKeys = [`Floor ${floorNum}`, `floor${floorNum}`];

      for (const hKey of hotelKeys) {
        for (const fKey of floorKeys) {
          const roomRef = ref(rtdb, `Hotels/${hKey}/${fKey}/${roomKey}`);
          await update(roomRef, {
            Request: null,
            MiniBar: null
          }).catch(() => {});
        }
      }
    } catch (e) {
      console.warn("Failed to clear room request in Firebase:", e);
    }
  };

  const updateRequestStatus = (id: string, status: "Completed" | "Cancelled") => {
    const now = new Date().toISOString().replace("T", " ").substring(0, 16);
    const targetReq = requests.find(r => r.id === id);

    if (status === "Completed" && targetReq) {
      const floorNum = targetReq.reqFloor ?? targetReq.floor ?? 1;
      const roomStr = targetReq.reqRoom || targetReq.title;
      void clearRoomRequestInFirebase(floorNum, roomStr);
    }

    const updatedRequests = requests.map(r =>
      r.id === id
        ? {
            ...r,
            status,
            requestType: status === "Completed" ? "No Active Request" : r.requestType,
            miniBar: status === "Completed" ? "no" : r.miniBar,
            actionState: status === "Completed" ? ("Completed" as const) : r.actionState,
            endedAt: now
          }
        : r
    );
    setRequestsState(updatedRequests);
    saveRequests(updatedRequests);

    const cartId = targetReq?.cartId;
    if (cartId) {
      const norm = (s: string) => s.trim().toUpperCase();
      const hasOtherPending = updatedRequests.some(r => (r.cartId === cartId || norm(r.cartId || "") === norm(cartId)) && r.status === "Pending");
      if (!hasOtherPending) {
        const updatedCarts = carts.map(c =>
          c.id === cartId || norm(c.id) === norm(cartId)
            ? {
                ...c,
                occupancy: "AVAILABLE" as const,
                currentTask: c.status === "Maintenance" ? "Maintenance review" : "Ready for dispatch",
                reqFloor: undefined,
                reqRoom: undefined,
              }
            : c
        );
        setCartsState(updatedCarts);
        saveCarts(updatedCarts);

        writeCartStatusUpdate(cartId, {
          taskStatus: "IDLE",
          requestedFloor: null,
          requestedRoom: null
        });
      }
    }
  };

  const assignCartToRequest = (requestId: string, cartId: string) => {
    const targetReq = requests.find(r => r.id === requestId);
    const assignedFloor = targetReq?.reqFloor ?? targetReq?.floor ?? 1;
    const assignedRoom = targetReq?.reqRoom || targetReq?.title || "";

    if (targetReq) {
      void clearRoomRequestInFirebase(assignedFloor, assignedRoom);
    }

    const updatedRequests = requests.map(r =>
      r.id === requestId
        ? {
            ...r,
            cartId,
            requestType: "No Active Request",
            miniBar: "no",
            actionState: "Sent" as const,
          }
        : r
    );
    setRequestsState(updatedRequests);
    saveRequests(updatedRequests);

    const norm = (s: string) => s.trim().toUpperCase();
    const updatedCarts = carts.map(c =>
      c.id === cartId || norm(c.id) === norm(cartId)
        ? {
            ...c,
            currentTask: "Sent",
            reqFloor: assignedFloor,
            reqRoom: assignedRoom,
          }
        : c
    );
    setCartsState(updatedCarts);
    saveCarts(updatedCarts);

    writeCartStatusUpdate(
      cartId,
      {
        taskStatus: "SENT",
        requestedFloor: assignedFloor,
        requestedRoom: assignedRoom
      },
      "Failed to update cartStatus in RTDB on assign:"
    );
  };

  return (
    <AuthContext.Provider
      value={{
        user,
        isAuthenticated: !!user,
        isAuthOpen,
        setIsAuthOpen,
        login,
        logout,

        // Hotel Setup
        hotelConfig,
        setupHotel,
        updateHotelConfig,

        // Carts Operations
        carts,
        addCart,
        removeCart,
        updateCartStatus,

        // Floors Operations
        floors,
        addFloor,
        removeFloor,

        // Managers Operations
        managers,
        createManager,
        editManager,
        disableManager,
        enableManager,
        deleteManager,
        resetManagerPassword,

        // Requests Operations
        requests,
        latestFirebaseNotification,
        createRequest,
        addNotification,
        advanceRequestForCart,
        updateRequestStatus,
        assignCartToRequest,
        clearRoomRequestInFirebase
      }}
    >
      {children}
    </AuthContext.Provider>
  );
}

export function useAuth() {
  const context = useContext(AuthContext);
  if (context === undefined) {
    throw new Error("useAuth must be used within an AuthProvider");
  }
  return context;
}
