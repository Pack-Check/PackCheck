"use client";

import { useState } from "react";
import { Eye, EyeOff, ShieldAlert } from "lucide-react";
import { cn } from "@/lib/utils";
import { toast } from "sonner";
import { useAuth } from "@/context/AuthContext";
import { getManagers, getAdminCredentials } from "@/lib/mockDb";
import { API_BASE_URL } from "@/lib/apiConfig";

interface LoginFormProps {
  role: "admin" | "manager";
  onSuccess: () => void;
}

export default function LoginForm({ role, onSuccess }: LoginFormProps) {
  const { login, hotelConfig, updateHotelConfig } = useAuth();
  const [emailOrId, setEmailOrId] = useState("");
  const [password, setPassword] = useState("");
  const [rememberMe, setRememberMe] = useState(false);
  const [showPassword, setShowPassword] = useState(false);

  const [errors, setErrors] = useState<{ emailOrId?: string; password?: string; general?: string }>({});
  const [statusText, setStatusText] = useState("");
  const [isVerifying, setIsVerifying] = useState(false);

  const validate = () => {
    const tempErrors: typeof errors = {};
    if (!emailOrId) {
      tempErrors.emailOrId = role === "admin" ? "Email address is required" : "Bellboy Head ID is required";
    } else if (role === "admin" && !/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(emailOrId)) {
      tempErrors.emailOrId = "Please enter a valid email address";
    } else if (role === "manager" && !/^BBH-[A-Z0-9]+$/i.test(emailOrId.trim())) {
      tempErrors.emailOrId = "Please enter a valid Bellboy Head ID (e.g. BBH-XXXXXX)";
    }

    if (!password) {
      tempErrors.password = "Password is required";
    } else if (password.length < 6) {
      tempErrors.password = "Password must be at least 6 characters";
    }

    setErrors(tempErrors);
    return Object.keys(tempErrors).length === 0;
  };

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (!validate()) return;

    setIsVerifying(true);
    setErrors({});

    // Verify based on role
    let verifiedName = "";
    let verifiedHotelName = "";
    let verifiedHotelId: number | undefined;
    let verificationError = "";

    if (role === "admin") {
      try {
        const response = await fetch(`${API_BASE_URL}/admin/login`, {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({
            email: emailOrId.trim(),
            password: password
          })
        });

        if (response.ok) {
          const data = await response.json();
          verifiedName = data.userName;
          localStorage.setItem("pack_check_token", data.token);
          const parsedHotelId = typeof data.hotelId === "number" && Number.isInteger(data.hotelId) && data.hotelId > 0
            ? data.hotelId
            : undefined;
          if (parsedHotelId !== undefined) {
            verifiedHotelId = parsedHotelId;
            localStorage.setItem("pack_check_hotel_id", String(parsedHotelId));
          }
          if (data.hotelName || parsedHotelId !== undefined) {
            verifiedHotelName = data.hotelName || "";
            if (data.hotelName) {
              localStorage.setItem("pack_check_hotel_name", data.hotelName);
            }
            updateHotelConfig({ 
              ...hotelConfig, 
              ...(parsedHotelId !== undefined ? { hotelId: parsedHotelId } : {}),
              ...(data.hotelName ? { hotelName: data.hotelName } : {}),
              setupCompleted: true,
              isConfigured: true
            });
          }
        } else {
          const errorData = await response.json().catch(() => null);
          verificationError = errorData?.message || "Invalid admin credentials.";
        }
      } catch {
        // Only allow local admin if credentials exist in mockDb and strictly match
        const storedAdmin = getAdminCredentials();
        if (storedAdmin && storedAdmin.email.toLowerCase() === emailOrId.trim().toLowerCase()) {
          if (storedAdmin.passwordText === password) {
            verifiedName = storedAdmin.name || "Administrator";
          } else {
            verificationError = "Invalid admin credentials.";
          }
        } else {
          verificationError = "Unable to connect to authentication server. Please verify your connection.";
        }
      }
    } else {
      try {
        const response = await fetch(`${API_BASE_URL}/bellboy-head/login`, {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({
            loginId: emailOrId.trim(),
            password: password
          })
        });

        if (response.ok) {
          const data = await response.json();
          verifiedName = data.userName || "Bellboy Head";
          localStorage.setItem("pack_check_token", data.token);
          const parsedHotelId = typeof data.hotelId === "number" && Number.isInteger(data.hotelId) && data.hotelId > 0
            ? data.hotelId
            : undefined;
          if (parsedHotelId !== undefined) {
            verifiedHotelId = parsedHotelId;
            localStorage.setItem("pack_check_hotel_id", String(parsedHotelId));
          }
          if (data.hotelName || parsedHotelId !== undefined) {
            verifiedHotelName = data.hotelName || "";
            if (data.hotelName) {
              localStorage.setItem("pack_check_hotel_name", data.hotelName);
            }
            updateHotelConfig({ 
              ...hotelConfig, 
              ...(parsedHotelId !== undefined ? { hotelId: parsedHotelId } : {}),
              ...(data.hotelName ? { hotelName: data.hotelName } : {}),
              setupCompleted: true,
              isConfigured: true
            });
          }
        } else {
          const errorData = await response.json().catch(() => null);
          verificationError = errorData?.message || "Invalid Bellboy Head credentials.";
        }
      } catch {
        // Only allow local manager if account exists in mockDb and strictly matches
        const managersList = getManagers();
        const matchedManager = managersList.find(m => m.id.toLowerCase() === emailOrId.trim().toLowerCase());
        if (matchedManager) {
          if (matchedManager.status === "Inactive") {
            verificationError = "This Bellboy Head account has been disabled.";
          } else if (matchedManager.passwordText === password) {
            verifiedName = matchedManager.name || matchedManager.id;
          } else {
            verificationError = "Invalid Bellboy Head credentials.";
          }
        } else {
          verificationError = "Unable to connect to authentication server. Please verify your connection.";
        }
      }
    }

    if (verificationError) {
      setTimeout(() => {
        setIsVerifying(false);
        setErrors({ general: verificationError });
        toast.error("Authentication Failed", {
          description: verificationError,
          className: "lux-toast-error",
        });
      }, 800);
      return;
    }

    const steps = [
      "Verifying Credentials...",
      role === "admin" ? "Authorizing Security Node..." : "Initiating Bellboy Head Session...",
      "Syncing Property Databases...",
      "Establishing Secured WebSockets...",
      "Workspace Ready"
    ];

    for (let i = 0; i < steps.length; i++) {
      setStatusText(steps[i]);
      await new Promise((resolve) =>
        setTimeout(resolve, i === steps.length - 1 ? 600 : 350)
      );
    }

    setIsVerifying(false);
    toast.success("Welcome Back", {
      description: `Authenticated as ${verifiedName}. Workspace loaded.`,
      className: "lux-toast-success",
    });

    login(emailOrId.trim().toUpperCase(), verifiedName, role, verifiedHotelName, verifiedHotelId);
    onSuccess();
  };

  return (
    <div className="w-full flex flex-col">
      {isVerifying ? (
        /* ── Loading State ── */
        <div className="flex flex-col items-center justify-center py-20 text-center space-y-7">
          {/* Elegant gold ring spinner */}
          <div className="relative w-11 h-11 flex items-center justify-center">
            <div className="absolute inset-0 border rounded-full" style={{ borderColor: "var(--lux-gold)", opacity: 0.1 }} />
            <div
              className="absolute inset-0 border-t rounded-full animate-spin"
              style={{ borderColor: "var(--lux-gold)", opacity: 0.7, animationDuration: "2.2s" }}
            />
            <div className="w-1.5 h-1.5 rounded-full" style={{ backgroundColor: "var(--lux-gold)" }} />
          </div>
          <div className="space-y-2">
            <p className="text-[9px] font-sans tracking-[0.26em] uppercase font-semibold" style={{ color: "var(--lux-gold)" }}>
              Access Portal
            </p>
            <p className="text-[11px] font-sans tracking-wide max-w-[240px] leading-relaxed font-light" style={{ color: "var(--lux-text-muted)" }}>
              {statusText}
            </p>
          </div>
        </div>
      ) : (
        /* ── Form ── */
        <form onSubmit={handleSubmit} className="space-y-6">
          {/* General error banner */}
          {errors.general && (
            <div className="p-3.5 border text-[11px] font-sans tracking-wide font-light flex items-center gap-3" style={{ backgroundColor: "var(--lux-red-bg)", borderColor: "var(--lux-red-border)", color: "var(--lux-red)" }}>
              <ShieldAlert className="w-4 h-4 shrink-0" />
              <span>{errors.general}</span>
            </div>
          )}

          {/* Email or Bellboy Head ID */}
          <div className="space-y-2 group">
            <div className="flex justify-between items-baseline">
              <label className="text-[9px] font-sans font-semibold uppercase tracking-[0.22em] transition-colors duration-300" style={{ color: "var(--lux-text-muted)" }}>
                {role === "admin" ? "Email Address" : "Bellboy Head ID"}
              </label>
              {errors.emailOrId && (
                <span className="text-[10px] font-sans tracking-wide font-light" style={{ color: "var(--lux-amber)" }}>
                  {errors.emailOrId}
                </span>
              )}
            </div>
            <div className="relative">
              <input
                type="text"
                value={emailOrId}
                onChange={(e) => {
                  setEmailOrId(e.target.value);
                  if (errors.emailOrId) setErrors({ ...errors, emailOrId: undefined });
                }}
                className={cn(
                  "lux-input w-full px-4 py-3.5 text-sm rounded-none focus:outline-none",
                  errors.emailOrId ? "" : ""
                )}
                style={errors.emailOrId ? { borderColor: "var(--lux-amber)" } : {}}
                autoComplete={role === "admin" ? "email" : "off"}
              />
              {/* Animated underline on focus */}
              <div
                className={cn(
                  "absolute bottom-0 left-0 h-px w-0 group-focus-within:w-full transition-all duration-500 ease-out"
                )}
                style={{ backgroundColor: errors.emailOrId ? "var(--lux-amber)" : "var(--lux-gold)" }}
              />
            </div>
          </div>

          {/* Password */}
          <div className="space-y-2 group">
            <div className="flex justify-between items-baseline">
              <label className="text-[9px] font-sans font-semibold uppercase tracking-[0.22em] transition-colors duration-300" style={{ color: "var(--lux-text-muted)" }}>
                Password
              </label>
              {errors.password && (
                <span className="text-[10px] font-sans tracking-wide font-light" style={{ color: "var(--lux-amber)" }}>
                  {errors.password}
                </span>
              )}
            </div>
            <div className="relative">
              <input
                type={showPassword ? "text" : "password"}
                value={password}
                onChange={(e) => {
                  setPassword(e.target.value);
                  if (errors.password) setErrors({ ...errors, password: undefined });
                }}
                className={cn(
                  "lux-input w-full px-4 py-3.5 pr-12 text-sm rounded-none focus:outline-none"
                )}
                style={errors.password ? { borderColor: "var(--lux-amber)" } : {}}
                autoComplete="current-password"
              />
              <button
                type="button"
                onClick={() => setShowPassword(!showPassword)}
                className="absolute right-4 top-1/2 -translate-y-1/2 transition-colors duration-300 cursor-pointer"
                style={{ color: "var(--lux-text-muted)" }}
              >
                {showPassword ? (
                  <EyeOff size={15} strokeWidth={1.5} />
                ) : (
                  <Eye size={15} strokeWidth={1.5} />
                )}
              </button>
              <div
                className={cn(
                  "absolute bottom-0 left-0 h-px w-0 group-focus-within:w-full transition-all duration-500 ease-out"
                )}
                style={{ backgroundColor: errors.password ? "var(--lux-amber)" : "var(--lux-gold)" }}
              />
            </div>
          </div>

          {/* Remember Me & Note */}
          <div className="flex justify-between items-center pt-1">
            <label className="flex items-center gap-3 cursor-pointer group/cb select-none">
              <input
                type="checkbox"
                checked={rememberMe}
                onChange={() => setRememberMe(!rememberMe)}
                className="sr-only"
              />
              <div
                className={cn(
                  "w-3.5 h-3.5 border flex items-center justify-center transition-all duration-300 rounded-none flex-shrink-0"
                )}
                style={
                  rememberMe
                    ? { borderColor: "var(--lux-gold)", backgroundColor: "var(--lux-gold-bg)" }
                    : { borderColor: "var(--lux-border)", backgroundColor: "transparent" }
                }
              >
                {rememberMe && (
                  <span style={{ color: "var(--lux-gold)", fontSize: "8px", fontWeight: "bold" }}>✓</span>
                )}
              </div>
              <span className="text-[10px] font-sans uppercase tracking-[0.18em] transition-colors duration-300" style={{ color: "var(--lux-text-muted)" }}>
                Remember terminal
              </span>
            </label>

            {role === "manager" ? (
              <span className="text-[9px] font-sans uppercase tracking-[0.12em] italic" style={{ color: "var(--lux-text-faint)" }}>
                Password issued by Admin
              </span>
            ) : (
              <a
                href="#"
                onClick={(e) => {
                  e.preventDefault();
                  toast.info("Password Reset", {
                    description: "Password reset procedures are managed via your corporate directory.",
                    className: "lux-toast-info",
                  });
                }}
                className="text-[10px] font-sans uppercase tracking-[0.18em] transition-colors duration-300"
                style={{ color: "var(--lux-gold)", opacity: 0.6 }}
              >
                Forgot password?
              </a>
            )}
          </div>

          {/* Actions */}
          <div className="pt-3 space-y-4">
            {/* Primary CTA */}
            <button
              type="submit"
              className="group relative w-full py-4 text-[10px] uppercase tracking-[0.3em] font-bold transition-all duration-300 overflow-hidden cursor-pointer rounded-none"
              style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)" }}
            >
              <span className="relative z-10 font-sans">
                {role === "admin" ? "Access Admin Console" : "Establish Bellboy Head Node"}
              </span>
              <div className="absolute inset-0 opacity-20" style={{ background: "linear-gradient(to right, transparent, rgba(255,255,255,0.3), transparent)" }} />
            </button>
          </div>
        </form>
      )}
    </div>
  );
}