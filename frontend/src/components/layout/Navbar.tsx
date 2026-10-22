"use client";

import { useState, useEffect } from "react";
import Link from "next/link";
import { usePathname, useRouter } from "next/navigation";
import { useAuth } from "@/context/AuthContext";
import { useAppTheme } from "@/context/ThemeContext";
import AuthModal from "@/components/AuthModal";
import ThemeToggle from "@/components/ThemeToggle";
import { motion, AnimatePresence } from "framer-motion";
import { Menu, X } from "lucide-react";
import { cn } from "@/lib/utils";

import PackCheckBrand from "@/components/layout/PackCheckBrand";

/* ═══════════════════════════════════════════════════════════════════════
   PACKCHECK NAVBAR — Luxury Glassmorphism Header
   ═══════════════════════════════════════════════════════════════════════ */
export default function Navbar() {
  const pathname = usePathname();
  const router = useRouter();
  const { isAuthenticated, isAuthOpen, setIsAuthOpen } = useAuth();
  const { isDark } = useAppTheme();
  const [isMobileMenuOpen, setIsMobileMenuOpen] = useState(false);

  useEffect(() => {
    // eslint-disable-next-line react-hooks/set-state-in-effect
    setIsMobileMenuOpen(false);
  }, [pathname]);

  if (isAuthenticated) return null;

  const navItems = [
    { label: "HOME", path: "/" },
    { label: "CARTS", path: "/carts" },
    { label: "ABOUT", path: "/about" },
  ];

  const handleNavClick = (e: React.MouseEvent, item: typeof navItems[0]) => {
    if (item.path.startsWith("/#")) {
      e.preventDefault();
      const id = item.path.replace("/#", "");
      if (pathname === "/") {
        document.getElementById(id)?.scrollIntoView({ behavior: "smooth" });
      } else {
        router.push(item.path);
      }
    }
  };

  const isActive = (path: string) => {
    if (path === "/") return pathname === "/";
    if (path.startsWith("/#")) return false;
    return pathname === path;
  };

  return (
    <>
      <header
        className="fixed top-0 left-0 w-full z-50 h-16 md:h-[72px] transition-all duration-300"
        style={{
          backgroundColor: isDark ? "rgba(10, 8, 6, 0.82)" : "rgba(250, 248, 245, 0.88)",
          borderBottom: isDark
            ? "1px solid rgba(212, 175, 55, 0.15)"
            : "1px solid rgba(212, 175, 55, 0.20)",
          boxShadow: isDark
            ? "0 4px 30px rgba(0, 0, 0, 0.4), inset 0 1px 0 rgba(212, 175, 55, 0.08)"
            : "0 4px 24px rgba(0, 0, 0, 0.04), inset 0 1px 0 rgba(212, 175, 55, 0.15)",
          backdropFilter: "blur(12px)",
          WebkitBackdropFilter: "blur(12px)",
        }}
      >
        {/* Bottom hairline gold accent */}
        <div
          className="absolute bottom-0 left-[5%] right-[5%] h-[1px] pointer-events-none"
          style={{
            background: "linear-gradient(90deg, transparent, var(--lux-gold) 30%, var(--lux-gold) 70%, transparent)",
            opacity: isDark ? 0.25 : 0.35,
          }}
        />

        <div className="relative w-full h-full">

          {/* ── FAR LEFT — PackCheck Brand Lockup ── */}
          <div className="absolute left-[1rem] sm:left-[1.5rem] md:left-[2rem] lg:left-[2.5rem] top-0 h-full flex items-center">
            <PackCheckBrand />
          </div>

          {/* ── FAR RIGHT — Navigation + ThemeToggle + Login ── */}
          <div className="absolute right-0 top-0 h-full hidden md:flex items-center px-6 md:px-10 lg:px-12 gap-5 lg:gap-7">
            {/* Navigation links */}
            <nav className="flex items-center gap-5 lg:gap-7">
              {navItems.map((item) => {
                const active = isActive(item.path);
                return (
                  <div key={item.label} className="relative py-1">
                    <Link
                      href={item.path}
                      onClick={(e) => handleNavClick(e, item)}
                      className={cn(
                        "block text-[10px] lg:text-[11px] uppercase tracking-[0.32em] font-medium transition-all duration-200 py-0.5",
                      )}
                      style={{
                        color: active
                          ? "var(--lux-gold)"
                          : isDark
                            ? "rgba(240, 235, 225, 0.75)"
                            : "rgba(20, 18, 15, 0.75)",
                        fontWeight: active ? 600 : 500,
                      }}
                    >
                      {item.label}
                    </Link>
                    {active && (
                      <motion.div
                        layoutId="navActiveBar"
                        className="absolute bottom-0 left-0 right-0 h-[1.5px]"
                        style={{ backgroundColor: "var(--lux-gold)" }}
                        transition={{ type: "spring", stiffness: 480, damping: 36 }}
                      />
                    )}
                  </div>
                );
              })}
            </nav>

            {/* Vertical rule */}
            <div
              className="h-[14px] w-[1px] shrink-0"
              style={{
                backgroundColor: isDark ? "rgba(212,175,55,0.25)" : "rgba(0,0,0,0.15)",
              }}
            />

            {/* Theme Toggle */}
            <ThemeToggle />

            {/* Login */}
            <button
              onClick={() => setIsAuthOpen(true)}
              className="text-[10px] lg:text-[11px] uppercase tracking-[0.32em] font-medium transition-all duration-200 cursor-pointer hover:opacity-100"
              style={{
                color: isDark ? "rgba(240, 235, 225, 0.85)" : "rgba(20, 18, 15, 0.85)",
              }}
            >
              Login
            </button>
          </div>

          {/* ── MOBILE Controls ── */}
          <div className="md:hidden absolute right-0 top-0 h-full flex items-center px-4 gap-3">
            <ThemeToggle />

            <button
              onClick={() => setIsMobileMenuOpen((v) => !v)}
              className="p-1 transition-colors"
              aria-label="Toggle navigation"
              style={{ color: "var(--lux-gold)" }}
            >
              {isMobileMenuOpen ? <X size={20} /> : <Menu size={20} />}
            </button>
          </div>
        </div >

        {/* ── MOBILE DRAWER ── */}
        <AnimatePresence>
          {
            isMobileMenuOpen && (
              <motion.div
                key="mobile-drawer"
                initial={{ opacity: 0, height: 0 }}
                animate={{ opacity: 1, height: "auto" }}
                exit={{ opacity: 0, height: 0 }}
                transition={{ duration: 0.28, ease: [0.16, 1, 0.3, 1] }}
                className="md:hidden absolute top-full left-0 w-full overflow-hidden backdrop-blur-lg"
                style={{
                  backgroundColor: isDark ? "rgba(10, 8, 6, 0.95)" : "rgba(250, 248, 245, 0.95)",
                  borderBottom: isDark ? "1px solid rgba(212,175,55,0.2)" : "1px solid rgba(212,175,55,0.2)",
                }}
              >
                <div className="flex flex-col px-6 pt-5 pb-7 gap-5">
                  {navItems.map((item) => {
                    const active = isActive(item.path);
                    return (
                      <Link
                        key={item.label}
                        href={item.path}
                        onClick={(e) => {
                          handleNavClick(e, item);
                          setIsMobileMenuOpen(false);
                        }}
                        className="text-[11px] uppercase tracking-[0.35em] font-medium py-0.5 transition-all"
                        style={{
                          color: active
                            ? "var(--lux-gold)"
                            : isDark
                              ? "rgba(240, 235, 225, 0.8)"
                              : "rgba(20, 18, 15, 0.8)",
                        }}
                      >
                        {item.label}
                      </Link>
                    );
                  })}
                  <div
                    className="h-px"
                    style={{
                      backgroundColor: isDark ? "rgba(212,175,55,0.2)" : "rgba(0,0,0,0.1)",
                    }}
                  />
                  <button
                    onClick={() => {
                      setIsMobileMenuOpen(false);
                      setIsAuthOpen(true);
                    }}
                    className="text-left text-[11px] uppercase tracking-[0.35em] font-medium transition-all"
                    style={{
                      color: isDark ? "rgba(240, 235, 225, 0.8)" : "rgba(20, 18, 15, 0.8)",
                    }}
                  >
                    Login
                  </button>
                </div>
              </motion.div>
            )
          }
        </AnimatePresence >
      </header >

      <AuthModal isOpen={isAuthOpen} onClose={() => setIsAuthOpen(false)} />
    </>
  );
}