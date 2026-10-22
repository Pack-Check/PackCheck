"use client";

import { useEffect, useState } from "react";
import { motion, AnimatePresence } from "framer-motion";
import { X, ArrowLeft, Shield, Users } from "lucide-react";
import LoginForm from "./LoginForm";
import RegisterForm from "./RegisterForm";
import { cn } from "@/lib/utils";

interface AuthModalProps {
  isOpen: boolean;
  onClose: () => void;
}

type TabType = "signin" | "signup";
type RoleType = "admin" | "manager" | null;

export default function AuthModal({ isOpen, onClose }: AuthModalProps) {
  const [role, setRole] = useState<RoleType>(null);
  const [activeTab, setActiveTab] = useState<TabType>("signin");

  // Lock scrolling when the modal is open
  useEffect(() => {
    if (!isOpen) return;

    const originalOverflow = document.body.style.overflow;
    document.body.style.overflow = "hidden";

    return () => {
      document.body.style.overflow = originalOverflow;
    };
  }, [isOpen]);

  // Handle ESC key to close modal
  useEffect(() => {
    if (!isOpen) return;

    const handleKeyDown = (e: KeyboardEvent) => {
      if (e.key === "Escape") {
        onClose();
      }
    };
    window.addEventListener("keydown", handleKeyDown);
    return () => window.removeEventListener("keydown", handleKeyDown);
  }, [isOpen, onClose]);

  // Reset modal state on close
  const handleClose = () => {
    onClose();
    setTimeout(() => {
      setRole(null);
      setActiveTab("signin");
    }, 300);
  };

  const handleAuthSuccess = () => {
    handleClose();
  };

  return (
    <AnimatePresence>
      {isOpen && (
        <div className="fixed inset-0 z-[100] flex items-center justify-center p-4 sm:p-6 md:p-10">

          {/* Backdrop overlay */}
          <motion.div
            initial={{ opacity: 0 }}
            animate={{ opacity: 1 }}
            exit={{ opacity: 0 }}
            transition={{ duration: 0.4, ease: "easeInOut" }}
            onClick={handleClose}
            className="absolute inset-0 cursor-pointer lux-overlay"
          />

          {/* Modal Container */}
          <motion.div
            initial={{ opacity: 0, scale: 0.96, y: 15 }}
            animate={{ opacity: 1, scale: 1, y: 0 }}
            exit={{ opacity: 0, scale: 0.96, y: 15 }}
            transition={{ duration: 0.5, ease: [0.16, 1, 0.3, 1] }}
            className="relative w-full max-w-4xl max-h-[90vh] shadow-[0_50px_120px_rgba(0,0,0,0.45)] grid grid-cols-1 lg:grid-cols-[38%_62%] overflow-hidden min-h-[500px] lux-modal"
          >

            {/* LEFT SIDE: Luxury brand panel (desktop only) */}
            <div className="hidden lg:flex flex-col justify-between p-10 border-r relative overflow-hidden" style={{ backgroundColor: "var(--lux-bg)", borderColor: "var(--lux-border)" }}>

              {/* Subtle ambient glow */}
              <div className="absolute bottom-0 left-0 w-48 h-48 rounded-full pointer-events-none" style={{ backgroundColor: "var(--lux-gold)", opacity: 0.04 }} />

              {/* Top: Brand identity */}
              <div className="space-y-5 relative z-10">
                <div className="flex items-center gap-2.5">
                  <div className="w-1.5 h-1.5 rounded-full animate-pulse" style={{ backgroundColor: "var(--lux-gold)", opacity: 0.7 }} />
                  <span className="text-[9px] font-sans tracking-[0.28em] font-semibold uppercase" style={{ color: "var(--lux-gold)" }}>
                    Operational Workspace
                  </span>
                </div>

                <div className="space-y-3 pt-4">
                  <div className="w-8 h-px" style={{ backgroundColor: "var(--lux-gold)" }} />
                  <div>
                    <h3 className="text-2xl font-light tracking-tight leading-tight" style={{ color: "var(--lux-text-primary)" }}>
                      Pack‑Check
                    </h3>
                    <p className="font-light text-base mt-0.5 italic" style={{ color: "var(--lux-text-muted)" }}>
                      Operations OS
                    </p>
                  </div>
                  <p className="text-xs font-light leading-relaxed max-w-[180px]" style={{ color: "var(--lux-text-muted)" }}>
                    Intelligence for premium hospitality properties worldwide.
                  </p>
                </div>
              </div>

              {/* Middle: Auth context */}
              <div className="space-y-4 py-8 relative z-10">
                <div className="space-y-1">
                  <span className="text-[9px] tracking-[0.22em] uppercase block font-semibold font-sans" style={{ color: "var(--lux-gold)", opacity: 0.9 }}>
                    Property Access
                  </span>
                  <p className="text-[11px] font-light leading-relaxed" style={{ color: "var(--lux-text-muted)" }}>
                    Authenticate with your authorized property credentials to access your hotel terminal.
                  </p>
                </div>
              </div>

              {/* Bottom: Property class */}
              <div className="relative z-10">
                <p className="text-[9px] font-sans tracking-[0.22em] uppercase font-medium leading-relaxed" style={{ color: "var(--lux-text-faint)" }}>
                  Exclusively for five-star<br />& luxury properties
                </p>
              </div>

              {/* Right-edge subtle gold line */}
              <div className="absolute right-0 top-0 bottom-0 w-px" style={{ background: "linear-gradient(to bottom, transparent, var(--lux-gold), transparent)", opacity: 0.08 }} />
            </div>

            {/* RIGHT SIDE: Interactive forms */}
            <div className="p-8 sm:p-12 flex flex-col relative justify-between max-h-[90vh] overflow-y-auto" style={{ backgroundColor: "var(--lux-bg)" }}>

              {/* Close Button */}
              <button
                onClick={handleClose}
                className="absolute right-6 top-6 transition-colors duration-300 p-1 cursor-pointer z-10"
                style={{ color: "var(--lux-text-muted)" }}
                aria-label="Close modal"
              >
                <X size={17} strokeWidth={1.5} />
              </button>

              <div className="w-full flex-grow flex flex-col justify-center">
                <AnimatePresence mode="wait">
                  {role === null ? (
                    /* ── ROLE SELECTION SCREEN ── */
                    <motion.div
                      key="role-selection"
                      initial={{ opacity: 0, y: 10 }}
                      animate={{ opacity: 1, y: 0 }}
                      exit={{ opacity: 0, y: -10 }}
                      transition={{ duration: 0.3 }}
                      className="space-y-8 py-4"
                    >
                      <div className="space-y-2">
                        <span className="text-[9px] font-sans uppercase tracking-[0.3em] font-semibold" style={{ color: "var(--lux-gold)" }}>
                          System Access
                        </span>
                        <h2 className="text-2xl font-light tracking-tight" style={{ color: "var(--lux-text-primary)" }}>
                          Select Access Terminal
                        </h2>
                        <p className="text-xs font-light max-w-md" style={{ color: "var(--lux-text-muted)" }}>
                          To enter the Hotel Operations Management System, please select your verified operational role.
                        </p>
                      </div>

                      <div className="grid grid-cols-1 sm:grid-cols-2 gap-4 pt-2">
                        {/* Admin Option Card */}
                        <button
                          onClick={() => {
                            setRole("admin");
                            setActiveTab("signin");
                          }}
                          className="group flex flex-col text-left p-6 border transition-all duration-300 cursor-pointer relative overflow-hidden"
                          style={{ backgroundColor: "var(--lux-surface)", borderColor: "var(--lux-border)" }}
                        >
                          <div className="absolute top-0 right-0 w-24 h-24 rounded-bl-full pointer-events-none transition-all duration-300" style={{ backgroundColor: "var(--lux-gold)", opacity: 0.015 }} />
                          <div className="p-3 border w-fit mb-5 transition-all duration-300" style={{ backgroundColor: "var(--lux-gold-bg)", borderColor: "var(--lux-border)", color: "var(--lux-gold)" }}>
                            <Shield className="w-5 h-5" strokeWidth={1.5} />
                          </div>
                          <span className="text-[11px] font-sans font-semibold uppercase tracking-[0.2em] mb-1" style={{ color: "var(--lux-gold)" }}>
                            Admin Portal
                          </span>
                          <p className="text-[10px] font-light leading-relaxed" style={{ color: "var(--lux-text-muted)" }}>
                            Configure the property, manage bellboy head credentials, and supervise smart-cart operations.
                          </p>
                        </button>

                        {/* Manager Option Card */}
                        <button
                          onClick={() => {
                            setRole("manager");
                            setActiveTab("signin");
                          }}
                          className="group flex flex-col text-left p-6 border transition-all duration-300 cursor-pointer relative overflow-hidden"
                          style={{ backgroundColor: "var(--lux-surface)", borderColor: "var(--lux-border)" }}
                        >
                          <div className="absolute top-0 right-0 w-24 h-24 rounded-bl-full pointer-events-none transition-all duration-300" style={{ backgroundColor: "var(--lux-gold)", opacity: 0.015 }} />
                          <div className="p-3 border w-fit mb-5 transition-all duration-300" style={{ backgroundColor: "var(--lux-gold-bg)", borderColor: "var(--lux-border)", color: "var(--lux-gold)" }}>
                            <Users className="w-5 h-5" strokeWidth={1.5} />
                          </div>
                          <span className="text-[11px] font-sans font-semibold uppercase tracking-[0.2em] mb-1" style={{ color: "var(--lux-gold)" }}>
                            Bellboy Head Terminal
                          </span>
                          <p className="text-[10px] font-light leading-relaxed" style={{ color: "var(--lux-text-muted)" }}>
                            Track fleet telemetry, action cart requests, and maintain priority request logs.
                          </p>
                        </button>
                      </div>
                    </motion.div>
                  ) : (
                    /* ── LOGIN FORM SCREEN ── */
                    <motion.div
                      key="auth-forms"
                      initial={{ opacity: 0, y: 10 }}
                      animate={{ opacity: 1, y: 0 }}
                      exit={{ opacity: 0, y: -10 }}
                      transition={{ duration: 0.3 }}
                      className="space-y-6 flex-grow flex flex-col justify-center"
                    >
                      {/* Back to Role Selection */}
                      <button
                        onClick={() => setRole(null)}
                        className="flex items-center gap-2 text-[10px] font-sans uppercase tracking-[0.22em] transition-colors duration-300 cursor-pointer group self-start font-semibold"
                        style={{ color: "var(--lux-gold)", opacity: 0.55 }}
                      >
                        <ArrowLeft size={11} strokeWidth={2} className="group-hover:-translate-x-0.5 transition-transform duration-300" />
                        <span>Change Role ({role === "admin" ? "Admin" : "Bellboy Head"})</span>
                      </button>

                      {/* Header with Tab triggers */}
                      <div className="space-y-4">
                        <div className="flex items-center gap-2">
                          <div className="w-1.5 h-1.5 rounded-full animate-pulse" style={{ backgroundColor: "var(--lux-gold)" }} />
                          <span className="text-[9px] font-sans tracking-[0.2em] uppercase font-semibold" style={{ color: "var(--lux-text-muted)" }}>
                            {role === "admin" ? "Admin Authentication" : "Bellboy Head Authentication"}
                          </span>
                        </div>

                        {role === "admin" ? (
                          <div className="flex gap-7 pb-3" style={{ borderBottom: "1px solid var(--lux-border)" }}>
                            {(["signin", "signup"] as TabType[]).map((tab) => {
                              const isActive = activeTab === tab;
                              return (
                                <button
                                  key={tab}
                                  onClick={() => setActiveTab(tab)}
                                  className={cn(
                                    "relative text-[11px] font-sans uppercase tracking-[0.22em] font-medium pb-2.5 transition-colors duration-300 cursor-pointer",
                                  )}
                                  style={{ color: isActive ? "var(--lux-text-primary)" : "var(--lux-text-muted)" }}
                                >
                                  {tab === "signin" ? "Sign In" : "Register Property"}
                                  {isActive && (
                                    <motion.div
                                      layoutId="authTabUnderline"
                                      className="absolute bottom-0 left-0 right-0 h-px"
                                      style={{ backgroundColor: "var(--lux-gold)" }}
                                      transition={{ type: "spring", stiffness: 380, damping: 32 }}
                                    />
                                  )}
                                </button>
                              );
                            })}
                          </div>
                        ) : (
                          <div className="pb-3" style={{ borderBottom: "1px solid var(--lux-border)" }}>
                            <span className="text-[11px] font-sans uppercase tracking-[0.22em] font-semibold pb-2.5 block w-fit" style={{ color: "var(--lux-text-primary)", borderBottom: `1px solid var(--lux-gold)` }}>
                              Secure Sign In
                            </span>
                          </div>
                        )}
                      </div>

                      {/* Forms */}
                      <div className="flex-grow pt-2">
                        <AnimatePresence mode="wait">
                          {activeTab === "signin" ? (
                            <motion.div
                              key="signin-form"
                              initial={{ opacity: 0, x: -8 }}
                              animate={{ opacity: 1, x: 0 }}
                              exit={{ opacity: 0, x: 8 }}
                              transition={{ duration: 0.25 }}
                            >
                              <LoginForm role={role} onSuccess={handleAuthSuccess} />
                            </motion.div>
                          ) : (
                            <motion.div
                              key="signup-form"
                              initial={{ opacity: 0, x: 8 }}
                              animate={{ opacity: 1, x: 0 }}
                              exit={{ opacity: 0, x: -8 }}
                              transition={{ duration: 0.25 }}
                            >
                              <RegisterForm onSuccess={handleAuthSuccess} />
                            </motion.div>
                          )}
                        </AnimatePresence>
                      </div>
                    </motion.div>
                  )}
                </AnimatePresence>
              </div>

              {/* Footer */}
              <div className="pt-6 mt-4 border-t flex items-center justify-between" style={{ borderColor: "var(--lux-border)" }}>
                <span className="text-[9px] font-sans uppercase tracking-[0.2em] font-medium" style={{ color: "var(--lux-text-faint)" }}>
                  Secure Operations Portal
                </span>
                <span className="text-[9px] font-sans uppercase tracking-[0.2em]" style={{ color: "var(--lux-text-faint)" }}>
                  Enterprise Suite v3.5
                </span>
              </div>
            </div>

          </motion.div>
        </div>
      )}
    </AnimatePresence>
  );
}