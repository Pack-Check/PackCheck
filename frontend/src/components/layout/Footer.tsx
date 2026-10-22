"use client";

import { useAuth } from "@/context/AuthContext";
import { usePathname, useRouter } from "next/navigation";

export default function Footer() {
  const { setIsAuthOpen, isAuthenticated } = useAuth();
  const pathname = usePathname();
  const router = useRouter();

  if (isAuthenticated) return null;

  const handleRequestDemo = (e: React.MouseEvent) => {
    e.preventDefault();
    if (pathname === "/") {
      document.getElementById("cta")?.scrollIntoView({ behavior: "smooth" });
    } else {
      router.push("/#cta");
    }
  };

  const handleAccessPortal = (e: React.MouseEvent) => {
    e.preventDefault();
    setIsAuthOpen(true);
  };

  return (
    <footer className="border-t py-12 relative z-10" style={{ backgroundColor: "var(--lux-bg)", borderColor: "var(--lux-border)" }}>
      <div className="w-full px-8 md:px-12 lg:px-16 xl:px-20 flex flex-col justify-between">
        <div className="flex flex-col md:flex-row justify-between items-start gap-10 mb-16">
          {/* Brand */}
          <div>
            <div className="flex items-center gap-3 mb-4">
              <div className="w-1 h-5" style={{ backgroundColor: "var(--lux-gold)" }} />
              <span className="text-xs uppercase tracking-[0.45em] font-medium" style={{ color: "var(--lux-text-primary)" }}>Pack‑Check</span>
            </div>
            <p className="text-sm leading-relaxed max-w-xs" style={{ color: "var(--lux-text-muted)" }}>
              Operational intelligence platform for luxury hospitality.
              Built for properties that demand accountability.
            </p>
          </div>

          {/* Links */}
          <div className="grid grid-cols-2 sm:grid-cols-3 gap-x-16 gap-y-4">
            <div>
              <p className="text-[10px] uppercase tracking-[0.4em] mb-4" style={{ color: "var(--lux-gold)", opacity: 0.55 }}>Platform</p>
              <ul className="space-y-3">
                {[
                  { href: "/carts", label: "Smart Carts" },
                  { href: "/carts", label: "LED Operations" },
                  { href: "/carts", label: "Vision Audit" },
                  { href: "/carts", label: "System Intelligence" },
                ].map(item => (
                  <li key={item.label}>
                    <a href={item.href} className="text-[11px] uppercase tracking-[0.2em] transition-colors duration-300 hover:opacity-80" style={{ color: "var(--lux-text-muted)" }}>
                      {item.label}
                    </a>
                  </li>
                ))}
              </ul>
            </div>

            <div>
              <p className="text-[10px] uppercase tracking-[0.4em] mb-4" style={{ color: "var(--lux-gold)", opacity: 0.55 }}>Company</p>
              <ul className="space-y-3">
                {[
                  { href: "/about", label: "About Us" },
                  { href: "/about", label: "Philosophy" },
                  { href: "/about", label: "Hospitality Focus" },
                ].map(item => (
                  <li key={item.label}>
                    <a href={item.href} className="text-[11px] uppercase tracking-[0.2em] transition-colors duration-300 hover:opacity-80" style={{ color: "var(--lux-text-muted)" }}>
                      {item.label}
                    </a>
                  </li>
                ))}
              </ul>
            </div>

            <div>
              <p className="text-[10px] uppercase tracking-[0.4em] mb-4" style={{ color: "var(--lux-gold)", opacity: 0.55 }}>Enterprise</p>
              <ul className="space-y-3">
                <li>
                  <a href="#" onClick={handleRequestDemo} className="text-[11px] uppercase tracking-[0.2em] transition-colors duration-300 hover:opacity-80" style={{ color: "var(--lux-text-muted)" }}>
                    Request Demo
                  </a>
                </li>
                <li>
                  <a href="#" onClick={handleAccessPortal} className="text-[11px] uppercase tracking-[0.2em] transition-colors duration-300 hover:opacity-80" style={{ color: "var(--lux-text-muted)" }}>
                    Access Portal
                  </a>
                </li>
                <li>
                  <span className="text-[11px] uppercase tracking-[0.2em] select-none" style={{ color: "var(--lux-text-faint)" }}>
                    Support (24/7)
                  </span>
                </li>
              </ul>
            </div>
          </div>
        </div>

        {/* Bottom bar */}
        <div className="pt-8 border-t flex flex-col sm:flex-row items-center justify-between gap-4" style={{ borderColor: "var(--lux-border-subtle)" }}>
          <span className="text-[10px] uppercase tracking-[0.3em]" style={{ color: "var(--lux-text-faint)" }}>
            © {new Date().getFullYear()} Pack-Check. Operational Intelligence for Luxury Hospitality.
          </span>
          <div className="flex gap-8">
            {["Privacy", "Terms", "Security"].map((item) => (
              <a key={item} href="#" className="text-[10px] uppercase tracking-[0.25em] transition-colors hover:opacity-70" style={{ color: "var(--lux-text-faint)" }}>
                {item}
              </a>
            ))}
          </div>
        </div>
      </div>
    </footer>
  );
}