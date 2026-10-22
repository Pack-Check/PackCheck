"use client";

import React, { useState, useMemo, useEffect, useRef } from "react";
import PackCheckBrand from "@/components/layout/PackCheckBrand";
import { motion, AnimatePresence } from "framer-motion";
import {
  Activity,
  ArrowDown,
  ArrowUp,
  Building2,
  CheckCircle2,
  ChevronLeft,
  ChevronRight,
  ChevronsLeft,
  ChevronsRight,
  Clock,
  Copy,
  Edit3,
  Eye,
  EyeOff,
  Filter,
  Globe,
  Hash,
  LogOut,
  Map as MapIcon,
  MapPin,
  MoreHorizontal,
  Plus,
  Search,
  Send,
  Trash2,
  User as UserIcon,
  Wrench,
  X,
  AlertTriangle,
  Check,
  Gauge,
  RefreshCw,
  SortAsc,
  SortDesc,
  Truck,
  Bell,
  Sparkles
} from "lucide-react";
import dynamic from "next/dynamic";
import { toast } from "sonner";
import { useAuth } from "@/context/AuthContext";
import ThemeToggle from "@/components/ThemeToggle";
import NumericKeypadInput from "@/components/NumericKeypadInput";
import { API_BASE_URL } from "@/lib/apiConfig";

const ProductScene = dynamic(() => import("@/components/ProductScene"), {
  ssr: false,
  loading: () => (
    <div className="w-full h-full flex items-center justify-center text-[10px] uppercase tracking-[0.25em]" style={{ color: "var(--lux-text-faint)" }}>
      Loading 3D Model...
    </div>
  )
});

import { Cart, Floor, HotelConfig, Manager, OperationalRequest, getNextStageButtonLabel } from "@/lib/mockDb";

type WorkspaceTab = "overview" | "fleet" | "requests" | "managers" | "configuration";

const ADMIN_TABS: Array<{ id: WorkspaceTab; label: string }> = [
  { id: "overview", label: "Overview" },
  { id: "fleet", label: "Fleet Operations" },
  { id: "requests", label: "Request Activity" },
  { id: "managers", label: "Bellboy Heads Administration" },
  { id: "configuration", label: "Hotel Configuration" }
];

const MANAGER_TABS: Array<{ id: WorkspaceTab; label: string }> = [
  { id: "overview", label: "Overview" },
  { id: "fleet", label: "Fleet Operations" },
  { id: "requests", label: "Request Activity" }
];

function numberFromId(id: string) {
  const parsed = Number(id.replace(/\D/g, ""));
  return Number.isFinite(parsed) && parsed > 0 ? parsed : 1;
}

function batteryForCart(cart: Cart) {
  return cart.battery ?? 100;
}

function inputClassName() {
  return "lux-input h-12 w-full px-4 text-xs placeholder:text-[color:var(--lux-text-faint)]";
}

function selectClassName() {
  return "lux-select h-12 w-full px-4 text-xs";
}

function Field({ label, children }: { label: string; children: React.ReactNode }) {
  return (
    <label className="block">
      <span className="mb-2.5 block text-[10px] uppercase tracking-[0.28em] font-medium" style={{ color: "var(--lux-text-muted)" }}>{label}</span>
      {children}
    </label>
  );
}

function ShellButton({ active, children, onClick }: { active: boolean; children: React.ReactNode; onClick: () => void }) {
  return (
    <button
      onClick={onClick}
      className="lux-tab-btn"
      data-active={active}
      style={{ color: active ? "var(--lux-gold)" : undefined }}
    >
      {children}
    </button>
  );
}

/* ─── Premium Status Dot — replaces StatusPill ─── */
function StatusDot({ status }: { status: Cart["status"] | Cart["occupancy"] | OperationalRequest["status"] | OperationalRequest["actionState"] | Manager["status"] }) {
  let dotClass = "lux-status-dot ";
  const label = String(status);

  if (status === "Active" || status === "AVAILABLE" || status === "Completed") {
    dotClass += "lux-status-dot-green";
  } else if (status === "Pending" || status === "Idle" || status === "Sent" || status === "In Progress") {
    dotClass += "lux-status-dot-amber";
  } else if (status === "Maintenance") {
    dotClass += "lux-status-dot-gold";
  } else if (status === "OCCUPIED") {
    dotClass += "lux-status-dot-blue";
  } else {
    dotClass += "lux-status-dot-red";
  }

  return <span className={dotClass}>{label}</span>;
}

/* ─── Editorial Page Header — Premium ─── */
function EditorialHeader({ eyebrow, title, description }: { eyebrow: string; title: string; description: string }) {
  return (
    <motion.div
      initial={{ opacity: 0, y: 16 }}
      animate={{ opacity: 1, y: 0 }}
      transition={{ duration: 0.6, ease: [0.25, 0.46, 0.45, 0.94] }}
      className="mb-10"
    >
      <div className="lux-eyebrow">
        <div className="lux-accent-bar" />
        {eyebrow}
      </div>
      <h1 className="text-[32px] md:text-[38px] font-light tracking-tight leading-[1.08] mt-5" style={{ color: "var(--lux-text-primary)" }}>
        {title}
      </h1>
      <p className="mt-3 text-sm leading-relaxed max-w-2xl" style={{ color: "var(--lux-text-muted)" }}>
        {description}
      </p>
    </motion.div>
  );
}

/* ─── Gold Divider ─── */
function GoldDivider() {
  return <div className="lux-divider" />;
}

/* ─── Battery Indicator — Refined ─── */
function BatteryIndicator({ level }: { level: number }) {
  const getColor = () => {
    if (level >= 70) return "var(--lux-green)";
    if (level >= 40) return "var(--lux-amber)";
    return "var(--lux-red)";
  };

  return (
    <div className="flex items-center gap-3">
      <div className="w-20 h-2" style={{ backgroundColor: "var(--lux-border)", borderRadius: "1px" }} role="progressbar" aria-valuenow={level} aria-valuemin={0} aria-valuemax={100} aria-label="Battery level">
        <div
          className="h-full transition-all duration-500"
          style={{
            width: `${level}%`,
            backgroundColor: getColor(),
            borderRadius: "1px",
            boxShadow: `0 0 8px ${getColor()}30`
          }}
        />
      </div>
      <span className="text-[11px] font-mono font-medium" style={{ color: "var(--lux-text-muted)" }}>{level}%</span>
    </div>
  );
}

/* ─── Pagination — Refined ─── */
function Pagination({
  currentPage,
  totalPages,
  onPageChange,
  totalItems
}: {
  currentPage: number;
  totalPages: number;
  onPageChange: (page: number) => void;
  totalItems: number;
}) {
  if (totalPages <= 1) return null;

  return (
    <div className="flex items-center justify-between pt-6 mt-4" style={{ borderTop: "1px solid var(--lux-border-subtle)" }}>
      <span className="text-[11px]" style={{ color: "var(--lux-text-faint)" }}>
        {totalItems} {totalItems === 1 ? "item" : "items"}
      </span>
      <div className="flex items-center gap-2">
        <button
          onClick={() => onPageChange(1)}
          disabled={currentPage === 1}
          className="p-2 transition-colors disabled:opacity-25 hover:opacity-60"
          style={{ color: "var(--lux-text-muted)" }}
        >
          <ChevronsLeft className="h-3.5 w-3.5" strokeWidth={1.5} />
        </button>
        <button
          onClick={() => onPageChange(currentPage - 1)}
          disabled={currentPage === 1}
          className="p-2 transition-colors disabled:opacity-25 hover:opacity-60"
          style={{ color: "var(--lux-text-muted)" }}
        >
          <ChevronLeft className="h-3.5 w-3.5" strokeWidth={1.5} />
        </button>
        {Array.from({ length: totalPages }, (_, i) => i + 1).map((page) => (
          <button
            key={page}
            onClick={() => onPageChange(page)}
            className="w-8 h-8 text-[11px] font-medium transition-all"
            style={{
              color: page === currentPage ? "var(--lux-gold)" : "var(--lux-text-muted)",
              backgroundColor: page === currentPage ? "var(--lux-gold-bg)" : "transparent",
              border: page === currentPage ? "1px solid var(--lux-gold-border)" : "1px solid transparent"
            }}
          >
            {page}
          </button>
        ))}
        <button
          onClick={() => onPageChange(currentPage + 1)}
          disabled={currentPage === totalPages}
          className="p-2 transition-colors disabled:opacity-25 hover:opacity-60"
          style={{ color: "var(--lux-text-muted)" }}
        >
          <ChevronRight className="h-3.5 w-3.5" strokeWidth={1.5} />
        </button>
        <button
          onClick={() => onPageChange(totalPages)}
          disabled={currentPage === totalPages}
          className="p-2 transition-colors disabled:opacity-25 hover:opacity-60"
          style={{ color: "var(--lux-text-muted)" }}
        >
          <ChevronsRight className="h-3.5 w-3.5" strokeWidth={1.5} />
        </button>
      </div>
    </div>
  );
}

/* ─── Overview Page — Premium Command Center ─── */
function OverviewPage({ hotelConfig, carts, requests, userName }: { hotelConfig: HotelConfig; carts: Cart[]; requests: OperationalRequest[]; userName: string }) {
  const [apiCounts, setApiCounts] = useState<{ activeCarts: number; maintenanceCarts: number } | null>(null);

  useEffect(() => {
    const fetchCounts = async () => {
      const token = localStorage.getItem("pack_check_token");
      try {
        const res = await fetch(`${API_BASE_URL}/packcheck/carts/active/count`, {
          headers: token ? { "Authorization": `Bearer ${token}` } : {}
        });
        if (res.ok) {
          const data = await res.json();
          setApiCounts(data);
        }
      } catch (err) {
        console.error("Failed to fetch cart counts", err);
      }
    };
    fetchCounts();
  }, [carts.length]);

  const availableCarts = carts.filter((cart) => cart.occupancy === "AVAILABLE" && cart.status === "Active").length;
  const occupiedCarts = carts.filter((cart) => cart.occupancy === "OCCUPIED").length;
  const activeCarts = apiCounts?.activeCarts ?? carts.filter((cart) => cart.status === "Active").length;
  const maintenanceCarts = apiCounts?.maintenanceCarts ?? carts.filter((cart) => cart.status === "Maintenance").length;
  const reservedCarts = carts.filter((cart) => cart.status === "Idle").length;
  const fleetAvailability = carts.length ? Math.round((availableCarts / carts.length) * 100) : 0;
  const pendingRequests = requests.filter((r) => r.status === "Pending").length;

  return (
    <motion.div
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.5 }}
    >
      {/* Header — editorial, architectural */}
      <motion.div
        initial={{ opacity: 0, y: 16 }}
        animate={{ opacity: 1, y: 0 }}
        transition={{ duration: 0.6, ease: [0.25, 0.46, 0.45, 0.94] }}
        className="mb-12"
      >
        <div className="lux-eyebrow">
          <div className="lux-accent-bar" />
          Hotel Operations Command Center
        </div>
        <h1 className="text-[34px] md:text-[42px] font-light tracking-tight leading-[1.06] mt-5" style={{ color: "var(--lux-text-primary)" }}>
          {hotelConfig.hotelName || "Operations"}
        </h1>
        <p className="mt-2 text-base font-medium" style={{ color: "var(--lux-gold)" }}>
          Welcome, {userName}
        </p>
        <p className="mt-3 text-sm leading-relaxed max-w-2xl" style={{ color: "var(--lux-text-muted)" }}>
          Real-time fleet status and operational intelligence at a glance.
        </p>
      </motion.div>

      {/* Main composition: Fleet Status (2/3) + Active Requests (1/3) */}
      <div className="grid grid-cols-1 lg:grid-cols-3 gap-6 mb-6">
        {/* ── Live Fleet Status — integrated data panel ── */}
        <motion.div
          initial={{ opacity: 0, y: 20 }}
          animate={{ opacity: 1, y: 0 }}
          transition={{ duration: 0.5, delay: 0.1 }}
          className="lg:col-span-2 border p-7"
          style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)" }}
        >
          <div className="lux-section-title mb-8">Live Fleet Status</div>

          {/* Inline metrics — typographic, not cards */}
          <div className="grid grid-cols-1 sm:grid-cols-3 gap-6 mb-8">
            <div>
              <p className="lux-data-value-lg">{availableCarts}</p>
              <p className="lux-data-label mt-1">Available</p>
              <p className="lux-data-subtitle mt-0.5">Ready for dispatch</p>
            </div>
            <div>
              <p className="lux-data-value-lg">{occupiedCarts}</p>
              <p className="lux-data-label mt-1">Occupied</p>
              <p className="lux-data-subtitle mt-0.5">Currently in service</p>
            </div>
            <div>
              <p className="lux-data-value-lg" style={{ color: fleetAvailability >= 50 ? "var(--lux-green)" : "var(--lux-amber)" }}>
                {fleetAvailability}%
              </p>
              <p className="lux-data-label mt-1">Fleet Availability</p>
              <p className="lux-data-subtitle mt-0.5">{activeCarts} of {carts.length} active</p>
            </div>
          </div>

          {/* Fleet Distribution — refined bars */}
          <div className="space-y-4">
            {[
              { label: "Available", count: availableCarts, color: "var(--lux-green)" },
              { label: "Occupied", count: occupiedCarts, color: "var(--lux-blue)" },
              { label: "Reserved", count: reservedCarts, color: "var(--lux-amber)" },
              { label: "Maintenance", count: maintenanceCarts, color: "var(--lux-red)" }
            ].map((item) => {
              const pct = carts.length ? Math.round((item.count / carts.length) * 100) : 0;
              return (
                <div key={item.label} className="flex items-center gap-4">
                  <span className="text-[10px] uppercase tracking-[0.22em] w-20 shrink-0 font-medium" style={{ color: "var(--lux-text-muted)" }}>
                    {item.label}
                  </span>
                  <div className="flex-1 h-[5px]" style={{ backgroundColor: "var(--lux-border)" }}>
                    <motion.div
                      initial={{ width: 0 }}
                      animate={{ width: `${pct}%` }}
                      transition={{ duration: 1, ease: [0.25, 0.46, 0.45, 0.94], delay: 0.3 }}
                      className="h-full"
                      style={{ backgroundColor: item.color, opacity: 0.6 }}
                    />
                  </div>
                  <span className="text-[11px] font-mono w-8 text-right font-medium" style={{ color: "var(--lux-text-muted)" }}>
                    {item.count}
                  </span>
                </div>
              );
            })}
          </div>
        </motion.div>

        {/* ── Active Requests Panel ── */}
        <motion.div
          initial={{ opacity: 0, y: 20 }}
          animate={{ opacity: 1, y: 0 }}
          transition={{ duration: 0.5, delay: 0.2 }}
          className="border p-7"
          style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)" }}
        >
          <div className="lux-section-title mb-6">Active Requests</div>

          <div className="text-center py-6">
            <p className="text-[48px] font-light tracking-tight" style={{ color: "var(--lux-gold)" }}>
              {pendingRequests}
            </p>
            <p className="lux-data-label mt-1">Pending Requests</p>
          </div>

          <div className="space-y-2 mt-4">
            {requests.filter(r => r.status === "Pending").slice(0, 3).map((req) => (
              <div
                key={req.id}
                className="flex items-center justify-between py-2.5 px-4"
                style={{ backgroundColor: "var(--lux-gold-bg)" }}
              >
                <span className="text-[11px] font-mono" style={{ color: "var(--lux-text-secondary)" }}>
                  {req.cartId}
                </span>
                <span className="text-[10px]" style={{ color: "var(--lux-text-faint)" }}>
                  {req.reason}
                </span>
              </div>
            ))}
            {pendingRequests === 0 && (
              <p className="text-[11px] text-center py-5" style={{ color: "var(--lux-text-faint)" }}>
                No pending requests
              </p>
            )}
          </div>
        </motion.div>
      </div>

      {/* ── Secondary metrics row — compact, integrated ── */}
      <motion.div
        initial={{ opacity: 0, y: 20 }}
        animate={{ opacity: 1, y: 0 }}
        transition={{ duration: 0.5, delay: 0.3 }}
        className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-3 gap-6"
      >
        {[
          { label: "Active Carts", value: activeCarts, icon: Activity, color: "var(--lux-gold)", subtitle: "Operational status" },
          { label: "Reserved Carts", value: reservedCarts, icon: Clock, color: "var(--lux-amber)", subtitle: "Awaiting assignment" },
          { label: "Maintenance", value: maintenanceCarts, icon: Wrench, color: "var(--lux-red)", subtitle: "Service required" }
        ].map((stat, idx) => {
          const Icon = stat.icon;
          return (
            <div
              key={stat.label}
              className="flex items-center gap-5 p-5 border"
              style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)" }}
            >
              <div
                className="w-10 h-10 flex items-center justify-center shrink-0"
                style={{ color: stat.color, backgroundColor: "color-mix(in srgb, " + stat.color + " 10%, transparent)", border: "1px solid color-mix(in srgb, " + stat.color + " 25%, transparent)" }}
              >
                <Icon className="h-[18px] w-[18px]" strokeWidth={1.5} />
              </div>
              <div>
                <p className="lux-data-value-sm">{stat.value}</p>
                <p className="lux-data-label mt-0.5">{stat.label}</p>
                <p className="lux-data-subtitle">{stat.subtitle}</p>
              </div>
            </div>
          );
        })}
      </motion.div>
    </motion.div>
  );
}

/* ─── Fleet Operations Page — Premium ─── */
function FleetOperationsPage({
  carts,
  floors,
  isAdmin,
  addCart,
  removeCart,
  updateCartStatus,
  createRequest,
  advanceRequestForCart,
  requests,
  clearRoomRequestInFirebase
}: {
  carts: Cart[];
  floors: Floor[];
  isAdmin: boolean;
  addCart: (id: string) => void;
  removeCart: (id: string) => void;
  updateCartStatus: (id: string, status: Cart["status"]) => void;
  createRequest: (cart: Cart, reqFloor: number, reqRoom: string) => void;
  advanceRequestForCart: (cartId: string) => void;
  requests: OperationalRequest[];
  clearRoomRequestInFirebase?: (floorNum: number | null, roomStr: string | null | undefined) => Promise<void>;
}) {
  const [newCartId, setNewCartId] = useState("");
  const [floorFilter, setFloorFilter] = useState("All");
  const [showAddCart, setShowAddCart] = useState(false);
  const [activeActionMenuId, setActiveActionMenuId] = useState<string | null>(null);
  const [confirmDeleteCartId, setConfirmDeleteCartId] = useState<string | null>(null);
  const [isDeletingCart, setIsDeletingCart] = useState(false);
  const [isChangingModeCartId, setIsChangingModeCartId] = useState<string | null>(null);
  const [sentRequests, setSentRequests] = useState<Set<string>>(new Set());
  const [requestCart, setRequestCart] = useState<Cart | null>(null);
  const [requestFloor, setRequestFloor] = useState("");
  const [requestRoom, setRequestRoom] = useState("");
  const [requestTaskType, setRequestTaskType] = useState("CHECK_IN");
  const [statusFilter, setStatusFilter] = useState("All");
  const filterKey = `${floorFilter}|${statusFilter}`;
  const [pagination, setPagination] = useState({ filterKey, page: 1 });
  if (pagination.filterKey !== filterKey) {
    setPagination({ filterKey, page: 1 });
  }
  const currentPage = pagination.page;
  const setCurrentPage = (page: number) => setPagination({ filterKey, page });
  const itemsPerPage = 8;

  const [isAddingCart, setIsAddingCart] = useState(false);

  const addNewCart = async (event: React.FormEvent) => {
    event.preventDefault();
    const id = newCartId.trim();
    if (!id || carts.some((cart) => cart.id === id)) {
      toast.error("Use a unique cart ID.");
      return;
    }

    setIsAddingCart(true);
    try {
      const token = localStorage.getItem("pack_check_token");
      const response = await fetch(`${API_BASE_URL}/packcheck/carts`, {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { "Authorization": `Bearer ${token}` } : {})
        },
        body: JSON.stringify({ cartId: id })
      });

      if (response.ok) {
        addCart(id);
        setNewCartId("");
        setShowAddCart(false);
        toast.success("Cart added", { description: `${id} is now in fleet operations.` });
      } else {
        const errData = await response.json().catch(() => null);
        toast.error("Add Cart Failed", { description: errData?.message || "Cart is already registered with this hotel or invalid request." });
      }
    } catch (error) {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    } finally {
      setIsAddingCart(false);
    }
  };

  const handleDeleteCart = async () => {
    if (!confirmDeleteCartId) return;
    setIsDeletingCart(true);
    try {
      const token = localStorage.getItem("pack_check_token");
      const response = await fetch(`${API_BASE_URL}/packcheck/carts`, {
        method: "DELETE",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { "Authorization": `Bearer ${token}` } : {})
        },
        body: JSON.stringify({ cartId: confirmDeleteCartId })
      });

      if (response.ok || response.status === 204) {
        removeCart(confirmDeleteCartId);
        toast.success("Cart removed", { description: `${confirmDeleteCartId} has been deleted.` });
        setConfirmDeleteCartId(null);
      } else {
        const errData = await response.json().catch(() => null);
        toast.error("Delete Failed", { description: errData?.message || "Cart not found for this hotel." });
      }
    } catch (error) {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    } finally {
      setIsDeletingCart(false);
    }
  };

  const handleChangeCartMode = async (cart: Cart) => {
    const newMode = cart.status === "Maintenance" ? "ACTIVE" : "MAINTENANCE";
    setIsChangingModeCartId(cart.id);
    try {
      const token = localStorage.getItem("pack_check_token");
      const response = await fetch(`${API_BASE_URL}/packcheck/carts/mode`, {
        method: "PATCH",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { "Authorization": `Bearer ${token}` } : {})
        },
        body: JSON.stringify({ cartId: cart.id, mode: newMode })
      });

      if (response.ok || response.status === 204) {
        toast.success("Mode Updated", { description: `${cart.id} is now ${newMode.toLowerCase()}.` });
        // Optionally update locally, though Firebase should reflect it soon via MQTT
        updateCartStatus(cart.id, newMode === "MAINTENANCE" ? "Maintenance" : "Active");
      } else {
        const errData = await response.json().catch(() => null);
        toast.error("Update Failed", { description: errData?.message || "Could not update cart mode." });
      }
    } catch (error) {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    } finally {
      setIsChangingModeCartId(null);
      setActiveActionMenuId(null);
    }
  };

  useEffect(() => {
    setSentRequests(prev => {
      const updated = new Set(prev);
      let changed = false;
      for (const id of prev) {
        const cart = carts.find(c => c.id === id);
        if (cart) {
          const task = cart.currentTask ? cart.currentTask.toUpperCase() : "";
          if (task === "WAITING" || task === "IN_PROGRESS" || task === "CART_REACHED_GUEST" || task === "COMPLETED" || task === "IDLE" || task === "READY FOR DISPATCH") {
            updated.delete(id);
            changed = true;
          }
        }
      }
      return changed ? updated : prev;
    });
  }, [carts]);

  const [isSubmittingRequest, setIsSubmittingRequest] = useState(false);

  const submitRequest = async (event: React.FormEvent) => {
    event.preventDefault();
    if (!requestCart || !requestFloor.trim() || !requestRoom.trim() || !requestTaskType.trim()) return;

    setIsSubmittingRequest(true);
    try {
      const token = localStorage.getItem("pack_check_token");
      const response = await fetch(`${API_BASE_URL}/packcheck/request`, {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { "Authorization": `Bearer ${token}` } : {})
        },
        body: JSON.stringify({
          cartId: requestCart.id,
          requestedFloor: Number(requestFloor),
          requestedRoom: requestRoom.trim(),
          taskType: requestTaskType
        })
      });

      if (response.ok) {
        setSentRequests(prev => new Set(prev).add(requestCart.id));
        createRequest(requestCart, Number(requestFloor), requestRoom.trim());
        if (clearRoomRequestInFirebase) {
          void clearRoomRequestInFirebase(Number(requestFloor), requestRoom.trim());
        }
        toast.success("Request sent", { description: `${requestCart.id} has been requested.` });
        setRequestCart(null);
        setRequestFloor("");
        setRequestRoom("");
        setRequestTaskType("CHECK_IN");
      } else {
        const errText = await response.text().catch(() => null);
        toast.error("Request Failed", { description: errText || "Could not send the request." });
      }
    } catch (error) {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    } finally {
      setIsSubmittingRequest(false);
    }
  };

  const filteredCarts = useMemo(() => {
    let result = carts;
    if (floorFilter !== "All") {
      result = result.filter((c) => String(c.floor) === floorFilter);
    }
    if (statusFilter !== "All") {
      result = result.filter((c) => c.status === statusFilter);
    }
    return result;
  }, [carts, floorFilter, statusFilter]);

  const totalPages = Math.max(1, Math.ceil(filteredCarts.length / itemsPerPage));
  const safePage = Math.min(currentPage, totalPages);
  const paginatedCarts = filteredCarts.slice((safePage - 1) * itemsPerPage, safePage * itemsPerPage);

  const getRequestForCart = (cartId: string) => {
    const norm = (id?: string) => (id || "").replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
    const cNorm = norm(cartId);
    const cart = carts.find(c => c.id === cartId || norm(c.id) === cNorm);
    const task = (cart?.currentTask || "").toUpperCase();
    if (task === "IDLE" || cart?.currentTask === "Ready for dispatch") {
      return null;
    }
    return requests.find(r => {
      const rNorm = norm(r.cartId);
      return (r.cartId === cartId || (rNorm && rNorm === cNorm)) && (r.status === "Pending" || r.actionState === "Sent");
    });
  };

  return (
    <motion.div
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.5 }}
    >
      <EditorialHeader
        eyebrow="Fleet Registry"
        title="Fleet Operations"
        description="Manage your cart fleet, monitor battery levels, track occupancy, and dispatch service requests."
      />

      {/* 3D Hardware Inspection Preview Card */}
      <div
        className="mb-8 p-6 rounded-[4px] border flex flex-col lg:flex-row items-center gap-6 relative overflow-hidden backdrop-blur-sm"
        style={{
          borderColor: "var(--lux-border)",
          backgroundColor: "var(--lux-bg-card)",
          boxShadow: "var(--lux-shadow-sm)"
        }}
      >
        <div className="flex-1 space-y-2">
          <div className="flex items-center gap-2">
            <div className="w-1.5 h-1.5 rounded-full bg-[var(--lux-gold)] animate-pulse" />
            <span className="text-[9px] uppercase tracking-[0.25em] font-semibold" style={{ color: "var(--lux-gold)" }}>
              Interactive Hardware Telemetry
            </span>
          </div>
          <h3 className="text-xl font-light tracking-tight" style={{ color: "var(--lux-text-primary)" }}>
            Smart Cart Series 01
          </h3>
          <p className="text-xs max-w-xl leading-relaxed" style={{ color: "var(--lux-text-muted)" }}>
            Equipped with dual ToF occupancy sensors and real-time mesh telemetry. Click the expand icon to inspect in full 3D.
          </p>
        </div>
        <div
          className="w-full lg:w-[380px] h-[220px] rounded-[4px] border relative overflow-hidden shrink-0"
          style={{ borderColor: "var(--lux-border-subtle)", backgroundColor: "var(--lux-bg)" }}
        >
          <ProductScene />
        </div>
      </div>

      {/* Filter Bar — integrated, compact */}
      <div className="lux-filter-bar mb-8">
        <div className="lux-filter-group">
          <span className="lux-filter-label">Floor</span>
          <select
            value={floorFilter}
            onChange={(e) => setFloorFilter(e.target.value)}
            className="lux-select h-9 px-3 text-[11px] min-w-[100px]"
          >
            <option value="All">All Floors</option>
            {floors.map((f) => (
              <option key={f.id} value={String(f.floorNumber)}>Floor {f.floorNumber}</option>
            ))}
          </select>
        </div>

        <div className="lux-filter-group">
          <span className="lux-filter-label">Status</span>
          <select
            value={statusFilter}
            onChange={(e) => setStatusFilter(e.target.value)}
            className="lux-select h-9 px-3 text-[11px] min-w-[110px]"
          >
            <option value="All">All Status</option>
            <option value="Active">Active</option>
            <option value="Idle">Idle</option>
            <option value="Maintenance">Maintenance</option>
          </select>
        </div>

        <div className="flex-1" />

        {isAdmin && (
          <button
            onClick={() => setShowAddCart(true)}
            className="lux-tool-btn h-9"
          >
            <Plus className="h-3.5 w-3.5" strokeWidth={2} />
            Add Cart
          </button>
        )}
      </div>

      {/* Fleet Table — no outer border box, premium styling */}
      <div className="overflow-x-auto w-full pb-4 scrollbar-thin"><table className="lux-table-premium">
        <thead>
          <tr>
            <th>Cart ID</th>
            <th>Occupancy</th>
            <th>Floor</th>
            <th>Battery</th>
            <th>Motion</th>
            <th>Status</th>
            <th>Req. Floor</th>
            <th>Req. Room</th>
            <th>Request Action</th>
            {isAdmin && <th className="text-center">Actions</th>}
          </tr>
        </thead>
        <tbody>
          {paginatedCarts.length === 0 ? (
            <tr>
              <td colSpan={isAdmin ? 10 : 9} className="px-6 py-16 text-center">
                <p className="text-sm" style={{ color: "var(--lux-text-faint)" }}>No carts match the current filters.</p>
              </td>
            </tr>
          ) : (
            paginatedCarts.map((cart, idx) => {
              const battery = batteryForCart(cart);
              const activeRequest = getRequestForCart(cart.id);
              const isAvailable = (cart.occupancy === "AVAILABLE" || !activeRequest) && cart.status === "Active";

              return (
                <motion.tr
                  key={cart.id}
                  initial={{ opacity: 0, y: 8 }}
                  animate={{ opacity: 1, y: 0 }}
                  transition={{ duration: 0.3, delay: idx * 0.04 }}
                >
                  <td>
                    <span className="text-sm font-mono font-medium" style={{ color: "var(--lux-text-primary)" }}>{cart.id}</span>
                  </td>
                  <td>
                    <StatusDot status={cart.occupancy} />
                  </td>
                  <td>
                    <span className="text-sm" style={{ color: "var(--lux-text-secondary)" }}>Floor {cart.floor}</span>
                  </td>
                  <td>
                    <BatteryIndicator level={battery} />
                  </td>
                  <td>
                    <span className="text-xs uppercase tracking-widest font-semibold" style={{ color: cart.motion === "MOVING" ? "var(--lux-gold)" : "var(--lux-text-secondary)" }}>
                      {cart.motion || "STATIONARY"}
                    </span>
                  </td>
                  <td>
                    <StatusDot status={cart.status} />
                  </td>
                  <td>
                    <span className="text-sm" style={{ color: "var(--lux-text-secondary)" }}>
                      {(() => {
                        const taskStatus = cart.currentTask === "Ready for dispatch" || cart.currentTask?.toUpperCase() === "IDLE"
                          ? "IDLE"
                          : (cart.currentTask ? cart.currentTask.toUpperCase() : "IDLE");
                        if (taskStatus === "IDLE") return "—";
                        const floorVal = cart.reqFloor ?? activeRequest?.reqFloor ?? activeRequest?.floor;
                        return floorVal != null ? `Floor ${floorVal}` : "—";
                      })()}
                    </span>
                  </td>
                  <td>
                    <span className="text-sm" style={{ color: "var(--lux-text-secondary)" }}>
                      {(() => {
                        const taskStatus = cart.currentTask === "Ready for dispatch" || cart.currentTask?.toUpperCase() === "IDLE"
                          ? "IDLE"
                          : (cart.currentTask ? cart.currentTask.toUpperCase() : "IDLE");
                        if (taskStatus === "IDLE") return "—";
                        const roomVal = cart.reqRoom || activeRequest?.reqRoom;
                        if (roomVal) {
                          return roomVal.toLowerCase().startsWith("room") ? roomVal : `room${roomVal}`;
                        }
                        return "—";
                      })()}
                    </span>
                  </td>
                  <td>
                    {(() => {
                      let requestActionContent = null;
                      const taskStatus = cart.currentTask === "Ready for dispatch" || cart.currentTask?.toUpperCase() === "IDLE"
                        ? "IDLE"
                        : (cart.currentTask ? cart.currentTask.toUpperCase() : "IDLE");
                      const stageBtnLabel = activeRequest ? getNextStageButtonLabel(activeRequest.actionState) : null;
                      void stageBtnLabel;
                      const isIdle = taskStatus === "IDLE";
                      const isSent = !isIdle && (taskStatus === "SENT" || activeRequest?.actionState === "Sent" || cart.currentTask === "Sent" || sentRequests.has(cart.id));

                      if (!isIdle && taskStatus === "WAITING") {
                        requestActionContent = <span className="lux-status-tag" style={{ color: "var(--lux-gold)", borderColor: "var(--lux-gold)" }}>Waiting</span>;
                      } else if (!isIdle && taskStatus === "IN_PROGRESS") {
                        requestActionContent = <span className="lux-status-tag" style={{ color: "var(--lux-blue)", borderColor: "var(--lux-blue)" }}>In Progress</span>;
                      } else if (!isIdle && taskStatus === "CART_REACHED_GUEST") {
                        requestActionContent = <span className="lux-status-tag" style={{ color: "var(--lux-green)", borderColor: "var(--lux-green)" }}>Reached Guest</span>;
                      } else if (!isIdle && taskStatus === "COMPLETED") {
                        requestActionContent = <span className="lux-status-tag" style={{ color: "var(--lux-text-primary)", borderColor: "var(--lux-border)" }}>Completed</span>;
                      } else if (isSent) {
                        requestActionContent = <span className="lux-status-tag" style={{ color: "var(--lux-secondary)", borderColor: "var(--lux-border)" }}>Sent</span>;
                      } else if (cart.status === "Maintenance") {
                        requestActionContent = <span className="text-[10px]" style={{ color: "var(--lux-text-faint)" }}>—</span>;
                      } else {
                        requestActionContent = (
                          <button
                            onClick={() => {
                              setRequestCart(cart);
                              setRequestFloor(String(cart.floor));
                              setRequestRoom("");
                              setRequestTaskType("CHECK_IN");
                            }}
                            className="lux-tool-btn"
                          >
                            <Send className="h-3 w-3" strokeWidth={2} />
                            Request
                          </button>
                        );
                      }
                      return requestActionContent;
                    })()}
                  </td>
                  {isAdmin && (
                    <td className="text-center relative">
                      <div className="relative inline-block">
                        <button
                          onClick={() => setActiveActionMenuId(activeActionMenuId === cart.id ? null : cart.id)}
                          className="p-2 transition-colors hover:opacity-60"
                          style={{ color: "var(--lux-text-muted)" }}
                        >
                          <MoreHorizontal className="h-4 w-4" strokeWidth={1.5} />
                        </button>
                        {activeActionMenuId === cart.id && (
                          <>
                            <div className="fixed inset-0 z-40" onClick={() => setActiveActionMenuId(null)} />
                            <div
                              className="absolute right-0 top-full z-50 mt-1.5 min-w-[150px] border py-1"
                              style={{ backgroundColor: "var(--lux-bg-mid)", borderColor: "var(--lux-border)" }}
                            >
                              <button
                                onClick={() => handleChangeCartMode(cart)}
                                disabled={isChangingModeCartId === cart.id}
                                className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70 disabled:opacity-50"
                                style={{ color: "var(--lux-text-primary)", borderBottom: "1px solid var(--lux-border)" }}
                              >
                                {cart.status === "Maintenance" ? (
                                  <>
                                    <ArrowUp className="h-3.5 w-3.5" strokeWidth={1.5} />
                                    {isChangingModeCartId === cart.id ? "Setting..." : "Set to Active"}
                                  </>
                                ) : (
                                  <>
                                    <AlertTriangle className="h-3.5 w-3.5" strokeWidth={1.5} />
                                    {isChangingModeCartId === cart.id ? "Setting..." : "Set to Maintenance"}
                                  </>
                                )}
                              </button>
                              <button
                                onClick={() => {
                                  setActiveActionMenuId(null);
                                  setConfirmDeleteCartId(cart.id);
                                }}
                                className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70"
                                style={{ color: "var(--lux-red)" }}
                              >
                                <Trash2 className="h-3.5 w-3.5" strokeWidth={1.5} />
                                Delete Cart
                              </button>
                            </div>
                          </>
                        )}
                      </div>
                    </td>
                  )}
                </motion.tr>
              );
            })
          )}
        </tbody>
      </table></div>

      <Pagination
        currentPage={safePage}
        totalPages={totalPages}
        onPageChange={setCurrentPage}
        totalItems={filteredCarts.length}
      />

      {/* Add Cart Modal */}
      <AnimatePresence>
        {showAddCart && (
          <motion.div
            initial={{ opacity: 0 }}
            animate={{ opacity: 1 }}
            exit={{ opacity: 0 }}
            className="lux-modal-overlay"
          >
            <motion.div
              initial={{ scale: 0.96, y: 12 }}
              animate={{ scale: 1, y: 0 }}
              exit={{ scale: 0.96, y: 12 }}
              className="lux-modal-content"
            >
              <div className="flex items-center justify-between mb-7">
                <h2 className="text-base font-medium tracking-wide" style={{ color: "var(--lux-text-primary)" }}>Add New Cart</h2>
                <button onClick={() => setShowAddCart(false)} className="p-1.5 transition-colors hover:opacity-60" style={{ color: "var(--lux-text-faint)" }}>
                  <X className="h-4 w-4" strokeWidth={1.5} />
                </button>
              </div>
              <form onSubmit={addNewCart} className="space-y-5">
                <Field label="Cart ID">
                  <input
                    value={newCartId}
                    onChange={(e) => setNewCartId(e.target.value)}
                    className={inputClassName()}
                    autoFocus
                  />
                </Field>
                <div className="flex justify-end gap-3 pt-3">
                  <button type="button" onClick={() => setShowAddCart(false)} className="lux-action-btn">Cancel</button>
                  <button 
                    type="submit" 
                    disabled={isAddingCart}
                    className="lux-action-btn disabled:opacity-50" 
                    style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)", borderColor: "var(--lux-gold)" }}
                  >
                    {isAddingCart ? (
                      "Adding..."
                    ) : (
                      <>
                        <Plus className="h-3.5 w-3.5" strokeWidth={2} />
                        Add Cart
                      </>
                    )}
                  </button>
                </div>
              </form>
            </motion.div>
          </motion.div>
        )}
      </AnimatePresence>

      {/* Request Modal */}
      <AnimatePresence>
        {requestCart && (
          <motion.div
            initial={{ opacity: 0 }}
            animate={{ opacity: 1 }}
            exit={{ opacity: 0 }}
            className="lux-modal-overlay"
          >
            <motion.div
              initial={{ scale: 0.96, y: 12 }}
              animate={{ scale: 1, y: 0 }}
              exit={{ scale: 0.96, y: 12 }}
              className="lux-modal-content"
            >
              <div className="flex items-center justify-between mb-7">
                <h2 className="text-base font-medium tracking-wide" style={{ color: "var(--lux-text-primary)" }}>
                  Request Cart {requestCart.id}
                </h2>
                <button onClick={() => setRequestCart(null)} className="p-1.5 transition-colors hover:opacity-60" style={{ color: "var(--lux-text-faint)" }}>
                  <X className="h-4 w-4" strokeWidth={1.5} />
                </button>
              </div>
              <form onSubmit={submitRequest} className="space-y-5">
                <Field label="Floor">
                  <input
                    value={requestFloor}
                    onChange={(e) => setRequestFloor(e.target.value)}
                    className={inputClassName()}
                    type="number"
                    autoFocus
                  />
                </Field>
                <Field label="Room">
                  <NumericKeypadInput
                    value={requestRoom}
                    onChange={setRequestRoom}
                    className={inputClassName()}
                  />
                </Field>
                <Field label="Task Type">
                  <select
                    value={requestTaskType}
                    onChange={(e) => setRequestTaskType(e.target.value)}
                    className={selectClassName()}
                  >
                    <option value="CHECK_IN">Check In</option>
                    <option value="CHECK_OUT">Check Out</option>
                  </select>
                </Field>
                <div className="flex justify-end gap-3 pt-3">
                  <button type="button" onClick={() => setRequestCart(null)} className="lux-action-btn">Cancel</button>
                  <button 
                    type="submit" 
                    disabled={isSubmittingRequest}
                    className="lux-action-btn disabled:opacity-50" 
                    style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)", borderColor: "var(--lux-gold)" }}
                  >
                    {isSubmittingRequest ? (
                      "Sending..."
                    ) : (
                      <>
                        <Send className="h-3.5 w-3.5" strokeWidth={2} />
                        Send Request
                      </>
                    )}
                  </button>
                </div>
              </form>
            </motion.div>
          </motion.div>
        )}
      </AnimatePresence>

      {/* Delete Confirmation Modal */}
      <AnimatePresence>
        {confirmDeleteCartId && (
          <motion.div
            initial={{ opacity: 0 }}
            animate={{ opacity: 1 }}
            exit={{ opacity: 0 }}
            className="lux-modal-overlay"
          >
            <motion.div
              initial={{ scale: 0.96, y: 12 }}
              animate={{ scale: 1, y: 0 }}
              exit={{ scale: 0.96, y: 12 }}
              className="lux-modal-content"
            >
              <div className="flex items-center gap-3 mb-5">
                <AlertTriangle className="h-5 w-5" style={{ color: "var(--lux-red)" }} strokeWidth={1.5} />
                <h2 className="text-base font-medium" style={{ color: "var(--lux-text-primary)" }}>Delete Cart</h2>
              </div>
              <p className="text-sm mb-7 leading-relaxed" style={{ color: "var(--lux-text-muted)" }}>
                Are you sure you want to delete <span className="font-mono font-medium" style={{ color: "var(--lux-text-primary)" }}>{confirmDeleteCartId}</span>? This action cannot be undone.
              </p>
              <div className="flex justify-end gap-3">
                <button onClick={() => setConfirmDeleteCartId(null)} className="lux-action-btn">Cancel</button>
                <button
                  onClick={handleDeleteCart}
                  disabled={isDeletingCart}
                  className="lux-action-btn lux-action-btn-danger disabled:opacity-50"
                >
                  {isDeletingCart ? (
                    "Deleting..."
                  ) : (
                    <>
                      <Trash2 className="h-3.5 w-3.5" strokeWidth={1.5} />
                      Delete
                    </>
                  )}
                </button>
              </div>
            </motion.div>
          </motion.div>
        )}
      </AnimatePresence>
    </motion.div>
  );
}

/* ─── Luxury Hotel Reception Bell Chime (Web Audio API) ─── */
function playReceptionChime() {
  if (typeof window === "undefined") return;
  try {
    const AudioContextClass = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
    if (!AudioContextClass) return;
    const ctx = new AudioContextClass();
    const now = ctx.currentTime;

    // Harmonic bell chime tone 1 (A5)
    const osc1 = ctx.createOscillator();
    const gain1 = ctx.createGain();
    osc1.type = "sine";
    osc1.frequency.setValueAtTime(880, now);
    gain1.gain.setValueAtTime(0.15, now);
    gain1.gain.exponentialRampToValueAtTime(0.001, now + 0.9);
    osc1.connect(gain1);
    gain1.connect(ctx.destination);
    osc1.start(now);
    osc1.stop(now + 0.9);

    // Harmonic bell chime tone 2 (E6)
    const osc2 = ctx.createOscillator();
    const gain2 = ctx.createGain();
    osc2.type = "sine";
    osc2.frequency.setValueAtTime(1320, now + 0.1);
    gain2.gain.setValueAtTime(0.12, now + 0.1);
    gain2.gain.exponentialRampToValueAtTime(0.001, now + 1.2);
    osc2.connect(gain2);
    gain2.connect(ctx.destination);
    osc2.start(now + 0.1);
    osc2.stop(now + 1.2);
  } catch {
    // Graceful fallback if autoplay policy restricts
  }
}

/* ─── Request Activity Page — Hotel Reception Dispatch ─── */
function RequestActivityPage({
  requests,
  carts = [],
  assignCartToRequest,
  updateRequestStatus,
  onOpenNotificationModal,
  clearRoomRequestInFirebase
}: {
  requests: OperationalRequest[];
  carts?: Cart[];
  assignCartToRequest?: (requestId: string, cartId: string) => void;
  updateRequestStatus: (id: string, status: "Completed" | "Cancelled") => void;
  onOpenNotificationModal?: () => void;
  clearRoomRequestInFirebase?: (floorNum: number | null, roomStr: string | null | undefined) => Promise<void>;
}) {
  const [selectedFloor, setSelectedFloor] = useState("All");
  const [startDate, setStartDate] = useState("");
  const [endDate, setEndDate] = useState("");
  const [currentPage, setCurrentPage] = useState(1);
  const itemsPerPage = 10;

  // Assign Cart Modal State
  const [assignCartTarget, setAssignCartTarget] = useState<OperationalRequest | null>(null);
  const [selectedCartId, setSelectedCartId] = useState("");
  const [assignFloor, setAssignFloor] = useState("1");
  const [assignRoom, setAssignRoom] = useState("");
  const [assignTaskType, setAssignTaskType] = useState("CHECK_IN");
  const [isAssigning, setIsAssigning] = useState(false);

  const availableCartsList = useMemo(() => {
    const list = carts && carts.length > 0 ? carts : [
      { id: "CRT-01", name: "Service Cart 01", floor: 1, status: "Active" as const, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch", battery: 100 },
      { id: "CRT-02", name: "Service Cart 02", floor: 1, status: "Active" as const, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch", battery: 95 },
      { id: "CRT-03", name: "Service Cart 03", floor: 2, status: "Active" as const, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch", battery: 90 },
    ];

    const norm = (id?: string) => (id || "").replace(/[^a-zA-Z0-9]/g, "").toLowerCase();

    return list.filter((cart) => {
      // Must not be currently occupied
      if (cart.occupancy === "OCCUPIED") {
        if (assignCartTarget && (assignCartTarget.cartId === cart.id || norm(assignCartTarget.cartId) === norm(cart.id))) {
          return true;
        }
        return false;
      }
      // Must be Active (not in Maintenance)
      if (cart.status !== "Active") return false;
      // Must not be assigned to another active pending request
      const isAssignedToOtherPending = requests.some(
        (r) => (r.cartId === cart.id || norm(r.cartId) === norm(cart.id)) && r.status === "Pending" && r.id !== assignCartTarget?.id
      );
      if (isAssignedToOtherPending) return false;
      return true;
    });
  }, [carts, requests, assignCartTarget]);

  const handleOpenAssignCart = (req: OperationalRequest) => {
    setAssignCartTarget(req);
    const list = carts && carts.length > 0 ? carts : [
      { id: "CRT-01", name: "Service Cart 01", floor: 1, status: "Active" as const, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch", battery: 100 },
      { id: "CRT-02", name: "Service Cart 02", floor: 1, status: "Active" as const, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch", battery: 95 },
      { id: "CRT-03", name: "Service Cart 03", floor: 2, status: "Active" as const, occupancy: "AVAILABLE" as const, currentTask: "Ready for dispatch", battery: 90 },
    ];
    const norm = (id?: string) => (id || "").replace(/[^a-zA-Z0-9]/g, "").toLowerCase();
    const available = list.filter((c) => {
      if (c.occupancy === "OCCUPIED") return req.cartId === c.id || norm(req.cartId) === norm(c.id);
      if (c.status !== "Active") return false;
      return !requests.some((r) => (r.cartId === c.id || norm(r.cartId) === norm(c.id)) && r.status === "Pending" && r.id !== req.id);
    });

    const isMatch = (cId: string, targetId: string) => cId === targetId || norm(cId) === norm(targetId);
    setSelectedCartId(req.cartId && available.some((c) => isMatch(c.id, req.cartId)) ? req.cartId : (available[0]?.id ?? ""));
    setAssignFloor(String(req.reqFloor ?? req.floor ?? 1));
    setAssignRoom(req.reqRoom || "");
    const isCheckout = (req.requestType || req.title || "").toLowerCase().includes("out");
    setAssignTaskType(isCheckout ? "CHECK_OUT" : "CHECK_IN");
  };

  const handleConfirmAssignCart = async (e?: React.FormEvent) => {
    if (e) e.preventDefault();
    const floorNum = Number(assignFloor);
    const room = assignRoom.trim();
    if (!assignCartTarget || !selectedCartId || !assignFloor.trim() || !room || !assignTaskType.trim()) return;

    setIsAssigning(true);
    try {
      const token = localStorage.getItem("pack_check_token");
      const response = await fetch(`${API_BASE_URL}/packcheck/request`, {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { "Authorization": `Bearer ${token}` } : {})
        },
        body: JSON.stringify({
          cartId: selectedCartId,
          requestedFloor: floorNum,
          requestedRoom: room,
          taskType: assignTaskType
        })
      });

      if (response.ok) {
        if (assignCartToRequest) {
          assignCartToRequest(assignCartTarget.id, selectedCartId);
        }
        if (clearRoomRequestInFirebase) {
          void clearRoomRequestInFirebase(floorNum, room);
        }

        playReceptionChime();
        toast.success("Request sent", {
          description: `${selectedCartId} has been requested for Floor ${floorNum}, Room ${room} (${assignTaskType === "CHECK_OUT" ? "Check Out" : "Check In"}).`
        });
        setAssignCartTarget(null);
        setSelectedCartId("");
        setAssignFloor("1");
        setAssignRoom("");
        setAssignTaskType("CHECK_IN");
      } else {
        const errText = await response.text().catch(() => null);
        toast.error("Request Failed", { description: errText || "Could not send the request." });
      }
    } catch {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    } finally {
      setIsAssigning(false);
    }
  };

  const [appliedFilters, setAppliedFilters] = useState({
    floor: "All",
    startDate: "",
    endDate: ""
  });

  const uniqueFloors = useMemo(() => {
    const floorsSet = new Set(requests.map((r) => r.reqFloor ?? r.floor));
    return Array.from(floorsSet).filter((f): f is number => f !== null).sort((a, b) => a - b);
  }, [requests]);

  const handleApply = () => {
    setAppliedFilters({ floor: selectedFloor, startDate, endDate });
    setCurrentPage(1);
  };

  const handleReset = () => {
    setSelectedFloor("All");
    setStartDate("");
    setEndDate("");
    setAppliedFilters({ floor: "All", startDate: "", endDate: "" });
    setCurrentPage(1);
  };

  const filteredRows = useMemo(() => {
    return requests.filter((request) => {
      const reqFloor = request.reqFloor ?? request.floor;
      if (appliedFilters.floor !== "All" && String(reqFloor) !== appliedFilters.floor) return false;
      const requestDateStr = request.date.substring(0, 10);
      if (appliedFilters.startDate && requestDateStr < appliedFilters.startDate) return false;
      if (appliedFilters.endDate && requestDateStr > appliedFilters.endDate) return false;
      return true;
    });
  }, [requests, appliedFilters]);

  const totalPages = Math.max(1, Math.ceil(filteredRows.length / itemsPerPage));
  const safePage = Math.min(currentPage, totalPages);
  const paginatedRows = filteredRows.slice((safePage - 1) * itemsPerPage, safePage * itemsPerPage);

  const formatDate = (dateStr: string) => {
    if (!dateStr) return "—";
    const parts = dateStr.split(" ");
    return parts[0] || dateStr;
  };

  const formatTime = (dateStr: string) => {
    if (!dateStr) return "";
    const parts = dateStr.split(" ");
    return parts[1] || "";
  };

  return (
    <motion.div
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.5 }}
    >
      <EditorialHeader
        eyebrow="Hotel Reception Dispatch Ledger"
        title="Request Activity"
        description="Incoming luggage service orders submitted by guests via the PackCheck app. Monitor requests by floor and room, track dispatch status, and manage completions."
      />

      {/* Filter Controls & Action Bar */}
      <div className="lux-filter-bar mb-8">
        <div className="lux-filter-group">
          <span className="lux-filter-label">Floor</span>
          <select value={selectedFloor} onChange={(e) => setSelectedFloor(e.target.value)} className="lux-select h-9 px-3 text-[11px] min-w-[110px]">
            <option value="All">All Floors</option>
            {uniqueFloors.map((f) => (
              <option key={f} value={String(f)}>Floor {f}</option>
            ))}
          </select>
        </div>

        <div className="lux-filter-group">
          <span className="lux-filter-label">From</span>
          <input type="date" value={startDate} onChange={(e) => setStartDate(e.target.value)} className="lux-input h-9 px-3 text-[11px] min-w-[130px]" />
        </div>

        <div className="lux-filter-group">
          <span className="lux-filter-label">To</span>
          <input type="date" value={endDate} onChange={(e) => setEndDate(e.target.value)} className="lux-input h-9 px-3 text-[11px] min-w-[130px]" />
        </div>

        <div className="flex items-center gap-2 pb-0.5">
          <button onClick={handleApply} className="lux-tool-btn h-9">
            <Filter className="h-3.5 w-3.5" strokeWidth={2} />
            Apply
          </button>
          <button onClick={handleReset} className="lux-tool-btn h-9">
            <RefreshCw className="h-3.5 w-3.5" strokeWidth={1.5} />
            Reset
          </button>
        </div>

        <div className="flex-1" />

        <div className="flex items-center gap-2 pb-0.5">
          {onOpenNotificationModal && (
            <button
              onClick={onOpenNotificationModal}
              className="lux-tool-btn h-9"
            >
              <Plus className="h-3.5 w-3.5" strokeWidth={2} />
              New Guest Order
            </button>
          )}
        </div>
      </div>

      {/* Requests Table — Columns: Room | Floor | MiniBar | Request | Action */}
      <div className="overflow-x-auto w-full pb-4 scrollbar-thin">
        <table className="lux-table-premium">
          <thead>
            <tr>
              <th>Room</th>
              <th>Floor</th>
              <th>MiniBar</th>
              <th>Request</th>
              <th>Action</th>
            </tr>
          </thead>
          <tbody>
            {paginatedRows.length === 0 ? (
              <tr>
                <td colSpan={5} className="px-6 py-16 text-center">
                  <p className="text-sm" style={{ color: "var(--lux-text-faint)" }}>No requests match the current filters.</p>
                </td>
              </tr>
            ) : (
              paginatedRows.map((req, idx) => (
                <motion.tr
                  key={req.id}
                  initial={{ opacity: 0, y: 8 }}
                  animate={{ opacity: 1, y: 0 }}
                  transition={{ duration: 0.3, delay: idx * 0.03 }}
                >
                  {/* 1. Room column — exact room numbers from Firebase (e.g. room101) */}
                  <td>
                    <span className="text-sm font-mono font-medium" style={{ color: "var(--lux-gold)" }}>
                      {req.reqRoom ? (req.reqRoom.toLowerCase().startsWith("room") ? req.reqRoom : `room${req.reqRoom}`) : "—"}
                    </span>
                  </td>

                  {/* 2. Floor column — show floor numbers */}
                  <td>
                    <span className="text-sm font-medium" style={{ color: "var(--lux-text-primary)" }}>
                      {req.reqFloor != null ? `Floor ${req.reqFloor}` : (req.floor != null ? `Floor ${req.floor}` : "—")}
                    </span>
                  </td>

                  {/* 3. MiniBar column */}
                  <td>
                    <span
                      className="text-xs px-2.5 py-1 border font-mono uppercase tracking-wider inline-flex items-center gap-1.5"
                      style={{
                        borderColor: String(req.miniBar).toLowerCase() === "yes" ? "var(--lux-amber-border)" : "var(--lux-border)",
                        color: String(req.miniBar).toLowerCase() === "yes" ? "var(--lux-amber)" : "var(--lux-text-muted)",
                        backgroundColor: String(req.miniBar).toLowerCase() === "yes" ? "var(--lux-amber-bg)" : "transparent",
                      }}
                    >
                      <span
                        className="w-1.5 h-1.5 rounded-full"
                        style={{
                          backgroundColor: String(req.miniBar).toLowerCase() === "yes" ? "var(--lux-amber)" : "var(--lux-text-faint)"
                        }}
                      />
                      {String(req.miniBar).toLowerCase() === "yes" ? "Yes" : "No"}
                    </span>
                  </td>

                  {/* 4. Request column */}
                  <td>
                    <div className="flex flex-col gap-0.5">
                      <span className="text-sm font-medium" style={{ color: "var(--lux-text-primary)" }}>
                        {req.requestType || req.title || "Guest Service"}
                      </span>
                      {req.status && (
                        <span className="text-[10px]" style={{ color: req.status === "Pending" ? "var(--lux-gold)" : "var(--lux-text-faint)" }}>
                          {req.status === "Pending" ? "● Active Request" : (req.status === "Completed" ? "✓ Fulfilled" : "✕ Cancelled")}
                        </span>
                      )}
                    </div>
                  </td>

                  {/* 5. Action column — in action add assign cart */}
                  <td>
                    <div className="flex items-center gap-2">
                      {req.status === "Pending" && (
                        <button
                          onClick={() => handleOpenAssignCart(req)}
                          className="lux-tool-btn font-medium cursor-pointer"
                          style={{
                            borderColor: req.cartId ? "var(--lux-green-border)" : "var(--lux-gold)",
                            color: req.cartId ? "var(--lux-green)" : "var(--lux-gold)",
                            backgroundColor: req.cartId ? "var(--lux-green-bg)" : "var(--lux-gold-bg)",
                          }}
                          title={req.cartId ? `Cart ${req.cartId} assigned. Click to change.` : "Assign an autonomous cart to this room"}
                        >
                          <Truck className="h-3 w-3" strokeWidth={1.75} />
                          {req.cartId ? `Cart: ${req.cartId}` : "Assign Cart"}
                        </button>
                      )}
                      {req.status === "Pending" ? (
                        <button
                          onClick={() => updateRequestStatus(req.id, "Completed")}
                          className="lux-tool-btn cursor-pointer"
                          title="Mark fulfilled"
                        >
                          <Check className="h-3 w-3" strokeWidth={2} />
                          Complete
                        </button>
                      ) : (
                        <span className="text-[10px]" style={{ color: "var(--lux-text-faint)" }}>
                          {req.status === "Completed" ? "Fulfilled" : "Cancelled"}
                        </span>
                      )}
                    </div>
                  </td>
                </motion.tr>
              ))
            )}
          </tbody>
        </table>
      </div>

      <Pagination
        currentPage={safePage}
        totalPages={totalPages}
        onPageChange={setCurrentPage}
        totalItems={filteredRows.length}
      />

      {/* Assign Cart Modal — Sends taskType, requestedFloor, requestedRoom to /packcheck/request */}
      <AnimatePresence>
        {assignCartTarget && (
          <motion.div
            initial={{ opacity: 0 }}
            animate={{ opacity: 1 }}
            exit={{ opacity: 0 }}
            className="fixed inset-0 z-50 flex items-center justify-center p-4 bg-black/70 backdrop-blur-sm"
          >
            <motion.div
              initial={{ scale: 0.95, opacity: 0, y: 16 }}
              animate={{ scale: 1, opacity: 1, y: 0 }}
              exit={{ scale: 0.95, opacity: 0, y: 16 }}
              className="w-full max-w-md border p-7 shadow-2xl relative"
              style={{ backgroundColor: "var(--lux-bg-card)", borderColor: "var(--lux-border)" }}
            >
              <div className="flex items-center justify-between pb-4 border-b mb-6" style={{ borderColor: "var(--lux-border)" }}>
                <div>
                  <div className="lux-eyebrow mb-1">
                    <Truck className="h-3 w-3 inline mr-1" style={{ color: "var(--lux-gold)" }} />
                    Fleet Dispatch
                  </div>
                  <h3 className="text-lg font-light" style={{ color: "var(--lux-text-primary)" }}>
                    Request & Assign Cart
                  </h3>
                </div>
                <button
                  type="button"
                  onClick={() => setAssignCartTarget(null)}
                  className="p-1.5 transition-colors hover:opacity-75 cursor-pointer"
                  style={{ color: "var(--lux-text-muted)" }}
                >
                  <X className="h-4 w-4" />
                </button>
              </div>

              {/* Form sending the 3 fields: Floor, Room, Task Type (plus selected Cart) to /packcheck/request */}
              <form onSubmit={handleConfirmAssignCart} className="space-y-4">
                <Field label="Select Cart">
                  <select
                    value={selectedCartId}
                    onChange={(e) => setSelectedCartId(e.target.value)}
                    className={selectClassName()}
                    required
                  >
                    <option value="">-- Choose an Available Cart --</option>
                    {availableCartsList.length === 0 ? (
                      <option disabled value="">No unoccupied carts available</option>
                    ) : (
                      availableCartsList.map((c) => (
                        <option key={c.id} value={c.id}>
                          {c.name || c.id} (Floor {c.floor ?? 1}) - Available ({c.battery}% battery)
                        </option>
                      ))
                    )}
                  </select>
                </Field>

                <Field label="Target Floor">
                  <input
                    type="number"
                    value={assignFloor}
                    onChange={(e) => setAssignFloor(e.target.value)}
                    className={inputClassName()}
                    placeholder="Floor number"
                    required
                  />
                </Field>

                <Field label="Target Room">
                  <input
                    type="text"
                    value={assignRoom}
                    onChange={(e) => setAssignRoom(e.target.value)}
                    className={inputClassName()}
                    placeholder="e.g. 101 or room101"
                    required
                  />
                </Field>

                <Field label="Task Type">
                  <select
                    value={assignTaskType}
                    onChange={(e) => setAssignTaskType(e.target.value)}
                    className={selectClassName()}
                  >
                    <option value="CHECK_IN">Check In</option>
                    <option value="CHECK_OUT">Check Out</option>
                  </select>
                </Field>

                <div className="flex justify-end gap-3 pt-4 border-t" style={{ borderColor: "var(--lux-border)" }}>
                  <button
                    type="button"
                    onClick={() => setAssignCartTarget(null)}
                    className="lux-action-btn cursor-pointer"
                  >
                    Cancel
                  </button>
                  <button
                    type="submit"
                    disabled={!selectedCartId || !assignFloor.trim() || !assignRoom.trim() || isAssigning}
                    className="lux-action-btn disabled:opacity-50 cursor-pointer"
                    style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)", borderColor: "var(--lux-gold)" }}
                  >
                    {isAssigning ? (
                      "Sending..."
                    ) : (
                      <>
                        <Send className="h-3.5 w-3.5" strokeWidth={2} />
                        Send Request
                      </>
                    )}
                  </button>
                </div>
              </form>
            </motion.div>
          </motion.div>
        )}
      </AnimatePresence>
    </motion.div>
  );
}

function generateUID(managers: Manager[]) {
  const nextNum = managers.length + 1;
  return `BH${String(nextNum).padStart(3, "0")}`;
}

function generatePassword() {
  const chars = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  let pwd = "";
  for (let i = 0; i < 6; i++) pwd += chars[Math.floor(Math.random() * chars.length)];
  return pwd;
}

/* ─── Bellboy Heads Administration Page — Premium ─── */
function ManagerAdministrationPage({
  managers,
  hotelName,
  createManager,
  disableManager,
  enableManager,
  deleteManager
}: {
  managers: Manager[];
  hotelName: string;
  createManager: (managerId: string, password: string, name?: string) => Manager;
  disableManager: (id: string) => void;
  enableManager: (id: string) => void;
  deleteManager: (id: string) => void;
}) {
  const [search, setSearch] = useState("");
  const [sortDir, setSortDir] = useState<"asc" | "desc">("asc");
  const [showAddForm, setShowAddForm] = useState(false);
  const [openMenuId, setOpenMenuId] = useState<string | null>(null);
  const [visiblePasswords, setVisiblePasswords] = useState<Record<string, boolean>>({});

  const handleDeleteManager = async (loginId: string) => {
    try {
      const token = localStorage.getItem("pack_check_token");
      const response = await fetch(`${API_BASE_URL}/bellboy-head`, {
        method: "DELETE",
        headers: { 
          "Content-Type": "application/json",
          ...(token ? { "Authorization": `Bearer ${token}` } : {})
        },
        body: JSON.stringify({ loginId })
      });

      if (response.ok || response.status === 204) {
        deleteManager(loginId);
        setOpenMenuId(null);
        toast.success("Bellboy Head deleted");
      } else {
        const errData = await response.json().catch(() => null);
        toast.error("Deletion Failed", { description: errData?.message || "Could not delete Bellboy Head." });
      }
    } catch (error) {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    }
  };

  const [isSubmitting, setIsSubmitting] = useState(false);

  const handleAddBellboyHead = async (event: React.FormEvent) => {
    event.preventDefault();
    setIsSubmitting(true);
    
    try {
      const response = await fetch(`${API_BASE_URL}/bellboy-head/register`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ hotelName })
      });

      if (response.ok) {
        const data = await response.json();
        createManager(data.loginId, data.password);
        toast.success(`Bellboy Head added.`, { description: `UID: ${data.loginId} · Password: ${data.password}` });
        setShowAddForm(false);
      } else {
        const errData = await response.json().catch(() => null);
        toast.error("Registration Failed", { description: errData?.message || "Could not register Bellboy Head." });
      }
    } catch (error) {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    } finally {
      setIsSubmitting(false);
    }
  };

  const togglePassword = (id: string) => {
    setVisiblePasswords(prev => ({ ...prev, [id]: !prev[id] }));
  };

  const copyToClipboard = (text: string, label: string) => {
    navigator.clipboard.writeText(text);
    toast.success(`${label} copied to clipboard`);
  };

  const filteredAndSorted = useMemo(() => {
    const needle = search.trim().toLowerCase();
    return managers
      .filter(m => {
        if (!needle) return true;
        return [m.id, m.name || ""].join(" ").toLowerCase().includes(needle);
      })
      .sort((a, b) => {
        const nameA = (a.name || a.id).toLowerCase();
        const nameB = (b.name || b.id).toLowerCase();
        return sortDir === "asc" ? nameA.localeCompare(nameB) : nameB.localeCompare(nameA);
      });
  }, [managers, search, sortDir]);

  return (
    <motion.div
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.5 }}
    >
      <EditorialHeader
        eyebrow="Personnel Registry"
        title="Bellboy Heads Administration"
        description="Manage bellboy head accounts, assign credentials, and control access to the operations platform."
      />

      {/* Control Bar — integrated */}
      <div className="lux-filter-bar mb-8">
        <div className="flex items-center gap-3 flex-1 max-w-md">
          <div className="relative flex-1">
            <Search className="absolute left-3.5 top-1/2 -translate-y-1/2 h-3.5 w-3.5" style={{ color: "var(--lux-text-faint)" }} strokeWidth={1.5} />
            <input
              type="text"
              value={search}
              onChange={(e) => setSearch(e.target.value)}
              className="lux-input h-9 pl-10 pr-3.5 text-[11px] w-full"
            />
          </div>
          <button
            onClick={() => setSortDir(sortDir === "asc" ? "desc" : "asc")}
            className="lux-tool-btn h-9"
            title={`Sort ${sortDir === "asc" ? "Z→A" : "A→Z"}`}
          >
            {sortDir === "asc" ? (
              <SortAsc className="h-3.5 w-3.5" strokeWidth={1.5} />
            ) : (
              <SortDesc className="h-3.5 w-3.5" strokeWidth={1.5} />
            )}
            {sortDir === "asc" ? "A→Z" : "Z→A"}
          </button>
        </div>

        <button onClick={() => setShowAddForm(true)} className="lux-tool-btn h-9">
          <Plus className="h-3.5 w-3.5" strokeWidth={2} />
          Add Bellboy Head
        </button>
      </div>

      {/* Personnel Table — premium */}
      <div className="overflow-x-auto w-full pb-4 scrollbar-thin"><table className="lux-table-premium">
        <thead>
          <tr>
            <th>Bellboy Head</th>
            <th>UID</th>
            <th>Password</th>
            <th>Status</th>
            <th className="text-center">Actions</th>
          </tr>
        </thead>
        <tbody>
          {filteredAndSorted.length === 0 ? (
            <tr>
              <td colSpan={5} className="px-6 py-16 text-center">
                <p className="text-sm" style={{ color: "var(--lux-text-faint)" }}>No bellboy heads found.</p>
              </td>
            </tr>
          ) : (
            filteredAndSorted.map((manager, idx) => (
              <motion.tr
                key={manager.id}
                initial={{ opacity: 0, y: 8 }}
                animate={{ opacity: 1, y: 0 }}
                transition={{ duration: 0.3, delay: idx * 0.04 }}
              >
                <td>
                  <div className="flex items-center gap-4">
                    <div
                      className="w-9 h-9 flex items-center justify-center border"
                      style={{
                        borderColor: "var(--lux-border)",
                        backgroundColor: manager.status === "Active" ? "var(--lux-green-bg)" : "var(--lux-bg-input)"
                      }}
                    >
                      <UserIcon className="h-[16px] w-[16px]" strokeWidth={1.5} style={{ color: manager.status === "Active" ? "var(--lux-green)" : "var(--lux-text-faint)" }} />
                    </div>
                    <div className="flex flex-col gap-0.5">
                      <span className="text-sm font-medium" style={{ color: "var(--lux-text-primary)" }}>
                        {manager.name || "Unnamed"}
                      </span>
                      <span className="text-[10px]" style={{ color: "var(--lux-text-faint)" }}>
                        {manager.phoneNumber || "No phone"}
                      </span>
                    </div>
                  </div>
                </td>
                <td>
                  <div className="flex items-center gap-2">
                    <span className="text-sm font-mono" style={{ color: "var(--lux-text-secondary)" }}>{manager.id}</span>
                    <button
                      onClick={() => copyToClipboard(manager.id, "UID")}
                      className="p-1 transition-colors hover:opacity-70"
                      style={{ color: "var(--lux-text-faint)" }}
                      title="Copy UID"
                    >
                      <Copy className="h-3 w-3" strokeWidth={1.5} />
                    </button>
                  </div>
                </td>
                <td>
                  <div className="flex items-center gap-2">
                    <span className="text-sm font-mono" style={{ color: "var(--lux-text-secondary)" }}>
                      {visiblePasswords[manager.id] ? manager.passwordText : "••••••"}
                    </span>
                    <button
                      onClick={() => togglePassword(manager.id)}
                      className="p-1 transition-colors hover:opacity-70"
                      style={{ color: "var(--lux-text-faint)" }}
                      title={visiblePasswords[manager.id] ? "Hide password" : "Show password"}
                    >
                      {visiblePasswords[manager.id] ? <EyeOff className="h-3 w-3" strokeWidth={1.5} /> : <Eye className="h-3 w-3" strokeWidth={1.5} />}
                    </button>
                    <button
                      onClick={() => copyToClipboard(manager.passwordText, "Password")}
                      className="p-1 transition-colors hover:opacity-70"
                      style={{ color: "var(--lux-text-faint)" }}
                      title="Copy password"
                    >
                      <Copy className="h-3 w-3" strokeWidth={1.5} />
                    </button>
                  </div>
                </td>
                <td>
                  <StatusDot status={manager.status} />
                </td>
                <td className="text-center relative">
                  <div className="relative inline-block">
                    <button
                      onClick={() => setOpenMenuId(openMenuId === manager.id ? null : manager.id)}
                      className="p-2 transition-colors hover:opacity-60"
                      style={{ color: "var(--lux-text-muted)" }}
                    >
                      <MoreHorizontal className="h-4 w-4" strokeWidth={1.5} />
                    </button>
                    {openMenuId === manager.id && (
                      <>
                        <div className="fixed inset-0 z-40" onClick={() => setOpenMenuId(null)} />
                        <div
                          className="absolute right-0 top-full z-50 mt-1.5 min-w-[190px] border py-1"
                          style={{ backgroundColor: "var(--lux-bg-mid)", borderColor: "var(--lux-border)" }}
                        >
                          <button
                            onClick={() => { copyToClipboard(manager.id, "UID"); setOpenMenuId(null); }}
                            className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70"
                            style={{ color: "var(--lux-text-secondary)" }}
                          >
                            <Copy className="h-3.5 w-3.5" strokeWidth={1.5} />
                            Copy UID
                          </button>
                          <button
                            onClick={() => { copyToClipboard(manager.passwordText, "Password"); setOpenMenuId(null); }}
                            className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70"
                            style={{ color: "var(--lux-text-secondary)" }}
                          >
                            <Copy className="h-3.5 w-3.5" strokeWidth={1.5} />
                            Copy Password
                          </button>
                          <button
                            onClick={() => { togglePassword(manager.id); setOpenMenuId(null); }}
                            className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70"
                            style={{ color: "var(--lux-gold)" }}
                          >
                            {visiblePasswords[manager.id] ? <EyeOff className="h-3.5 w-3.5" strokeWidth={1.5} /> : <Eye className="h-3.5 w-3.5" strokeWidth={1.5} />}
                            {visiblePasswords[manager.id] ? "Hide Password" : "Check Password"}
                          </button>
                          <div className="h-px my-1" style={{ backgroundColor: "var(--lux-border-subtle)" }} />
                          {manager.status === "Active" ? (
                            <button
                              onClick={() => { disableManager(manager.id); setOpenMenuId(null); toast.success("Bellboy Head disabled"); }}
                              className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70"
                              style={{ color: "var(--lux-amber)" }}
                            >
                              <EyeOff className="h-3.5 w-3.5" strokeWidth={1.5} />
                              Disable
                            </button>
                          ) : (
                            <button
                              onClick={() => { enableManager(manager.id); setOpenMenuId(null); toast.success("Bellboy Head enabled"); }}
                              className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70"
                              style={{ color: "var(--lux-green)" }}
                            >
                              <Eye className="h-3.5 w-3.5" strokeWidth={1.5} />
                              Enable
                            </button>
                          )}
                          <button
                            onClick={() => handleDeleteManager(manager.id)}
                            className="w-full flex items-center gap-3 px-4 py-3 text-[10px] uppercase tracking-[0.18em] transition-colors hover:opacity-70"
                            style={{ color: "var(--lux-red)" }}
                          >
                            <Trash2 className="h-3.5 w-3.5" strokeWidth={1.5} />
                            Delete
                          </button>
                        </div>
                      </>
                    )}
                  </div>
                </td>
              </motion.tr>
            ))
          )}
        </tbody>
      </table></div>

      {/* Add Bellboy Head Modal */}
      <AnimatePresence>
        {showAddForm && (
          <motion.div
            initial={{ opacity: 0 }}
            animate={{ opacity: 1 }}
            exit={{ opacity: 0 }}
            className="lux-modal-overlay"
          >
            <motion.div
              initial={{ scale: 0.96, y: 12 }}
              animate={{ scale: 1, y: 0 }}
              exit={{ scale: 0.96, y: 12 }}
              className="lux-modal-content"
            >
              <div className="flex items-center justify-between mb-7">
                <h2 className="text-base font-medium tracking-wide" style={{ color: "var(--lux-text-primary)" }}>Add Bellboy Head</h2>
                <button onClick={() => setShowAddForm(false)} className="p-1.5 transition-colors hover:opacity-60" style={{ color: "var(--lux-text-faint)" }}>
                  <X className="h-4 w-4" strokeWidth={1.5} />
                </button>
              </div>
              <form onSubmit={handleAddBellboyHead} className="space-y-5">
                <div className="p-4 border" style={{ borderColor: "var(--lux-gold-border)", backgroundColor: "var(--lux-gold-bg)" }}>
                  <p className="text-[10px] uppercase tracking-[0.25em] mb-1.5 font-medium" style={{ color: "var(--lux-gold)" }}>Auto-generated credentials</p>
                  <p className="text-[11px] font-mono" style={{ color: "var(--lux-text-secondary)" }}>
                    Credentials will be securely generated and displayed upon successful registration.
                  </p>
                </div>
                <div className="flex justify-end gap-3 pt-3">
                  <button type="button" onClick={() => setShowAddForm(false)} className="lux-action-btn">Cancel</button>
                  <button type="submit" disabled={isSubmitting} className="lux-action-btn disabled:opacity-50" style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)", borderColor: "var(--lux-gold)" }}>
                    {isSubmitting ? (
                      "Provisioning..."
                    ) : (
                      <>
                        <Plus className="h-3.5 w-3.5" strokeWidth={2} />
                        Add Bellboy Head
                      </>
                    )}
                  </button>
                </div>
              </form>
            </motion.div>
          </motion.div>
        )}
      </AnimatePresence>
    </motion.div>
  );
}

/* ─── Hotel Configuration Page — Premium ─── */
function HotelConfigurationPage({
  hotelConfig,
  floors,
  carts,
  managers,
  updateHotelConfig
}: {
  hotelConfig: HotelConfig;
  floors: Floor[];
  carts: Cart[];
  managers: Manager[];
  updateHotelConfig: (config: HotelConfig) => void;
}) {
  const [profile, setProfile] = useState(hotelConfig);
  const [isEditing, setIsEditing] = useState(false);
  const [isUpdating, setIsUpdating] = useState(false);

  const saveProfile = async (event: React.FormEvent) => {
    event.preventDefault();
    setIsUpdating(true);

    try {
      const token = localStorage.getItem("pack_check_token");
      const response = await fetch(`${API_BASE_URL}/packcheck/configuration`, {
        method: "PATCH",
        headers: {
          "Content-Type": "application/json",
          ...(token ? { "Authorization": `Bearer ${token}` } : {})
        },
        body: JSON.stringify({
          hotelName: profile.hotelName,
          city: profile.city,
          state: profile.state,
          country: profile.country,
          postalCode: profile.areaCode
        })
      });

      if (response.ok) {
        const data = await response.json();
        updateHotelConfig({
          ...profile,
          hotelName: data.hotelName,
          city: data.city,
          state: data.state,
          country: data.country,
          areaCode: data.postalCode,
          floorsCount: floors.length,
          cartsCount: carts.length,
          setupCompleted: true,
          isConfigured: true
        });
        toast.success("Hotel profile updated.");
        setIsEditing(false);
      } else {
        const errData = await response.json().catch(() => null);
        toast.error("Update Failed", { description: errData?.message || "Could not update hotel details." });
      }
    } catch (error) {
      toast.error("Connection Error", { description: "Unable to reach the server." });
    } finally {
      setIsUpdating(false);
    }
  };

  const activeCarts = carts.filter(c => c.status === "Active").length;

  const profileFields = [
    { label: "Hotel Name", value: hotelConfig.hotelName, icon: Building2 },
    { label: "City", value: hotelConfig.city, icon: MapPin },
    { label: "State", value: hotelConfig.state, icon: MapIcon },
    { label: "Country", value: hotelConfig.country, icon: Globe },
    { label: "Area Code", value: hotelConfig.areaCode, icon: Hash },
  ];

  return (
    <motion.div
      initial={{ opacity: 0 }}
      animate={{ opacity: 1 }}
      transition={{ duration: 0.5 }}
    >
      <EditorialHeader
        eyebrow="Property Controls"
        title="Hotel Configuration"
        description="Manage your property profile and monitor fleet structure statistics."
      />

      <GoldDivider />

      {/* Property Profile Section */}
      <div className="mb-12">
        <div className="flex items-center justify-between mb-7">
          <div className="lux-section-title">Property Profile</div>
          {!isEditing && (
            <button
              onClick={() => { setProfile(hotelConfig); setIsEditing(true); }}
              className="lux-tool-btn h-9"
            >
              <Edit3 className="h-3.5 w-3.5" strokeWidth={1.5} />
              Edit Profile
            </button>
          )}
        </div>

        {isEditing ? (
          <div className="border p-7" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)" }}>
            <form onSubmit={saveProfile} className="space-y-5">
              <div className="grid grid-cols-1 md:grid-cols-2 gap-5">
                <Field label="Hotel Name">
                  <input value={profile.hotelName} onChange={(e) => setProfile({ ...profile, hotelName: e.target.value })} className={inputClassName()} />
                </Field>
                <Field label="City">
                  <input value={profile.city} onChange={(e) => setProfile({ ...profile, city: e.target.value })} className={inputClassName()} />
                </Field>
                <Field label="State">
                  <input value={profile.state} onChange={(e) => setProfile({ ...profile, state: e.target.value })} className={inputClassName()} />
                </Field>
                <Field label="Country">
                  <input value={profile.country} onChange={(e) => setProfile({ ...profile, country: e.target.value })} className={inputClassName()} />
                </Field>
                <Field label="Area Code">
                  <input value={profile.areaCode} onChange={(e) => setProfile({ ...profile, areaCode: e.target.value })} className={inputClassName()} />
                </Field>
              </div>
              <div className="flex justify-end gap-3 pt-3">
                <button type="button" onClick={() => setIsEditing(false)} className="lux-action-btn">Cancel</button>
                <button 
                  type="submit" 
                  disabled={isUpdating}
                  className="lux-action-btn disabled:opacity-50" 
                  style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)", borderColor: "var(--lux-gold)" }}
                >
                  {isUpdating ? (
                    "Updating..."
                  ) : (
                    <>
                      <Check className="h-3.5 w-3.5" strokeWidth={2} />
                      Save Changes
                    </>
                  )}
                </button>
              </div>
            </form>
          </div>
        ) : (
          <div className="border" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)" }}>
            {profileFields.map((field, idx) => {
              const Icon = field.icon;
              return (
                <div key={field.label} className="lux-info-row">
                  <div className="lux-info-row-icon">
                    <Icon className="h-[16px] w-[16px]" strokeWidth={1.5} />
                  </div>
                  <div className="flex-1 min-w-0">
                    <p className="lux-info-row-label">{field.label}</p>
                    <p className="lux-info-row-value">{field.value || "Not set"}</p>
                  </div>
                </div>
              );
            })}
          </div>
        )}
      </div>

      {/* Fleet Structure Section */}
      <div>
        <div className="lux-section-title mb-7">Fleet Structure</div>

        <div className="grid grid-cols-1 md:grid-cols-3 gap-5">
          <div className="lux-stat-circle">
            <div className="lux-stat-circle-icon">
              <Building2 className="h-5 w-5" strokeWidth={1.5} />
            </div>
            <p className="lux-stat-circle-value">{floors.length}</p>
            <p className="lux-stat-circle-label">Floors</p>
          </div>

          <div className="lux-stat-circle">
            <div className="lux-stat-circle-icon">
              <Truck className="h-5 w-5" strokeWidth={1.5} />
            </div>
            <p className="lux-stat-circle-value">{carts.length}</p>
            <p className="lux-stat-circle-label">Carts</p>
          </div>

          <div className="lux-stat-circle">
            <div
              className="w-11 h-11 flex items-center justify-center mx-auto mb-4"
              style={{ color: "var(--lux-green)", backgroundColor: "var(--lux-green-bg)", border: "1px solid var(--lux-green-border)" }}
            >
              <Activity className="h-5 w-5" strokeWidth={1.5} />
            </div>
            <p className="lux-stat-circle-value">{activeCarts}</p>
            <p className="lux-stat-circle-label">Active</p>
          </div>
        </div>
      </div>
    </motion.div>
  );
}



/* ─── Main Workspace ─── */
export default function HotelOpsWorkspace() {
  const {
    user,
    logout,
    hotelConfig,
    setupHotel,
    updateHotelConfig,
    carts,
    floors,
    managers,
    requests,
    addCart,
    removeCart,
    updateCartStatus,
    createRequest,
    addNotification,
    advanceRequestForCart,
    createManager,
    disableManager,
    enableManager,
    deleteManager,
    updateRequestStatus,
    assignCartToRequest,
    clearRoomRequestInFirebase,
    latestFirebaseNotification
  } = useAuth();
  const [tab, setTab] = useState<WorkspaceTab>("overview");

  // Notification states
  const [activeNotificationPopup, setActiveNotificationPopup] = useState<OperationalRequest | null>(null);
  const [showNotificationPopover, setShowNotificationPopover] = useState(false);
  const [isCreateNotificationOpen, setIsCreateNotificationOpen] = useState(false);
  const [notifFloor, setNotifFloor] = useState("1");
  const [notifRoom, setNotifRoom] = useState("");
  const [notifType, setNotifType] = useState("Luggage Assistance");

  const prevRequestsMapRef = useRef<Map<string, OperationalRequest>>(new Map());
  const isInitialRequestsRef = useRef(true);

  // Trigger popup when latestFirebaseNotification changes from AuthContext
  useEffect(() => {
    if (latestFirebaseNotification) {
      const isReal =
        latestFirebaseNotification.status === "Pending" &&
        latestFirebaseNotification.title &&
        latestFirebaseNotification.title !== "No Active Request" &&
        latestFirebaseNotification.requestType !== "No Active Request" &&
        !latestFirebaseNotification.title.toLowerCase().includes("no active");
      if (!isReal) return;

      playReceptionChime();
      setActiveNotificationPopup(latestFirebaseNotification);
      toast.info("🛎️ PackCheck Guest Order Received", {
        description: `${latestFirebaseNotification.reqRoom ? (latestFirebaseNotification.reqRoom.toLowerCase().startsWith("room") ? latestFirebaseNotification.reqRoom : `Room ${latestFirebaseNotification.reqRoom}`) : `Room ${latestFirebaseNotification.floor}01`} (Floor ${latestFirebaseNotification.reqFloor ?? latestFirebaseNotification.floor ?? 1}): ${latestFirebaseNotification.title || "Guest Request"}`,
        className: "lux-toast-info"
      });
    }
  }, [latestFirebaseNotification]);

  // Listen to window custom event for real-time Firebase writes
  useEffect(() => {
    const handleFirebaseNotif = (e: any) => {
      const req = e.detail;
      if (req) {
        const isReal =
          req.status === "Pending" &&
          req.title &&
          req.title !== "No Active Request" &&
          req.requestType !== "No Active Request" &&
          !req.title.toLowerCase().includes("no active");
        if (!isReal) return;

        playReceptionChime();
        setActiveNotificationPopup(req);
        toast.info("🛎️ PackCheck Guest Order Received", {
          description: `${req.reqRoom ? (req.reqRoom.toLowerCase().startsWith("room") ? req.reqRoom : `Room ${req.reqRoom}`) : `Room ${req.floor}01`} (Floor ${req.reqFloor ?? req.floor ?? 1}): ${req.title || "Guest Request"}`,
          className: "lux-toast-info"
        });
      }
    };
    window.addEventListener("packcheck:firebase_notification", handleFirebaseNotif);
    return () => window.removeEventListener("packcheck:firebase_notification", handleFirebaseNotif);
  }, []);

  // Auto trigger on-screen notification pop-up whenever a new or updated pending request arrives in requests
  useEffect(() => {
    if (requests.length === 0) return;

    if (isInitialRequestsRef.current) {
      const map = new Map<string, OperationalRequest>();
      requests.forEach((r) => map.set(r.id, r));
      prevRequestsMapRef.current = map;
      isInitialRequestsRef.current = false;
      return;
    }

    // Check if any request was added or updated to Pending
    let changedReq: OperationalRequest | null = null;
    for (const r of requests) {
      const isRealRequest =
        r.status === "Pending" &&
        r.title &&
        r.title !== "No Active Request" &&
        r.requestType !== "No Active Request" &&
        !r.title.toLowerCase().includes("no active");
      if (!isRealRequest) continue;

      const prev = prevRequestsMapRef.current.get(r.id);
      if (!prev) {
        changedReq = r;
        break;
      } else if (
        r.status === "Pending" &&
        prev.cartId === r.cartId &&
        prev.actionState === r.actionState &&
        ((prev.title !== r.title && r.title !== "No Active Request") ||
          (prev.miniBar !== r.miniBar && r.miniBar === "yes") ||
          (prev.status !== r.status && r.status === "Pending"))
      ) {
        changedReq = r;
        break;
      }
    }

    if (changedReq) {
      playReceptionChime();
      setActiveNotificationPopup(changedReq);
      toast.info("🛎️ PackCheck Guest Order Received", {
        description: `${changedReq.reqRoom ? (changedReq.reqRoom.toLowerCase().startsWith("room") ? changedReq.reqRoom : `Room ${changedReq.reqRoom}`) : `Room ${changedReq.floor}01`} (Floor ${changedReq.reqFloor ?? changedReq.floor ?? 1}): ${changedReq.title || "Guest Request"}`,
        className: "lux-toast-info"
      });
    }

    const updatedMap = new Map<string, OperationalRequest>();
    requests.forEach((r) => updatedMap.set(r.id, r));
    prevRequestsMapRef.current = updatedMap;
  }, [requests]);

  // Auto-dismiss floating notification pop-up after 8 seconds
  useEffect(() => {
    if (activeNotificationPopup) {
      const timer = setTimeout(() => {
        setActiveNotificationPopup(null);
      }, 8000);
      return () => clearTimeout(timer);
    }
  }, [activeNotificationPopup]);

  const handleSendNotification = (e: React.FormEvent) => {
    e.preventDefault();
    const floorNum = Number(notifFloor) || 1;
    const room = notifRoom.trim() || `${floorNum}01`;
    const newReq = addNotification(floorNum, room, notifType);
    setIsCreateNotificationOpen(false);
    setNotifRoom("");
    playReceptionChime();
    setActiveNotificationPopup(newReq);
    toast.success("Reception: Guest Request Logged", { description: `Floor ${floorNum}, Room ${room}: ${notifType}` });
  };

  const handleSimulateNotification = () => {
    const floorNum = floors.length > 0 ? (floors[Math.floor(Math.random() * floors.length)].floorNumber) : Math.floor(Math.random() * 4) + 1;
    const roomNum = `${floorNum}0${Math.floor(Math.random() * 9) + 1}`;
    const luggageServices = [
      "Guest Luggage Pickup (Check-Out)",
      "Guest Luggage Delivery (Check-In)",
      "Luggage Assistance Request",
      "Express Luggage Transfer"
    ];
    const randomType = luggageServices[Math.floor(Math.random() * luggageServices.length)];
    const newReq = addNotification(floorNum, roomNum, randomType);
    playReceptionChime();
    setActiveNotificationPopup(newReq);
    toast.info("🛎️ PackCheck Guest Order Received", {
      description: `Floor ${floorNum}, Room ${roomNum}: ${randomType}`,
      className: "lux-toast-info"
    });
  };

  const pendingNotificationsCount = useMemo(() => {
    return requests.filter(r => r.status === "Pending").length;
  }, [requests]);

  if (!user) return null;

  const isAdmin = user.role === "admin";
  const tabs = isAdmin ? ADMIN_TABS : MANAGER_TABS;
  const activeTab = tabs.some(t => t.id === tab) ? tab : "overview";

  return (
    <div className="lux-workspace">
      <header className="sticky top-0 z-[100] lux-header">
        <nav className="flex flex-col gap-5 px-6 py-4 lg:flex-row lg:items-center lg:justify-between lg:px-8 xl:px-12">
          <div className="flex flex-col gap-5 lg:flex-row lg:items-center min-w-0 max-w-full">
            <div className="flex items-center lg:border-r lg:pr-8 shrink-0" style={{ borderColor: "var(--lux-border)" }}>
              <PackCheckBrand />
            </div>
            <div className="flex items-center gap-1 overflow-x-auto pb-1 min-w-0 max-w-full">
              {tabs.map((item) => (
                <ShellButton key={item.id} active={activeTab === item.id} onClick={() => setTab(item.id)}>
                  {item.label}
                </ShellButton>
              ))}
            </div>
          </div>

          <div className="flex items-center justify-between gap-4 lg:justify-end">
            <div className="text-left lg:border-r lg:pr-6 lg:text-right" style={{ borderColor: "var(--lux-border)" }}>
              <p className="text-xs" style={{ color: "var(--lux-text-secondary)" }}>{user.name}</p>
              <p className="mt-0.5 text-[9px] uppercase tracking-[0.22em]" style={{ color: "var(--lux-gold)" }}>
                {isAdmin ? "Admin" : "Bellboy Head"}
              </p>
            </div>

            {/* Notification Pop-up Trigger in Header */}
            <div className="relative">
              <button
                onClick={() => setShowNotificationPopover(!showNotificationPopover)}
                className="relative p-2 transition-colors hover:opacity-80 rounded-none cursor-pointer"
                style={{ color: showNotificationPopover ? "var(--lux-gold)" : "var(--lux-text-secondary)" }}
                title="Notifications"
                aria-label="Toggle notifications pop-up"
              >
                <Bell className="h-4 w-4" strokeWidth={1.5} />
                {pendingNotificationsCount > 0 && (
                  <span
                    className="absolute -top-0.5 -right-0.5 min-w-[16px] h-4 px-1 rounded-full text-[9px] font-bold flex items-center justify-center animate-pulse"
                    style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)" }}
                  >
                    {pendingNotificationsCount}
                  </span>
                )}
              </button>

              <AnimatePresence>
                {showNotificationPopover && (
                  <>
                    <div className="fixed inset-0 z-[90]" onClick={() => setShowNotificationPopover(false)} />
                    <motion.div
                      initial={{ opacity: 0, y: 10, scale: 0.97 }}
                      animate={{ opacity: 1, y: 0, scale: 1 }}
                      exit={{ opacity: 0, y: 10, scale: 0.97 }}
                      transition={{ duration: 0.2 }}
                      className="absolute right-0 top-full z-[100] mt-2 w-80 md:w-96 border p-4 shadow-2xl backdrop-blur-md"
                      style={{
                        backgroundColor: "var(--lux-bg-card)",
                        borderColor: "var(--lux-border)",
                        boxShadow: "0 25px 50px -12px rgba(0,0,0,0.5), 0 0 25px rgba(212,175,55,0.15)"
                      }}
                    >
                      <div className="flex items-center justify-between pb-3 border-b mb-3" style={{ borderColor: "var(--lux-border)" }}>
                        <div className="flex items-center gap-2">
                          <Bell className="h-3.5 w-3.5" style={{ color: "var(--lux-gold)" }} />
                          <span className="text-xs uppercase tracking-[0.2em] font-medium" style={{ color: "var(--lux-text-primary)" }}>
                            Notifications
                          </span>
                          {pendingNotificationsCount > 0 && (
                            <span className="text-[10px] font-mono px-1.5 py-0.5" style={{ backgroundColor: "var(--lux-gold-bg)", color: "var(--lux-gold)", border: "1px solid var(--lux-gold)" }}>
                              {pendingNotificationsCount} active
                            </span>
                          )}
                        </div>
                        <button
                          onClick={() => {
                            setShowNotificationPopover(false);
                            setIsCreateNotificationOpen(true);
                          }}
                          className="text-[10px] font-medium flex items-center gap-1 hover:underline cursor-pointer"
                          style={{ color: "var(--lux-gold)" }}
                        >
                          <Plus className="h-3 w-3" />
                          New
                        </button>
                      </div>

                      <div className="max-h-72 overflow-y-auto space-y-2 pr-1 scrollbar-thin">
                        {requests.length === 0 ? (
                          <div className="py-8 text-center text-xs" style={{ color: "var(--lux-text-faint)" }}>
                            No notifications recorded.
                          </div>
                        ) : (
                          requests.slice(0, 6).map((req) => (
                            <div
                              key={req.id}
                              className="p-2.5 border transition-all hover:border-[var(--lux-gold)]"
                              style={{
                                borderColor: "var(--lux-border)",
                                backgroundColor: req.status === "Pending" ? "var(--lux-gold-bg)" : "var(--lux-bg)"
                              }}
                            >
                              <div className="flex items-center justify-between mb-1">
                                <span className="text-xs font-semibold" style={{ color: "var(--lux-text-primary)" }}>
                                  {req.reqFloor ? `Floor ${req.reqFloor}` : (req.floor ? `Floor ${req.floor}` : "Floor 1")} • Room {req.reqRoom || "—"}
                                </span>
                                <StatusDot status={req.status} />
                              </div>
                              <div className="flex items-center justify-between text-[10px]" style={{ color: "var(--lux-text-muted)" }}>
                                <span>{req.title || "Service Request"}</span>
                                <span className="font-mono">{req.date.split(" ")[1] || req.date}</span>
                              </div>
                            </div>
                          ))
                        )}
                      </div>

                      <div className="pt-3 mt-3 border-t flex items-center justify-between" style={{ borderColor: "var(--lux-border)" }}>
                        <button
                          onClick={() => {
                            setShowNotificationPopover(false);
                            setTab("requests");
                          }}
                          className="w-full text-center py-1.5 text-[11px] font-medium transition-colors hover:opacity-80 cursor-pointer"
                          style={{ color: "var(--lux-gold)" }}
                        >
                          View All in Request Activity →
                        </button>
                      </div>
                    </motion.div>
                  </>
                )}
              </AnimatePresence>
            </div>

            <ThemeToggle />
            <button onClick={logout} className="p-2 transition-colors hover:opacity-80" style={{ color: "var(--lux-text-faint)" }} title="Logout">
              <LogOut className="h-4 w-4" strokeWidth={1.5} />
            </button>
          </div>
        </nav>
      </header>

      {/* Real-time Floating Notification Pop-up Alert — Hotel Reception */}
      <AnimatePresence>
        {activeNotificationPopup && (
          <motion.div
            initial={{ opacity: 0, y: -24, scale: 0.94 }}
            animate={{ opacity: 1, y: 0, scale: 1 }}
            exit={{ opacity: 0, y: -24, scale: 0.94 }}
            transition={{ type: "spring", stiffness: 420, damping: 26 }}
            className="fixed top-20 right-6 z-[9999] max-w-md w-full p-5 border rounded-none shadow-2xl backdrop-blur-md"
            style={{
              position: "fixed",
              top: "5.5rem",
              right: "1.5rem",
              zIndex: 9999,
              backgroundColor: "var(--lux-bg-card)",
              borderColor: "var(--lux-gold)",
              boxShadow: "0 25px 50px -12px rgba(0,0,0,0.6), 0 0 20px rgba(212,175,55,0.25)"
            }}
          >
            <div className="flex items-start justify-between gap-3 mb-2.5">
              <div className="flex items-center gap-3">
                <div
                  className="w-9 h-9 rounded-full flex items-center justify-center shrink-0 animate-pulse"
                  style={{ backgroundColor: "var(--lux-gold-bg)", color: "var(--lux-gold)", border: "1px solid var(--lux-gold)" }}
                >
                  <Bell className="h-4.5 w-4.5" strokeWidth={2} />
                </div>
                <div>
                  <div className="flex items-center gap-1.5">
                    <span className="w-1.5 h-1.5 rounded-full bg-[var(--lux-gold)] animate-ping" />
                    <span className="text-[10px] uppercase tracking-[0.25em] font-semibold" style={{ color: "var(--lux-gold)" }}>
                      Reception Alert • PackCheck Guest App
                    </span>
                  </div>
                  <div className="text-sm font-medium tracking-tight mt-0.5" style={{ color: "var(--lux-text-primary)" }}>
                    {activeNotificationPopup.title || "Guest Luggage Service Requested"}
                  </div>
                </div>
              </div>
              <button
                onClick={() => setActiveNotificationPopup(null)}
                className="p-1 transition-opacity hover:opacity-70 cursor-pointer"
                style={{ color: "var(--lux-text-faint)" }}
                aria-label="Dismiss notification"
              >
                <X className="h-4 w-4" />
              </button>
            </div>

            {/* Prominent Floor & Room Details for Reception */}
            <div className="my-3.5 p-3.5 border flex items-center justify-between" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg)" }}>
              <div className="flex items-center gap-3">
                <div className="px-2.5 py-1 border text-xs font-semibold" style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-primary)", backgroundColor: "var(--lux-bg-mid)" }}>
                  {activeNotificationPopup.reqFloor ? `Floor ${activeNotificationPopup.reqFloor}` : (activeNotificationPopup.floor ? `Floor ${activeNotificationPopup.floor}` : "Floor 1")}
                </div>
                <div className="px-2.5 py-1 border text-xs font-mono font-bold" style={{ borderColor: "var(--lux-gold)", color: "var(--lux-gold)", backgroundColor: "var(--lux-gold-bg)" }}>
                  Room {activeNotificationPopup.reqRoom || "—"}
                </div>
              </div>
              <div className="text-right">
                <span className="text-[9px] uppercase tracking-wider block" style={{ color: "var(--lux-green)" }}>Luggage Service</span>
                <span className="text-[10px] font-mono" style={{ color: "var(--lux-text-faint)" }}>
                  {activeNotificationPopup.date.split(" ")[1] || "Just now"}
                </span>
              </div>
            </div>

            <p className="text-[11px] mb-3 leading-relaxed" style={{ color: "var(--lux-text-muted)" }}>
              Guest ordered luggage service via the PackCheck mobile app. Dispatch luggage cart to room.
            </p>

            <div className="flex items-center justify-between gap-2.5 pt-1">
              <button
                onClick={() => {
                  setTab("requests");
                  setActiveNotificationPopup(null);
                }}
                className="lux-tool-btn flex-1 text-center justify-center py-2 text-[10px] font-medium"
                style={{ borderColor: "var(--lux-gold)", color: "var(--lux-gold)" }}
              >
                <Eye className="h-3 w-3" strokeWidth={1.5} />
                View in Request Activity
              </button>
              <button
                onClick={() => {
                  updateRequestStatus(activeNotificationPopup.id, "Completed");
                  setActiveNotificationPopup(null);
                  toast.success("Guest Order Acknowledged", { description: "Luggage service marked as completed." });
                }}
                className="lux-tool-btn py-2 text-[10px] font-medium"
                style={{ borderColor: "var(--lux-green-border)", color: "var(--lux-green)", backgroundColor: "var(--lux-green-bg)" }}
              >
                <Check className="h-3 w-3" strokeWidth={2} />
                Accept & Complete
              </button>
            </div>
          </motion.div>
        )}
      </AnimatePresence>

      {/* New Notification Pop-up Modal */}
      <AnimatePresence>
        {isCreateNotificationOpen && (
          <motion.div
            initial={{ opacity: 0 }}
            animate={{ opacity: 1 }}
            exit={{ opacity: 0 }}
            className="lux-modal-overlay"
          >
            <motion.div
              initial={{ scale: 0.96, y: 12 }}
              animate={{ scale: 1, y: 0 }}
              exit={{ scale: 0.96, y: 12 }}
              className="lux-modal-content"
            >
              <div className="flex items-center justify-between mb-7">
                <div className="flex items-center gap-2.5">
                  <div className="w-8 h-8 rounded-full flex items-center justify-center" style={{ backgroundColor: "var(--lux-gold-bg)", color: "var(--lux-gold)", border: "1px solid var(--lux-gold)" }}>
                    <Bell className="h-4 w-4" strokeWidth={1.5} />
                  </div>
                  <div>
                    <h2 className="text-base font-medium tracking-wide" style={{ color: "var(--lux-text-primary)" }}>
                      Guest App Luggage Request
                    </h2>
                    <p className="text-[10px]" style={{ color: "var(--lux-text-muted)" }}>
                      Simulate or log a guest luggage assistance order for Reception
                    </p>
                  </div>
                </div>
                <button onClick={() => setIsCreateNotificationOpen(false)} className="p-1.5 transition-colors hover:opacity-60 cursor-pointer" style={{ color: "var(--lux-text-faint)" }}>
                  <X className="h-4 w-4" strokeWidth={1.5} />
                </button>
              </div>

              <form onSubmit={handleSendNotification} className="space-y-5">
                <Field label="Guest Room Floor">
                  <input
                    type="number"
                    min={1}
                    value={notifFloor}
                    onChange={(e) => setNotifFloor(e.target.value)}
                    className={inputClassName()}
                    placeholder="e.g. 2"
                    autoFocus
                    required
                  />
                </Field>
                <Field label="Guest Room Number">
                  <NumericKeypadInput
                    value={notifRoom}
                    onChange={setNotifRoom}
                    className={inputClassName()}
                    placeholder="e.g. 204"
                  />
                </Field>
                <Field label="Luggage Service Type">
                  <select
                    value={notifType}
                    onChange={(e) => setNotifType(e.target.value)}
                    className={selectClassName()}
                  >
                    <option value="Guest Luggage Pickup (Check-Out)">Guest Luggage Pickup (Check-Out)</option>
                    <option value="Guest Luggage Delivery (Check-In)">Guest Luggage Delivery (Check-In)</option>
                    <option value="Luggage Assistance Request">Luggage Assistance Request</option>
                    <option value="Express Luggage Transfer">Express Luggage Transfer</option>
                    <option value="Luggage Storage Transfer">Luggage Storage Transfer</option>
                  </select>
                </Field>

                <div className="flex justify-end gap-3 pt-3">
                  <button type="button" onClick={() => setIsCreateNotificationOpen(false)} className="lux-action-btn">
                    Cancel
                  </button>
                  <button
                    type="submit"
                    className="lux-action-btn"
                    style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)", borderColor: "var(--lux-gold)" }}
                  >
                    <Send className="h-3.5 w-3.5" strokeWidth={2} />
                    Dispatch to Reception
                  </button>
                </div>
              </form>
            </motion.div>
          </motion.div>
        )}
      </AnimatePresence>

      <main className="w-full px-8 py-10 md:px-12 lg:px-16 xl:px-20">
        {activeTab === "overview" && <OverviewPage hotelConfig={hotelConfig} carts={carts} requests={requests} userName={user.name} />}
        {activeTab === "fleet" && (
          <FleetOperationsPage
            carts={carts}
            floors={floors}
            isAdmin={isAdmin}
            addCart={addCart}
            removeCart={removeCart}
            updateCartStatus={updateCartStatus}
            createRequest={createRequest}
            advanceRequestForCart={advanceRequestForCart}
            requests={requests}
            clearRoomRequestInFirebase={clearRoomRequestInFirebase}
          />
        )}
        {activeTab === "requests" && (
          <RequestActivityPage
            requests={requests}
            carts={carts}
            assignCartToRequest={assignCartToRequest}
            updateRequestStatus={updateRequestStatus}
            onOpenNotificationModal={() => setIsCreateNotificationOpen(true)}
            clearRoomRequestInFirebase={clearRoomRequestInFirebase}
          />
        )}
        {activeTab === "managers" && isAdmin && (
          <ManagerAdministrationPage
            managers={managers}
            hotelName={hotelConfig.hotelName}
            createManager={createManager}
            disableManager={disableManager}
            enableManager={enableManager}
            deleteManager={deleteManager}
          />
        )}
        {activeTab === "configuration" && isAdmin && (
          <HotelConfigurationPage
            hotelConfig={hotelConfig}
            floors={floors}
            carts={carts}
            managers={managers}
            updateHotelConfig={updateHotelConfig}
          />
        )}
      </main>
    </div>
  );
}