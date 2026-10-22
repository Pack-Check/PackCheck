"use client";

import { motion } from "framer-motion";
import { Check, Luggage, ArrowRight, ShieldCheck, RefreshCw, Circle } from "lucide-react";
import ThemeAwareBackground from "@/components/backgrounds/ThemeAwareBackground";
import { Label, GoldRule } from "@/features/marketing/components";

export default function PrecisionSensingSection() {
  const sensingSteps = [
    {
      step: "01",
      title: "LUGGAGE PRESENT",
      subtitle: "Deck Occupancy Recognized",
      desc: "PackCheck detects when luggage is placed onto the platform, instantly associating physical occupancy with active guest operations.",
      badge: "OCCUPIED",
      icon: Luggage,
      statusColor: "var(--lux-gold)",
    },
    {
      step: "02",
      title: "TASK ACTIVE",
      subtitle: "Synchronized Transit",
      desc: "The cart maintains task awareness throughout transit across corridors and elevator lifts without requiring manual staff check-ins.",
      badge: "IN TRANSIT",
      icon: RefreshCw,
      statusColor: "var(--lux-gold)",
    },
    {
      step: "03",
      title: "LUGGAGE REMOVED",
      subtitle: "Platform Clearance Detected",
      desc: "As luggage is unloaded at the guest suite door, optical sensing observes the return to a clear platform baseline.",
      badge: "REMOVAL DETECTED",
      icon: Circle,
      statusColor: "var(--lux-gold)",
    },
    {
      step: "04",
      title: "VERIFIED COMPLETION",
      subtitle: "Task Posture Confirmed",
      desc: "Sustained deck emptiness confirms complete delivery, automatically closing the service task and returning the cart to standby.",
      badge: "VERIFIED",
      icon: ShieldCheck,
      statusColor: "var(--lux-green)",
    },
  ];

  return (
    <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-24 md:py-32">
      <ThemeAwareBackground darkFilter="brightness(1.5)" />

      <div className="relative z-10 w-full px-6 sm:px-8 md:px-12 lg:px-16 xl:px-20 max-w-[1800px] mx-auto">
        <div className="max-w-5xl mx-auto text-center flex flex-col items-center mb-16 md:mb-20">
          <Label>PRECISION SENSING</Label>
          <GoldRule />

          <h2 className="text-[clamp(2.4rem,4.8vw,4.8rem)] font-light leading-[1.08] tracking-tight mb-6" style={{ color: "var(--lux-text-primary)" }}>
            Luggage, detected.
          </h2>

          <p className="text-base md:text-lg leading-relaxed max-w-2xl" style={{ color: "var(--lux-text-muted)" }}>
            PackCheck recognizes platform occupancy in real time, synchronizing physical luggage movement directly with hotel dispatch from pickup to room delivery.
          </p>
        </div>

        {/* Simplified 4-Stage Product Sequence */}
        <div className="max-w-6xl mx-auto grid grid-cols-1 md:grid-cols-2 lg:grid-cols-4 gap-6 md:gap-8 relative">
          {sensingSteps.map((item, idx) => {
            const Icon = item.icon;
            return (
              <motion.div
                key={item.step}
                initial={{ opacity: 0, y: 24 }}
                whileInView={{ opacity: 1, y: 0 }}
                viewport={{ once: true, amount: 0.2 }}
                transition={{ duration: 0.7, delay: idx * 0.1, ease: [0.16, 1, 0.3, 1] }}
                className="p-7 sm:p-8 border rounded-[4px] flex flex-col justify-between relative transition-all duration-300 group hover:border-[var(--lux-gold-border)]"
                style={{
                  borderColor: "var(--lux-border)",
                  backgroundColor: "var(--lux-bg-card)",
                  boxShadow: "var(--lux-shadow-md)"
                }}
              >
                <div>
                  <div className="flex items-center justify-between mb-6 pb-4 border-b" style={{ borderColor: "var(--lux-border-subtle)" }}>
                    <span className="text-xs uppercase tracking-[0.25em] font-bold" style={{ color: "var(--lux-gold)" }}>
                      {item.step}
                    </span>
                    <span
                      className="px-3 py-1 text-[10px] uppercase tracking-wider font-semibold rounded-[3px] border"
                      style={{
                        color: item.statusColor,
                        borderColor: `${item.statusColor}40`,
                        backgroundColor: `${item.statusColor}14`,
                      }}
                    >
                      {item.badge}
                    </span>
                  </div>

                  <div className="flex items-center gap-3 mb-3">
                    <Icon size={20} style={{ color: item.statusColor }} />
                    <h3 className="text-base font-semibold tracking-wide" style={{ color: "var(--lux-text-primary)" }}>
                      {item.title}
                    </h3>
                  </div>

                  <span className="text-xs uppercase tracking-[0.18em] font-medium block mb-3" style={{ color: "var(--lux-text-muted)" }}>
                    {item.subtitle}
                  </span>

                  <p className="text-xs sm:text-sm leading-relaxed" style={{ color: "var(--lux-text-secondary)" }}>
                    {item.desc}
                  </p>
                </div>

                <div className="pt-6 mt-6 border-t flex items-center justify-between text-[10px] uppercase tracking-[0.2em]" style={{ borderColor: "var(--lux-border-subtle)", color: "var(--lux-text-faint)" }}>
                  <span>State {item.step} of 04</span>
                  {idx < 3 ? <ArrowRight size={14} className="text-[var(--lux-gold)]" /> : <Check size={14} className="text-[#6fcf97]" />}
                </div>
              </motion.div>
            );
          })}
        </div>

        <div className="mt-16 text-center">
          <div className="inline-flex items-center gap-2.5 px-5 py-2.5 border rounded-full text-xs uppercase tracking-[0.25em] font-medium" style={{ borderColor: "var(--lux-border)", color: "var(--lux-text-muted)", backgroundColor: "var(--lux-bg-card)", boxShadow: "var(--lux-shadow-sm)" }}>
            <ShieldCheck size={16} style={{ color: "var(--lux-gold)" }} />
            <span>Autonomous Deck Verification • Hysteresis Filtered</span>
          </div>
        </div>
      </div>
    </section>
  );
}
