"use client";
import { useEffect, useState } from "react";
import { motion } from "framer-motion";
import Lenis from "lenis";
import { useAuth } from "@/context/AuthContext";
import HotelOpsWorkspace from "@/components/HotelOpsWorkspace";
import { HeroBackground } from "@/components/backgrounds";
import { Label, GoldRule } from "@/features/marketing/components";
import PrecisionSensingSection from "@/components/PrecisionSensingSection";
import ThemeAwareBackground from "@/components/backgrounds/ThemeAwareBackground";
import Link from "next/link";

/* ─── Main ───────────────────────────────────────────────────── */
export default function Home() {
  const { isAuthenticated, setIsAuthOpen } = useAuth();
  const [activeSection, setActiveSection] = useState<string>("hero");

  // ALL hooks must run unconditionally before any early return.
  // Guard the Lenis side-effect with isAuthenticated so we don't
  // spin up the scroll engine inside the workspace.
  useEffect(() => {
    if (isAuthenticated) return;

    // Initialize Lenis smooth scroll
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

    // Track active section on scroll
    const sections = ["hero", "tof", "teaser", "cta"];
    const handleScroll = () => {
      const scrollPos = window.scrollY + window.innerHeight * 0.45;
      for (const section of sections) {
        const el = document.getElementById(section);
        if (el) {
          const top = el.offsetTop;
          const height = el.offsetHeight;
          if (scrollPos >= top && scrollPos < top + height) {
            setActiveSection(section);
            break;
          }
        }
      }
    };

    window.addEventListener("scroll", handleScroll, { passive: true });
    handleScroll();

    return () => {
      window.lenis = null;
      lenis.destroy();
      cancelAnimationFrame(rafId);
      window.removeEventListener("scroll", handleScroll);
    };
  }, [isAuthenticated]);

  // Now safe to return early — all hooks have already been called above.
  if (isAuthenticated) {
    return <HotelOpsWorkspace />;
  }

  return (
    <main
      className="relative min-h-screen overflow-x-hidden pt-16 md:pt-[72px]"
      style={{ backgroundColor: "var(--lux-bg)", color: "var(--lux-text-primary)", fontFeatureSettings: '"ss01" 1, "kern" 1' }}
    >

      {/* ═══════════════════════════════════ HERO ════════════════════════════════════ */}
      <section
        id="hero"
        className="h-[calc(100vh-4rem)] md:h-[calc(100vh-4.5rem)] min-h-[560px] w-full relative overflow-hidden flex items-center transition-all duration-500"
      >
        <HeroBackground />

        {/* ── Full-viewport hero grid — 38/62 split (text/cart) ─────── */}
        <div className="relative z-10 w-full h-full grid grid-cols-1 lg:grid-cols-[38%_62%] items-center gap-0">

          {/* LEFT — Typography column */}
          <div className="flex flex-col justify-center px-8 md:px-16 lg:px-24 pr-8 lg:pr-10">
            <motion.p
              initial={{ opacity: 0, y: 16 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.8, ease: [0.25, 0.46, 0.45, 0.94] }}
              className="uppercase tracking-[0.55em] text-[11px] mb-7 font-medium"
              style={{ color: "var(--lux-gold)" }}
            >
              Luxury Hospitality Operations
            </motion.p>

            {/* Headline — bold dark + gold tagline */}
            <motion.h1
              initial={{ opacity: 0, y: 20 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.9, delay: 0.1, ease: [0.25, 0.46, 0.45, 0.94] }}
              className="text-[clamp(2.5rem,4.8vw,4.8rem)] font-semibold leading-[1.08] tracking-tight"
              style={{ color: "var(--lux-text-primary)" }}
            >
              Operational
              <br />
              Intelligence
              <br />
              <span className="font-light text-[var(--lux-gold)]">
                for Luxury Hospitality
              </span>
            </motion.h1>

            {/* Supporting copy */}
            <motion.p
              initial={{ opacity: 0, y: 16 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.8, delay: 0.25, ease: [0.25, 0.46, 0.45, 0.94] }}
              className="text-base md:text-lg mt-8 leading-relaxed max-w-md"
              style={{ color: "var(--lux-text-muted)" }}
            >
              Know where every cart is. Verify every service delivery.
              Automate the record. No manual logs. No uncertainty.
            </motion.p>

            <motion.div
              initial={{ opacity: 0, y: 12 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.7, delay: 0.4, ease: [0.25, 0.46, 0.45, 0.94] }}
              className="flex items-center gap-7 mt-10 pointer-events-auto"
            >
              <button
                id="hero-request-demo"
                onClick={() => document.getElementById("cta")?.scrollIntoView({ behavior: "smooth" })}
                className="px-8 py-4 text-[11px] uppercase tracking-[0.35em] font-semibold transition-all duration-300 cursor-pointer rounded-[4px] border-0"
                style={{ backgroundColor: "var(--lux-gold)", color: "#ffffff" }}
              >
                Request a Demonstration   →
              </button>
              <button
                id="hero-see-outcomes"
                onClick={() => document.getElementById("teaser")?.scrollIntoView({ behavior: "smooth" })}
                className="text-[11px] uppercase tracking-[0.35em] flex items-center gap-2.5 cursor-pointer transition-colors duration-300 group"
                style={{ color: "var(--lux-text-primary)" }}
              >
                <span className="group-hover:text-[var(--lux-gold)] transition-colors duration-300">Explore Platform</span>
                <span className="text-base transform group-hover:translate-x-1 transition-transform duration-300" style={{ color: "var(--lux-gold)" }}>→</span>
              </button>
            </motion.div>

            {/* Positioning statement with frame lines */}
            <motion.div
              initial={{ opacity: 0 }}
              animate={{ opacity: 1 }}
              transition={{ duration: 1, delay: 0.65 }}
              className="mt-12 flex items-center gap-4 text-[9px] uppercase tracking-[0.35em] opacity-70"
              style={{ color: "var(--lux-gold)" }}
            >
              <div className="w-12 h-[1px] opacity-40" style={{ backgroundColor: "var(--lux-gold)" }} />
              <span>Built for five-star &amp; luxury hotel operations</span>
              <div className="w-12 h-[1px] opacity-40" style={{ backgroundColor: "var(--lux-gold)" }} />
            </motion.div>
          </div>

          {/* RIGHT — Cart image — premium luxury hero dominance */}
          <div className="hidden lg:flex relative h-full items-end justify-end pointer-events-none">

            {/* Cart PNG — backgroundless luggage cart, wheels grounded on floor.
                Premium luxury scaling for world-class hero section:
                - width: 32vw — dominant visual within 28-32% target
                - height: 100vh — cart occupies ~72–78% of hero height
                - bottom: 2% — wheels naturally grounded with luxury breathing room
                - right: 1.5vw — subtle edge margin for premium feel
                - transform-origin: bottom center for grounded scaling */}
            <div
              className="absolute"
              style={{
                bottom: "-3%",
                right: "5vw",
                width: "1300px",
                maxWidth: "none",
                minWidth: "0",
                height: "1650px",
                transformOrigin: "bottom center",
              }}
            >
              <img
                src="/images/luggage_cart3.png"
                alt="Pack-Check luxury luggage cart"
                className="w-full h-full object-contain"
                style={{
                  objectPosition: "center bottom",
                  filter: "drop-shadow(0 12px 32px rgba(0,0,0,0.20))",
                }}
              />
            </div>
          </div>
        </div>

        {/* ── Feature icons row — full width at hero bottom ── */}
        <motion.div
          initial={{ opacity: 0, y: 15 }}
          animate={{ opacity: 1, y: 0 }}
          transition={{ duration: 0.8, delay: 0.8 }}
          className="absolute bottom-16 left-[5%] z-20 flex flex-row items-start justify-start gap-16"
        >
          {[
            { label: ["Smart", "Tracking"], icon: "M9 12l2 2 4-4m5.618-4.016A11.955 11.955 0 0112 2.944a11.955 11.955 0 01-8.618 3.04A12.02 12.02 0 003 9c0 5.591 3.824 10.29 9 11.622 5.176-1.332 9-6.03 9-11.622 0-1.042-.133-2.052-.382-3.016z" },
            { label: ["Secure", "Operations"], icon: "M12 15v2m-6 4h12a2 2 0 002-2v-6a2 2 0 00-2-2H6a2 2 0 00-2 2v6a2 2 0 002 2zm10-10V7a4 4 0 00-8 0v4h8z" },
            { label: ["High", "Accuracy"], icon: "M9 12l2 2 4-4M7.835 4.697a3.42 3.42 0 001.946-.806 3.42 3.42 0 014.438 0 3.42 3.42 0 001.946.806 3.42 3.42 0 013.138 3.138 3.42 3.42 0 00.806 1.946 3.42 3.42 0 010 4.438 3.42 3.42 0 00-.806 1.946 3.42 3.42 0 01-3.138 3.138 3.42 3.42 0 00-1.946.806 3.42 3.42 0 01-4.438 0 3.42 3.42 0 00-1.946-.806 3.42 3.42 0 01-3.138-3.138z" },
            { label: ["Bespoke", "Insights"], icon: "M9 19v-6a2 2 0 00-2-2H5a2 2 0 00-2 2v6a2 2 0 002 2h2a2 2 0 002-2zm0 0V9a2 2 0 012-2h2a2 2 0 012 2v10m-6 0a2 2 0 002 2h2a2 2 0 002-2m0 0V5a2 2 0 012-2h2a2 2 0 012 2v14a2 2 0 01-2 2h-2a2 2 0 01-2-2z" }
          ].map((item, idx) => (
            <div key={idx} className="flex flex-col items-center text-center gap-2.5 group">
              <svg className="w-6 h-6 text-[var(--lux-gold)] opacity-80 group-hover:opacity-100 transition-opacity duration-300" fill="none" stroke="currentColor" strokeWidth="1.5" viewBox="0 0 24 24">
                <path strokeLinecap="round" strokeLinejoin="round" d={item.icon} />
              </svg>
              <div className="flex flex-col items-center leading-normal">
                <span className="text-[9px] uppercase tracking-[0.25em] font-medium text-[var(--lux-text-secondary)] group-hover:text-[var(--lux-text-primary)] transition-colors duration-300">
                  {item.label[0]}
                </span>
                <span className="text-[9px] uppercase tracking-[0.25em] font-medium text-[var(--lux-text-secondary)] group-hover:text-[var(--lux-text-primary)] transition-colors duration-300">
                  {item.label[1]}
                </span>
              </div>
            </div>
          ))}
        </motion.div>

        {/* Scroll indicator */}
        <div
          onClick={() => document.getElementById("teaser")?.scrollIntoView({ behavior: "smooth" })}
          className="absolute bottom-8 left-1/2 -translate-x-1/2 flex flex-col items-center gap-2 cursor-pointer group pointer-events-auto z-20"
        >
          <div className="w-[18px] h-[30px] rounded-full border border-[var(--lux-text-faint)] flex justify-center p-1 opacity-50 group-hover:opacity-90 group-hover:border-[var(--lux-gold)] transition-all duration-300">
            <motion.div
              animate={{
                y: [0, 8, 0],
              }}
              transition={{
                duration: 1.5,
                repeat: Infinity,
                ease: "easeInOut",
              }}
              className="w-1 h-1.5 rounded-full bg-[var(--lux-gold)]"
            />
          </div>
          <span className="text-[8px] uppercase tracking-[0.4em] transition-colors duration-500 text-[var(--lux-text-faint)] group-hover:text-[var(--lux-gold)]">Scroll</span>
        </div>
      </section>

      {/* ════════════════════════════════ PRECISION SENSING ════════════════════════════════ */}
      <PrecisionSensingSection />

      {/* ════════════════════════════════ HOW IT WORKS TEASER ════════════════════════════════ */}
      <section id="teaser" className="relative z-10 min-h-screen w-full overflow-hidden flex items-center py-24 md:py-32 border-t" style={{ borderColor: "var(--lux-border)" }}>
        <ThemeAwareBackground darkFilter="brightness(1.8)" />
        <div className="relative z-10 w-full px-8 md:px-12 lg:px-16 xl:px-20">
          <div className="max-w-4xl mx-auto text-center">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8 }}
              className="flex flex-col items-center mb-16"
            >
              <Label>How It Works</Label>
              <GoldRule />
              <h2 className="text-[clamp(2.4rem,4.2vw,3.8rem)] font-light leading-[1.08] tracking-tight mb-6" style={{ color: "var(--lux-text-primary)" }}>
                From request to verified delivery — in five precise steps.
              </h2>
              <p className="text-base md:text-lg lg:text-xl leading-relaxed mb-10 max-w-2xl" style={{ color: "var(--lux-text-muted)" }}>
                PackCheck orchestrates every stage of luggage and service cart operations with real-time telemetry, on-cart verification, and automated compliance logging.
              </p>
              <Link
                href="/carts"
                className="inline-flex items-center gap-3 px-10 py-4 text-xs uppercase tracking-[0.35em] font-semibold transition-all duration-300 rounded-[4px] border hover:opacity-85"
                style={{ borderColor: "var(--lux-gold-border)", color: "var(--lux-gold)", backgroundColor: "var(--lux-gold-bg)", boxShadow: "var(--lux-shadow-sm)" }}
              >
                See the PackCheck System
                <span style={{ color: "var(--lux-gold)" }}>→</span>
              </Link>
            </motion.div>

            {/* Mini step preview */}
            <div className="grid grid-cols-1 md:grid-cols-5 gap-8 pt-12 border-t" style={{ borderColor: "var(--lux-border)" }}>
              {[
                { num: "01", title: "Request" },
                { num: "02", title: "Dispatch" },
                { num: "03", title: "Transit" },
                { num: "04", title: "Verify" },
                { num: "05", title: "Reset" },
              ].map((step, idx) => (
                <div key={step.num} className="flex flex-col items-center text-center py-3">
                  <motion.div
                    initial={{ opacity: 0, y: 10 }}
                    whileInView={{ opacity: 1, y: 0 }}
                    viewport={{ once: true, amount: 0.3 }}
                    transition={{ duration: 0.6, delay: 0.1 + idx * 0.08 }}
                  >
                    <span className="text-xs uppercase tracking-[0.35em] font-bold mb-3 block" style={{ color: "var(--lux-gold)" }}>
                      {step.num}
                    </span>
                    <span className="text-sm font-medium" style={{ color: "var(--lux-text-primary)" }}>{step.title}</span>
                  </motion.div>
                </div>
              ))}
            </div>
          </div>
        </div>
      </section>

      {/* ════════════════════════════════ EXCLUSIVE ACCESS (CLOSING CTA) ════════════════════════════════ */}
      <section
        id="cta"
        className="relative z-10 w-full overflow-hidden flex flex-col items-center justify-center py-32 md:py-44 border-t"
        style={{ borderColor: "var(--lux-border)" }}
      >
        <ThemeAwareBackground darkFilter="brightness(1.8)" />

        {/* Ambient hairline gold accent — centered radial */}
        <div
          className="absolute left-1/2 top-1/2 -translate-x-1/2 -translate-y-1/2 w-[600px] h-[600px] rounded-full z-0 pointer-events-none"
          style={{
            background: "radial-gradient(ellipse at center, var(--lux-gold-bg) 0%, transparent 70%)",
            opacity: 0.6,
          }}
        />

        <div className="relative z-10 w-full px-6 sm:px-8 md:px-12 lg:px-16 max-w-3xl mx-auto flex flex-col items-center text-center">
          <motion.div
            initial={{ opacity: 0, y: 24 }}
            whileInView={{ opacity: 1, y: 0 }}
            viewport={{ once: true, amount: 0.4 }}
            transition={{ duration: 0.9, ease: [0.16, 1, 0.3, 1] }}
            className="flex flex-col items-center w-full"
          >
            <Label>EXCLUSIVE ACCESS</Label>
            <GoldRule />

            <h2
              className="text-[clamp(2.8rem,5.5vw,5.5rem)] font-light leading-[1.04] tracking-tight mb-8"
              style={{ color: "var(--lux-text-primary)" }}
            >
              Request a Demonstration
            </h2>

            <p
              className="text-base md:text-xl lg:text-2xl leading-relaxed mb-14 max-w-xl mx-auto font-light"
              style={{ color: "var(--lux-text-muted)" }}
            >
              A private, customised demonstration for your property. We work directly with General Managers and Operations Directors to map Pack-Check to your specific operational context.
            </p>

            <motion.div
              initial={{ opacity: 0, y: 12 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.6, delay: 0.2 }}
              className="flex flex-col items-center gap-6 pointer-events-auto"
            >
              <button
                id="cta-request-demo"
                onClick={() => window.location.href = "mailto:demo@packcheck.com?subject=PackCheck Private Demonstration Request"}
                className="group relative px-12 py-5 text-xs sm:text-[13px] uppercase tracking-[0.4em] font-bold transition-all duration-300 overflow-hidden cursor-pointer rounded-[4px]"
                style={{
                  backgroundColor: "var(--lux-gold)",
                  color: "var(--lux-bg)",
                  boxShadow: "var(--lux-shadow-gold)",
                }}
              >
                <span className="relative z-10 flex items-center gap-3">
                  Schedule a Private Demonstration
                  <span className="transition-transform duration-300 group-hover:translate-x-1">→</span>
                </span>
                <div
                  className="absolute inset-0 opacity-0 group-hover:opacity-20 transition-opacity duration-300"
                  style={{
                    background: "linear-gradient(to right, transparent, rgba(255,255,255,0.4), transparent)",
                  }}
                />
              </button>

              <div className="flex items-center justify-center gap-4 mt-2">
                <div className="w-8 h-px" style={{ backgroundColor: "var(--lux-gold)", opacity: 0.45 }} />
                <span
                  className="text-xs uppercase tracking-[0.35em] font-medium"
                  style={{ color: "var(--lux-text-muted)" }}
                >
                  Available exclusively for five-star &amp; luxury properties
                </span>
                <div className="w-8 h-px" style={{ backgroundColor: "var(--lux-gold)", opacity: 0.45 }} />
              </div>
            </motion.div>
          </motion.div>
        </div>
      </section>

    </main>
  );
}
