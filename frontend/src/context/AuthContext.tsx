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
  login: (id: string, name: string, role: "admin" | "manager", hotelName?: string) => void;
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

function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === "object" && value !== null;
}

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
    let initialLoadsCount = 0;

    const handleSnapshot = (snapshot: DataSnapshot) => {
      const data = snapshot.val();
      if (data && typeof data === "object") {
        const prev = getRequests();
        const synced = parseRoyalRitisHotelRequests(data, prev);
        saveRequests(synced);
        setRequestsState(synced);

        // If a new write happens in Firebase after the initial subscription load
        if (initialLoadsCount > 0) {
          const now = Date.now();
          const prevMap = new Map(prev.map((p) => [p.id, p]));
          const changedReq = synced.find((s) => {
            // 1. Must be an active, Pending request
            if (s.status !== "Pending") return false;

            // 2. Must not be empty or cleared (writing null)
            if (
              !s.title ||
              s.title === "No Active Request" ||
              s.requestType === "No Active Request" ||
              s.title.toLowerCase().includes("no active")
            ) {
              return false;
            }

            // 3. Must not be a room that was recently cleared or completed by staff
            const cleanRoom = (s.reqRoom || "").trim().toLowerCase().replace(/^room/i, "");
            const roomKey = `floor${s.reqFloor ?? s.floor}-room${cleanRoom}`;
            const mutedUntil = clearingRoomsRef.current.get(roomKey);
            if (mutedUntil && now < mutedUntil) {
              return false;
            }

            // 4. Must be genuinely new or updated with an active guest order
            const p = prevMap.get(s.id);
            if (!p) return true; // Brand new incoming request from guest
            if (p.status !== "Pending") return true; // Re-opened request

            // Check if guest updated the request title or ordered minibar
            const titleChanged = p.title !== s.title && s.title !== "No Active Request";
            const miniBarTurnedOn = p.miniBar !== s.miniBar && s.miniBar === "yes";
            return titleChanged || miniBarTurnedOn;
          });

          // ONLY notify if an actual new/updated pending request was found!
          // NEVER fall back to old, cleared, or completed requests!
          if (changedReq) {
            setLatestFirebaseNotification({ ...changedReq });
            if (typeof window !== "undefined") {
              window.dispatchEvent(
                new CustomEvent("packcheck:firebase_notification", { detail: changedReq })
              );
            }
          }
        }

        initialLoadsCount++;
      }
    };

    // Connect to Firebase Hotels -> "that hotel"
    const primaryRef = ref(rtdb, `Hotels/${primaryKey}`);
    const primaryListener = onValue(
      primaryRef,
      handleSnapshot,
      (error) => {
        console.warn(`Hotels/${primaryKey} RTDB read error, using local dataset:`, error);
      }
    );
    unsubscribes.push(() => off(primaryRef, "value", primaryListener));

    // Also connect to compact key without spaces if different (e.g. Royal Ritis vs RoyalRitis)
    if (compactKey && compactKey !== primaryKey) {
      const compactRef = ref(rtdb, `Hotels/${compactKey}`);
      const compactListener = onValue(
        compactRef,
        handleSnapshot,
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

  // Firebase integration for carts — direct Realtime Database cartStatus connection
  useEffect(() => {
    const unsubscribes: Array<() => void> = [];

    // 1. Direct Realtime Database subscription to /cartStatus
    const allCartsRef = ref(rtdb, "cartStatus");
    const allCartsListener = onValue(
      allCartsRef,
      (snapshot) => {
        const data = snapshot.val();
        if (isRecord(data)) {
          // 1. Complete pending requests for idle carts cleanly outside setCartsState
          const idleCartNorms = new Set<string>();
          Object.entries(data).forEach(([cartKey, rawVal]) => {
            if (!isRecord(rawVal)) return;
            if (rawVal.taskStatus === "IDLE") {
              const cartId = typeof rawVal.cartId === "string" && rawVal.cartId ? rawVal.cartId : cartKey;
              idleCartNorms.add(cartId.replace(/[^a-zA-Z0-9]/g, "").toLowerCase());
            }
          });

          if (idleCartNorms.size > 0) {
            const currentReqs = getRequests();
            const hasActive = currentReqs.some((r) => {
              const rNorm = r.cartId?.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
              return rNorm && idleCartNorms.has(rNorm) && r.status === "Pending";
            });
            if (hasActive) {
              const updatedReqs = currentReqs.map((r) => {
                const rNorm = r.cartId?.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
                if (rNorm && idleCartNorms.has(rNorm) && r.status === "Pending") {
                  return { ...r, status: "Completed" as const, actionState: "Completed" as const };
                }
                return r;
              });
              saveRequests(updatedReqs);
              setRequestsState(updatedReqs);
            }
          }

          // 2. Purely update cartsState
          setCartsState((prev) => {
            const updated = [...prev];

            Object.entries(data).forEach(([cartKey, rawVal]) => {
              if (!isRecord(rawVal)) return;
              const cartId = typeof rawVal.cartId === "string" && rawVal.cartId ? rawVal.cartId : cartKey;
              const normKey = cartId.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();

              const occStr = String(rawVal.occupancy ?? "").trim().toUpperCase();
              const isAvailable = occStr === "EMPTY" || occStr === "AVAILABLE";
              const taskStatus = typeof rawVal.taskStatus === "string" ? rawVal.taskStatus : "";
              const taskStr =
                taskStatus === "IDLE"
                  ? "Ready for dispatch"
                  : (taskStatus || "Ready for dispatch");
              const motionStr = rawVal.motion
                ? String(rawVal.motion).trim().toUpperCase()
                : "STATIONARY";
              const batteryVal =
                typeof rawVal.battery === "number" ? rawVal.battery : 100;
              const floorVal =
                typeof rawVal.floor === "number" ? rawVal.floor : 1;
              const isMaint =
                rawVal.mode === "MAINTENANCE" ||
                String(rawVal.status ?? "").toLowerCase() === "maintenance";

              const idx = updated.findIndex((c) => {
                const cNorm = c.id.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
                return c.id === cartId || cNorm === normKey;
              });

              const reqFloorVal =
                typeof rawVal.requestedFloor === "number"
                  ? rawVal.requestedFloor
                  : (typeof rawVal.reqFloor === "number" ? rawVal.reqFloor : undefined);
              const reqRoomVal =
                typeof rawVal.requestedRoom === "string" && rawVal.requestedRoom
                  ? rawVal.requestedRoom
                  : (typeof rawVal.reqRoom === "string" && rawVal.reqRoom ? rawVal.reqRoom : undefined);
              const isCartIdle = taskStatus === "IDLE";

              if (idx >= 0) {
                updated[idx] = {
                  ...updated[idx],
                  floor: floorVal,
                  battery: batteryVal,
                  motion: motionStr,
                  occupancy: isAvailable ? "AVAILABLE" : "OCCUPIED",
                  currentTask: taskStr,
                  status: isMaint ? "Maintenance" : "Active",
                  reqFloor: isCartIdle ? undefined : (reqFloorVal ?? updated[idx].reqFloor),
                  reqRoom: isCartIdle ? undefined : (reqRoomVal ?? updated[idx].reqRoom),
                };
              } else {
                updated.push({
                  id: cartId,
                  name: cartId,
                  floor: floorVal,
                  status: isMaint ? "Maintenance" : "Active",
                  occupancy: isAvailable ? "AVAILABLE" : "OCCUPIED",
                  currentTask: taskStr,
                  battery: batteryVal,
                  motion: motionStr,
                  reqFloor: isCartIdle ? undefined : reqFloorVal,
                  reqRoom: isCartIdle ? undefined : reqRoomVal,
                });
              }
            });

            saveCarts(updated);
            return updated;
          });
        }
      },
      (error) => {
        console.warn("RTDB cartStatus subscription error:", error);
      }
    );
    unsubscribes.push(() => off(allCartsRef, "value", allCartsListener));

    // 2. Optional backend carts sync if token is available
    const token = typeof window !== "undefined" ? localStorage.getItem("pack_check_token") : null;
    if (token) {
      fetch(`${API_BASE_URL}/packcheck/carts`, {
        headers: { Authorization: `Bearer ${token}` }
      })
        .then((res) => (res.ok ? res.json() : null))
        .then((apiCarts: unknown) => {
          if (Array.isArray(apiCarts) && apiCarts.length > 0) {
            setCartsState((prev) => {
              const updated = [...prev];
              apiCarts.filter(isBackendCart).forEach((apiCart) => {
                const idx = updated.findIndex((c) => c.id === apiCart.cartId);
                if (idx >= 0) {
                  if (apiCart.mode === "MAINTENANCE") {
                    updated[idx] = { ...updated[idx], status: "Maintenance" };
                  }
                } else {
                  updated.push({
                    id: apiCart.cartId,
                    name: apiCart.cartId,
                    floor: 1,
                    status: apiCart.mode === "MAINTENANCE" ? "Maintenance" : "Active",
                    occupancy: "AVAILABLE",
                    currentTask: "Ready for dispatch",
                    battery: 100
                  });
                }
              });
              saveCarts(updated);
              return updated;
            });
          }
        })
        .catch(() => {});
    }

    return () => {
      unsubscribes.forEach((unsub) => unsub());
    };
  }, [user]);

  const login = (id: string, name: string, role: "admin" | "manager", hotelName?: string) => {
    const newUser: User = { id, name, role };
    setUser(newUser);
    localStorage.setItem("pack_check_user", JSON.stringify(newUser));

    let effectiveHotelName = hotelName;
    if (!effectiveHotelName && typeof window !== "undefined") {
      effectiveHotelName = localStorage.getItem("pack_check_hotel_name") || undefined;
    }

    if (effectiveHotelName) {
      localStorage.setItem("pack_check_hotel_name", effectiveHotelName);
      const currentConfig = getHotelConfig();
      const updatedConfig: HotelConfig = {
        ...currentConfig,
        hotelName: effectiveHotelName,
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
    setUser(null);
    localStorage.removeItem("pack_check_user");
    localStorage.removeItem("pack_check_token");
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

    const cartRef = ref(rtdb, `cartStatus/${id}`);
    onValue(cartRef, (snapshot) => {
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

    const norm = (s: string) => s.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
    const updatedCarts = carts.map(c =>
      c.id === cart.id || norm(c.id) === norm(cart.id)
        ? { ...c, occupancy: "OCCUPIED" as const, currentTask: "Sent", reqFloor, reqRoom }
        : c
    );
    setCartsState(updatedCarts);
    saveCarts(updatedCarts);

    try {
      const normKey = norm(cart.id);
      const cartKey = normKey.startsWith("cart") ? normKey : `cart${normKey.replace(/\D/g, "").padStart(2, "0")}`;
      const updates = {
        taskStatus: "SENT",
        requestedFloor: reqFloor,
        requestedRoom: reqRoom
      };
      update(ref(rtdb, `cartStatus/${cartKey}`), updates).catch(() => {});
      if (cart.id !== cartKey) {
        update(ref(rtdb, `cartStatus/${cart.id}`), updates).catch(() => {});
      }
    } catch {}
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
    const norm = (s: string) => s.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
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
      try {
        const normKey = norm(cartId);
        const cartKey = normKey.startsWith("cart") ? normKey : `cart${normKey.replace(/\D/g, "").padStart(2, "0")}`;
        const updates = {
          taskStatus: "IDLE",
          requestedFloor: null,
          requestedRoom: null
        };
        update(ref(rtdb, `cartStatus/${cartKey}`), updates).catch(() => {});
        if (cartId !== cartKey) {
          update(ref(rtdb, `cartStatus/${cartId}`), updates).catch(() => {});
        }
      } catch {}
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
      const norm = (s: string) => s.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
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

        try {
          const normKey = norm(cartId);
          const cartKey = normKey.startsWith("cart") ? normKey : `cart${normKey.replace(/\D/g, "").padStart(2, "0")}`;
          const updates = {
            taskStatus: "IDLE",
            requestedFloor: null,
            requestedRoom: null
          };
          update(ref(rtdb, `cartStatus/${cartKey}`), updates).catch(() => {});
          if (cartId !== cartKey) {
            update(ref(rtdb, `cartStatus/${cartId}`), updates).catch(() => {});
          }
        } catch {}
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

    const norm = (s: string) => s.replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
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

    try {
      const normKey = norm(cartId);
      const cartKey = normKey.startsWith("cart") ? normKey : `cart${normKey.replace(/\D/g, "").padStart(2, "0")}`;
      const updates = {
        taskStatus: "SENT",
        requestedFloor: assignedFloor,
        requestedRoom: assignedRoom
      };
      update(ref(rtdb, `cartStatus/${cartKey}`), updates).catch(() => {});
      if (cartId !== cartKey) {
        update(ref(rtdb, `cartStatus/${cartId}`), updates).catch(() => {});
      }
    } catch (e) {
      console.warn("Failed to update cartStatus in RTDB on assign:", e);
    }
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
