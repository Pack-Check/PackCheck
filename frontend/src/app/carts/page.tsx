"use client";

import { motion } from "framer-motion";
import Lenis from "lenis";
import {
  ShieldCheck, Circle, Check, Building, Luggage
} from "lucide-react";
import Link from "next/link";
import { useState, useEffect } from "react";
import { useRouter } from "next/navigation";
import { useAuth } from "@/context/AuthContext";
import { Label, GoldRule } from "@/features/marketing/components";
import ThemeAwareBackground from "@/components/backgrounds/ThemeAwareBackground";
import dynamic from "next/dynamic";

const ProductScene = dynamic(() => import("@/components/ProductScene"), { ssr: false });

type CartState = "AVAILABLE" | "REQUEST ASSIGNED" | "OCCUPIED" | "IN TRANSIT" | "COMPLETED";

export default function CartsPage() {
  const { isAuthenticated } = useAuth();
  const router = useRouter();

  const [selectedState, setSelectedState] = useState<CartState>("OCCUPIED");

  useEffect(() => {
    if (isAuthenticated) {
      router.replace("/");
    }
  }, [isAuthenticated, router]);

  useEffect(() => {
    if (isAuthenticated) return;

    const lenis = new Lenis({
      duration: 1.2,
      easing: (t) => Math.min(1, 1.001 - Math.pow(2, -10 * t)),
      smoothWheel: true,
    });
    window.lenis = lenis;

    let rafId: number;
    function raf(time: number) {
      lenis.raf(time);
      rafId = requestAnimationFrame(raf);
    }
    rafId = requestAnimationFrame(raf);

    return () => {
      window.lenis = null;
      lenis.destroy();
      cancelAnimationFrame(rafId);
    };
  }, [isAuthenticated]);

  if (isAuthenticated) {
    return (
      <div className="min-h-screen flex items-center justify-center" style={{ backgroundColor: "var(--lux-bg)" }}>
        <div className="w-1.5 h-1.5 rounded-full animate-pulse" style={{ backgroundColor: "var(--lux-gold)" }} />
      </div>
    );
  }

  const cartStates: {
    id: CartState;
    title: string;
    subtitle: string;
    description: string;
    badge: string;
    badgeColor: string;
  }[] = [
      {
        id: "AVAILABLE",
        title: "01. Available & Standby",
        subtitle: "Calibrated & Ready at Bay",
        description: "The cart platform is verified empty. Standing by at the luggage bay, ready for immediate dispatch when a guest service request arrives.",
        badge: "AVAILABLE",
        badgeColor: "var(--lux-green)",
      },
      {
        id: "REQUEST ASSIGNED",
        title: "02. Request Assigned",
        subtitle: "Allocated to Guest Arrival",
        description: "Front of House assigns the cart to an incoming luggage request. The cart receives room details and staff destination context.",
        badge: "ASSIGNED",
        badgeColor: "var(--lux-gold)",
      },
      {
        id: "OCCUPIED",
        title: "03. Occupied (Luggage Confirmed)",
        subtitle: "Luggage Loaded on Platform",
        description: "Luggage is loaded onto the cart deck. Dual optical sensors confirm presence and associate the luggage directly with the assigned task.",
        badge: "OCCUPIED",
        badgeColor: "var(--lux-gold)",
      },
      {
        id: "IN TRANSIT",
        title: "04. In Transit",
        subtitle: "Floor & Elevator Travel",
        description: "The cart moves through corridors and elevator lifts. Intelligence maintains active task state during movement and elevator pauses.",
        badge: "IN TRANSIT",
        badgeColor: "var(--lux-gold)",
      },
      {
        id: "COMPLETED",
        title: "05. Delivery Completed",
        subtitle: "Luggage Removal Verified",
        description: "Staff unloads the luggage at the guest suite door. Confirmed deck emptiness automatically authorizes task completion.",
        badge: "VERIFIED",
        badgeColor: "var(--lux-green)",
      },
    ];

  return (
    <main
      className="relative min-h-screen overflow-x-hidden pt-16 md:pt-[72px]"
      style={{
        backgroundColor: "var(--lux-bg)",
        color: "var(--lux-text-primary)",
        fontFeatureSettings: '"ss01" 1, "kern" 1',
      }}
    >
      {/* ════════════════════════════════ SECTION 1 — THE CART (PRODUCT HERO) ════════════════════════════════ */}
      <div className="relative">
        <ThemeAwareBackground />
        <section className="relative z-10 w-full min-h-screen flex items-center py-16 pt-28">
          <div className="w-full px-6 sm:px-8 md:px-12 lg:px-16 xl:px-20 max-w-[1800px] mx-auto">
            <div className="grid grid-cols-1 lg:grid-cols-[45%_55%] gap-12 lg:gap-16 items-center">

              {/* Left Column: Vision & Positioning */}
              <motion.div
                initial={{ opacity: 0, y: 30 }}
                animate={{ opacity: 1, y: 0 }}
                transition={{ duration: 0.9, ease: [0.16, 1, 0.3, 1] }}
                className="flex flex-col items-start pr-0 lg:pr-8"
              >
                <Label>THE PACKCHECK SYSTEM</Label>
                <GoldRule />

                <h1 className="text-[clamp(2.6rem,5vw,4.2rem)] font-light leading-[1.06] tracking-tight mb-8">
                  Meet the Smart Cart.
                  <br />
                  <span style={{ color: "var(--lux-gold)" }}>Elevated Operations.</span>
                </h1>

                <p className="text-base md:text-lg leading-relaxed mb-10 max-w-md" style={{ color: "var(--lux-text-muted)" }}>
                  PackCheck transforms traditional hotel luggage carts into intelligent operational assets. Connected directly to your property dispatch network, it brings continuous awareness, seamless accountability, and effortless coordination to luxury hospitality operations.
                </p>

                <div className="flex flex-wrap gap-4 pt-2">
                  <button
                    onClick={() => {
                      document.getElementById("operational-awareness")?.scrollIntoView({ behavior: "smooth" });
                    }}
                    className="px-8 py-4 text-[10px] uppercase tracking-[0.35em] font-semibold transition-all duration-300 rounded-[4px] cursor-pointer hover:bg-[var(--lux-gold)] hover:text-[var(--lux-bg)]"
                    style={{ border: "1px solid var(--lux-gold-border)", color: "var(--lux-gold)", backgroundColor: "var(--lux-gold-bg)" }}
                  >
                    Explore Awareness
                  </button>
                  <Link
                    href="/#cta"
                    className="px-8 py-4 text-[10px] uppercase tracking-[0.35em] font-semibold transition-all duration-300 text-center rounded-[4px] border hover:opacity-85"
                    style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-secondary)", backgroundColor: "var(--lux-bg-card)" }}
                  >
                    Inquire
                  </Link>
                </div>
              </motion.div>

              {/* Right Column: 3D Model Presentation */}
              <motion.div
                initial={{ opacity: 0, y: 40 }}
                animate={{ opacity: 1, y: 0 }}
                transition={{ duration: 0.9, delay: 0.15, ease: [0.16, 1, 0.3, 1] }}
                className="relative flex flex-col gap-6"
              >
                <div
                  className="w-full h-[420px] sm:h-[480px] border rounded-[4px] relative overflow-hidden backdrop-blur-sm shadow-2xl"
                  style={{
                    borderColor: "var(--lux-border)",
                    backgroundColor: "var(--lux-bg-card)",
                    boxShadow: "var(--lux-shadow-md)"
                  }}
                >
                  <div className="absolute top-4 left-4 z-20 flex items-center gap-2">
                    <div className="w-1.5 h-1.5 rounded-full bg-[var(--lux-gold)] animate-pulse" />
                    <span className="text-[9px] uppercase tracking-[0.2em] font-medium" style={{ color: "var(--lux-text-muted)" }}>
                      PackCheck Intelligent Luggage Cart
                    </span>
                  </div>
                  <ProductScene />
                </div>

                <div className="grid grid-cols-3 gap-4">
                  <div className="p-5 border rounded-[4px] text-center" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                    <span className="text-[10px] uppercase tracking-wider block mb-1.5" style={{ color: "var(--lux-text-muted)" }}>Operational Role</span>
                    <span className="text-sm font-semibold" style={{ color: "var(--lux-gold)" }}>Luggage Dispatch</span>
                  </div>
                  <div className="p-5 border rounded-[4px] text-center" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                    <span className="text-[10px] uppercase tracking-wider block mb-1.5" style={{ color: "var(--lux-text-muted)" }}>Deck Awareness</span>
                    <span className="text-sm font-semibold" style={{ color: "var(--lux-text-primary)" }}>Dual-Sensor Verification</span>
                  </div>
                  <div className="p-5 border rounded-[4px] text-center" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                    <span className="text-[10px] uppercase tracking-wider block mb-1.5" style={{ color: "var(--lux-text-muted)" }}>Fleet Connectivity</span>
                    <span className="text-sm font-semibold text-[#6fcf97]">Active Sync</span>
                  </div>
                </div>
              </motion.div>

            </div>
          </div>
        </section>
      </div>

      {/* ════════════════════════════════ SECTION 2 — WHAT THE CART KNOWS (AWARENESS) ════════════════════════════════ */}
      <section id="operational-awareness" className="relative z-10 min-h-screen py-24 md:py-32">
        <ThemeAwareBackground />
        <div className="relative z-10 w-full px-6 sm:px-8 md:px-12 lg:px-16 xl:px-20 max-w-[1800px] mx-auto">
          <div className="max-w-7xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 20 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.3 }}
              transition={{ duration: 0.8 }}
            >
              <Label>CONTINUOUS AWARENESS</Label>
              <GoldRule />
              <h2 className="text-[clamp(2.4rem,4.5vw,4.8rem)] font-light leading-[1.06] tracking-tight mb-6" style={{ color: "var(--lux-text-primary)" }}>
                What the Cart Knows
              </h2>
              <p className="text-base md:text-lg leading-relaxed max-w-3xl mb-16" style={{ color: "var(--lux-text-muted)" }}>
                The cart is no longer a passive piece of hotel equipment. PackCheck gives every cart operational awareness, automatically reflecting physical states into property dispatch.
              </p>
            </motion.div>

            <div className="grid grid-cols-1 lg:grid-cols-12 gap-8 items-start">
              {/* Left Column: State Selection List */}
              <div className="lg:col-span-5 flex flex-col gap-3">
                {cartStates.map((st) => {
                  const isActive = selectedState === st.id;
                  return (
                    <button
                      key={st.id}
                      onClick={() => setSelectedState(st.id)}
                      className="p-5 md:p-6 border rounded-[4px] text-left transition-all duration-300 cursor-pointer flex items-center justify-between"
                      style={{
                        borderColor: isActive ? "var(--lux-gold-border)" : "var(--lux-border)",
                        backgroundColor: isActive ? "var(--lux-gold-bg)" : "var(--lux-bg-card)",
                        boxShadow: isActive ? "var(--lux-shadow-sm)" : "none",
                      }}
                    >
                      <div className="flex flex-col">
                        <span className="text-[10px] uppercase tracking-[0.2em] font-semibold mb-1.5" style={{ color: isActive ? "var(--lux-gold)" : "var(--lux-text-muted)" }}>
                          {st.subtitle}
                        </span>
                        <span className="text-base font-medium" style={{ color: isActive ? "var(--lux-text-primary)" : "var(--lux-text-secondary)" }}>
                          {st.title}
                        </span>
                      </div>
                      <span
                        className="px-3 py-1.5 text-[10px] uppercase tracking-wider font-semibold rounded-[3px] border"
                        style={{
                          color: st.badgeColor,
                          borderColor: `${st.badgeColor}40`,
                          backgroundColor: `${st.badgeColor}10`,
                        }}
                      >
                        {st.badge}
                      </span>
                    </button>
                  );
                })}
              </div>

              {/* Right Column: Selected State Focus Detail */}
              <div className="lg:col-span-7">
                {cartStates.map((st) => {
                  if (st.id !== selectedState) return null;
                  return (
                    <motion.div
                      key={st.id}
                      initial={{ opacity: 0, x: 20 }}
                      animate={{ opacity: 1, x: 0 }}
                      transition={{ duration: 0.4 }}
                      className="p-8 sm:p-10 md:p-12 border rounded-[4px] flex flex-col justify-between min-h-[420px]"
                      style={{ borderColor: "var(--lux-gold-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-md)" }}
                    >
                      <div>
                        <div className="flex items-center justify-between mb-7 pb-5 border-b" style={{ borderColor: "var(--lux-border-subtle)" }}>
                          <span className="text-xs uppercase tracking-[0.3em] font-semibold" style={{ color: "var(--lux-gold)" }}>
                            STATE POSTURE DETAIL
                          </span>
                          <span className="text-xs uppercase tracking-[0.2em] text-[#6fcf97] flex items-center gap-2">
                            <Circle size={8} fill="#6fcf97" /> Synchronized with Dispatch
                          </span>
                        </div>

                        <h3 className="text-2xl md:text-3xl font-light tracking-tight mb-4" style={{ color: "var(--lux-text-primary)" }}>
                          {st.title}
                        </h3>
                        <p className="text-base leading-relaxed mb-8" style={{ color: "var(--lux-text-muted)" }}>
                          {st.description}
                        </p>
                      </div>

                      <div className="p-5 md:p-6 border rounded-[4px] flex flex-col gap-4" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-surface)" }}>
                        <div className="flex items-center justify-between text-sm">
                          <span style={{ color: "var(--lux-text-muted)" }}>Deck Detection Status</span>
                          <span className="font-semibold" style={{ color: st.id === "AVAILABLE" || st.id === "COMPLETED" ? "var(--lux-text-secondary)" : "var(--lux-gold)" }}>
                            {st.id === "AVAILABLE" || st.id === "COMPLETED" ? "EMPTY PLATFORM" : "LUGGAGE CONFIRMED"}
                          </span>
                        </div>
                        <div className="flex items-center justify-between text-sm">
                          <span style={{ color: "var(--lux-text-muted)" }}>Dispatch Assignment</span>
                          <span className="font-semibold" style={{ color: st.id === "AVAILABLE" ? "var(--lux-text-muted)" : "var(--lux-green)" }}>
                            {st.id === "AVAILABLE" ? "UNASSIGNED" : "ACTIVE TASK (#REQ-804)"}
                          </span>
                        </div>
                        <div className="flex items-center justify-between text-sm">
                          <span style={{ color: "var(--lux-text-muted)" }}>Task State Logic</span>
                          <span className="font-semibold" style={{ color: "var(--lux-gold)" }}>
                            {st.badge}
                          </span>
                        </div>
                      </div>
                    </motion.div>
                  );
                })}
              </div>
            </div>

          </div>
        </div>
      </section>

      {/* ════════════════════════════════ SECTION 4 — WHAT FRONT OF HOUSE SEES ════════════════════════════════ */}
      <section className="relative z-10 min-h-screen py-24 md:py-32">
        <ThemeAwareBackground />
        <div className="relative z-10 w-full px-6 sm:px-8 md:px-12 lg:px-16 xl:px-20 max-w-[1800px] mx-auto">
          <div className="max-w-7xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 20 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.3 }}
              transition={{ duration: 0.8 }}
            >
              <Label>RECEPTION & CONCIERGE WORKFLOW</Label>
              <GoldRule />
              <h2 className="text-[clamp(2.4rem,4.5vw,4.8rem)] font-light leading-[1.06] tracking-tight mb-6" style={{ color: "var(--lux-text-primary)" }}>
                What Front of House Sees
              </h2>
              <p className="text-base md:text-lg leading-relaxed max-w-3xl mb-16" style={{ color: "var(--lux-text-muted)" }}>
                Reception and Concierge staff gain instantaneous operational visibility. Create guest luggage requests, allocate available carts, and track delivery progress—without radio chatter or manual follow-ups.
              </p>
            </motion.div>

            {/* Front of House Mockup Panel */}
            <motion.div
              initial={{ opacity: 0, y: 30 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.2 }}
              transition={{ duration: 0.8 }}
              className="border rounded-[4px] p-7 sm:p-10 backdrop-blur-xl relative overflow-hidden"
              style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-md)" }}
            >
              <div className="flex flex-col md:flex-row items-start md:items-center justify-between pb-6 mb-8 border-b gap-4" style={{ borderColor: "var(--lux-border-subtle)" }}>
                <div className="flex items-center gap-3">
                  <Building size={18} style={{ color: "var(--lux-gold)" }} />
                  <div>
                    <span className="text-xs uppercase tracking-[0.25em] font-semibold block" style={{ color: "var(--lux-text-primary)" }}>
                      RECEPTION DISPATCH TERMINAL
                    </span>
                    <span className="text-[10px] uppercase tracking-[0.15em]" style={{ color: "var(--lux-text-muted)" }}>
                      Lobby Concierge Desk • Grand Hotel
                    </span>
                  </div>
                </div>

                <div className="flex items-center gap-3">
                  <span className="px-3 py-1 text-[9px] uppercase tracking-wider font-semibold rounded-[3px] border text-[#6fcf97] border-[#6fcf97]/30 bg-[#6fcf97]/10 flex items-center gap-1.5">
                    <Circle size={6} fill="#6fcf97" /> 3 CARTS AVAILABLE
                  </span>
                </div>
              </div>

              <div className="grid grid-cols-1 lg:grid-cols-12 gap-8">
                {/* Left: Active Request Queue */}
                <div className="lg:col-span-7 flex flex-col gap-4">
                  <span className="text-[10px] uppercase tracking-[0.25em] font-semibold mb-2 block" style={{ color: "var(--lux-gold)" }}>
                    ACTIVE GUEST REQUESTS
                  </span>

                  {/* Active Request Card 1 */}
                  <div className="p-6 border rounded-[4px] flex flex-col gap-5" style={{ borderColor: "var(--lux-gold-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                    <div className="flex items-center justify-between">
                      <div className="flex items-center gap-2.5">
                        <Luggage size={18} style={{ color: "var(--lux-gold)" }} />
                        <span className="text-sm font-semibold" style={{ color: "var(--lux-text-primary)" }}>
                          REQ-804 • Suite 714 (Presidential)
                        </span>
                      </div>
                      <span className="px-3 py-1 text-[10px] uppercase tracking-wider font-semibold rounded-[3px] text-[var(--lux-gold)] border border-[var(--lux-gold-border)]">
                        IN PROGRESS
                      </span>
                    </div>

                    {/* Progress Flow */}
                    <div className="pt-4 border-t grid grid-cols-4 gap-2 text-center" style={{ borderColor: "var(--lux-border-subtle)" }}>
                      <div className="flex flex-col items-center">
                        <span className="text-[10px] uppercase tracking-wider" style={{ color: "var(--lux-text-muted)" }}>01 Received</span>
                        <Check size={14} className="text-[#6fcf97] mt-1.5" />
                      </div>
                      <div className="flex flex-col items-center">
                        <span className="text-[10px] uppercase tracking-wider" style={{ color: "var(--lux-text-muted)" }}>02 Assigned</span>
                        <span className="text-xs font-semibold text-[var(--lux-gold)] mt-1.5">CART 04</span>
                      </div>
                      <div className="flex flex-col items-center">
                        <span className="text-[10px] uppercase tracking-wider" style={{ color: "var(--lux-gold)" }}>03 In Transit</span>
                        <span className="text-xs font-semibold text-[var(--lux-gold)] mt-1.5">Floor 7</span>
                      </div>
                      <div className="flex flex-col items-center">
                        <span className="text-[10px] uppercase tracking-wider" style={{ color: "var(--lux-text-muted)" }}>04 Verification</span>
                        <span className="text-[10px] text-[var(--lux-text-muted)] mt-1.5">Pending</span>
                      </div>
                    </div>
                  </div>

                  {/* Active Request Card 2 */}
                  <div className="p-5 border rounded-[4px] flex items-center justify-between" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)" }}>
                    <div className="flex items-center gap-3">
                      <Luggage size={17} style={{ color: "var(--lux-text-muted)" }} />
                      <div>
                        <span className="text-sm font-medium block" style={{ color: "var(--lux-text-primary)" }}>
                          REQ-805 • Room 1108
                        </span>
                      </div>
                    </div>
                    <span className="px-3 py-1.5 text-[10px] uppercase tracking-wider font-semibold rounded-[3px] border" style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-muted)" }}>
                      UNASSIGNED
                    </span>
                  </div>
                </div>

                {/* Right: Available Carts & Fast Assign */}
                <div className="lg:col-span-5 flex flex-col gap-4">
                  <span className="text-[10px] uppercase tracking-[0.25em] font-semibold mb-2 block" style={{ color: "var(--lux-gold)" }}>
                    CART FLEET STATUS
                  </span>

                  <div className="space-y-3">
                    {[
                      { id: "CART 01", location: "Lobby Dock North", status: "AVAILABLE", color: "#6fcf97" },
                      { id: "CART 04", location: "Suite Tower West", status: "IN TASK (#REQ-804)", color: "var(--lux-gold)" },
                      { id: "CART 06", location: "Grand Hall Staging", status: "AVAILABLE", color: "#6fcf97" },

                    ].map((c) => (
                      <div key={c.id} className="p-4 border rounded-[4px] flex items-center justify-between" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                        <div>
                          <span className="text-sm font-semibold block" style={{ color: "var(--lux-text-primary)" }}>{c.id}</span>
                          <span className="text-xs" style={{ color: "var(--lux-text-muted)" }}>{c.location}</span>
                        </div>
                        <span className="text-[10px] uppercase tracking-wider font-semibold px-2.5 py-1 rounded-[3px]" style={{ color: c.color, backgroundColor: `${c.color}15` }}>
                          {c.status}
                        </span>
                      </div>
                    ))}
                  </div>

                  <button
                    onClick={() => router.push("/#cta")}
                    className="w-full mt-2 py-3 text-[10px] uppercase tracking-[0.3em] font-semibold rounded-[4px] border text-center transition-all duration-300 hover:bg-[var(--lux-gold)] hover:text-[var(--lux-bg)]"
                    style={{ borderColor: "var(--lux-gold-border)", color: "var(--lux-gold)", backgroundColor: "var(--lux-gold-bg)" }}
                  >
                    Quick Dispatch Demo →
                  </button>
                </div>
              </div>

            </motion.div>
          </div>
        </div>
      </section>

      {/* ════════════════════════════════ SECTION 5 — OPERATIONAL OVERSIGHT ════════════════════════════════ */}
      <section className="relative z-10 min-h-screen py-24 md:py-32">
        <ThemeAwareBackground />
        <div className="relative z-10 w-full px-6 sm:px-8 md:px-12 lg:px-16 xl:px-20 max-w-[1800px] mx-auto">
          <div className="max-w-7xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 20 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.3 }}
              transition={{ duration: 0.8 }}
            >
              <Label>HOTEL MANAGEMENT PERSPECTIVE</Label>
              <GoldRule />
              <h2 className="text-[clamp(2.4rem,4.5vw,4.8rem)] font-light leading-[1.06] tracking-tight mb-6" style={{ color: "var(--lux-text-primary)" }}>
                Operational Oversight
              </h2>
              <p className="text-base md:text-lg leading-relaxed max-w-3xl mb-16" style={{ color: "var(--lux-text-muted)" }}>
                Hotel Administrators and Operations Leadership gain property-wide operational visibility. Track cart availability across guest floors, monitor spatial distribution, and manage fleet readiness from a centralized view.
              </p>
            </motion.div>

            {/* Operations Oversight Mockup Panel */}
            <motion.div
              initial={{ opacity: 0, y: 30 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.2 }}
              transition={{ duration: 0.8 }}
              className="border rounded-[4px] p-7 sm:p-10 relative overflow-hidden"
              style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-lg)" }}
            >
              {/* Header posture */}
              <div className="flex flex-col sm:flex-row items-start sm:items-center justify-between pb-6 mb-8 border-b gap-4" style={{ borderColor: "var(--lux-border)" }}>
                <div className="flex items-center gap-3">
                  <ShieldCheck size={22} style={{ color: "var(--lux-gold)" }} />
                  <div>
                    <span className="text-sm uppercase tracking-[0.3em] font-semibold block" style={{ color: "var(--lux-text-primary)" }}>
                      PROPERTY FLEET OVERSIGHT
                    </span>
                    <span className="text-xs uppercase tracking-[0.15em]" style={{ color: "var(--lux-text-muted)" }}>
                      Grand Hotel • 12 Active Fleet Units
                    </span>
                  </div>
                </div>

                <div className="flex items-center gap-3">
                  <span className="text-xs uppercase tracking-wider" style={{ color: "var(--lux-text-muted)" }}>Fleet Posture:</span>
                  <span className="text-xs font-semibold uppercase text-[#236846]">Optimal Distribution</span>
                </div>
              </div>

              {/* Top Row: Operational State Metrics */}
              <div className="grid grid-cols-2 md:grid-cols-4 gap-6 mb-10">
                <div className="p-6 border rounded-[4px]" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                  <span className="text-xs uppercase tracking-wider block mb-2.5" style={{ color: "var(--lux-text-muted)" }}>Total Fleet Carts</span>
                  <span className="text-3xl font-light tracking-tight" style={{ color: "var(--lux-text-primary)" }}>12 Carts</span>
                </div>
                <div className="p-6 border rounded-[4px]" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                  <span className="text-xs uppercase tracking-wider block mb-2.5" style={{ color: "var(--lux-text-muted)" }}>Available / Standby</span>
                  <span className="text-3xl font-light tracking-tight text-[#6fcf97]">6 Carts</span>
                </div>
                <div className="p-6 border rounded-[4px]" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                  <span className="text-xs uppercase tracking-wider block mb-2.5" style={{ color: "var(--lux-text-muted)" }}>Active in Transit</span>
                  <span className="text-3xl font-light tracking-tight" style={{ color: "var(--lux-gold)" }}>5 Carts</span>
                </div>
                <div className="p-6 border rounded-[4px]" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
                  <span className="text-xs uppercase tracking-wider block mb-2.5" style={{ color: "var(--lux-text-muted)" }}>Offline / Maintenance</span>
                  <span className="text-3xl font-light tracking-tight" style={{ color: "var(--lux-text-muted)" }}>1 Cart</span>
                </div>
              </div>



            </motion.div>
          </div>
        </div>
      </section>

      {/* ════════════════════════════════ SECTION 6 — CLOSING / CALL TO ACTION ════════════════════════════════ */}
      <section className="relative z-10 py-24 md:py-32 border-t" style={{ borderColor: "var(--lux-border)" }}>
        <ThemeAwareBackground />
        <div className="relative z-10 w-full px-6 sm:px-8 md:px-12 lg:px-16 xl:px-20 max-w-[1800px] mx-auto text-center">
          <div className="max-w-4xl mx-auto flex flex-col items-center">
            <Label>SYSTEM HARMONY</Label>
            <GoldRule />

            <h2 className="text-[clamp(2.2rem,4.5vw,4.4rem)] font-light leading-[1.08] tracking-tight mb-8">
              A smarter cart. A clearer request.
              <br />
              <span style={{ color: "var(--lux-gold)" }}>A more visible operation.</span>
            </h2>

            <p className="text-base md:text-lg leading-relaxed max-w-2xl mb-12" style={{ color: "var(--lux-text-muted)" }}>
              PackCheck bridges physical hotel hardware with luxury hospitality intelligence. Experience how continuous operational visibility elevates guest service and fleet performance.
            </p>

            <div className="flex flex-wrap items-center justify-center gap-6">
              <Link
                href="/#cta"
                className="px-10 py-4 text-[10px] uppercase tracking-[0.35em] font-semibold transition-all duration-300 rounded-[4px] hover:bg-[var(--lux-gold)] hover:text-[var(--lux-bg)]"
                style={{ border: "1px solid var(--lux-gold-border)", color: "var(--lux-gold)", backgroundColor: "var(--lux-gold-bg)" }}
              >
                Schedule Property Demo
              </Link>
              <button
                onClick={() => router.push("/about")}
                className="px-10 py-4 text-[10px] uppercase tracking-[0.35em] font-semibold transition-all duration-300 rounded-[4px] border hover:opacity-85"
                style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-secondary)", backgroundColor: "var(--lux-bg-card)" }}
              >
                Read Our Philosophy
              </button>
            </div>
          </div>
        </div>
      </section>
    </main>
  );
}
