"use client";

import { motion } from "framer-motion";
import { useAuth } from "@/context/AuthContext";
import { useEffect } from "react";
import { useRouter } from "next/navigation";
import { Label, GoldRule } from "@/features/marketing/components";
import ThemeAwareBackground from "@/components/backgrounds/ThemeAwareBackground";

const LinkedInIcon = ({ className = "h-3.5 w-3.5" }: { className?: string }) => (
  <svg viewBox="0 0 24 24" fill="currentColor" className={className} aria-hidden="true">
    <path d="M19 3a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h14m-.5 15.5v-5.3a3.26 3.26 0 0 0-3.26-3.26c-.85 0-1.84.52-2.28 1.3v-1.11h-2.79v8.37h2.79v-4.93c0-.77.62-1.4 1.39-1.4a1.4 1.4 0 0 1 1.4 1.4v4.93h2.75M6.46 10.9v8.37H9.25V10.9H6.46M7.86 6.78a1.65 1.65 0 1 0 .02 3.3 1.65 1.65 0 0 0-.02-3.3z" />
  </svg>
);

const BlankProfile = ({ className = "w-full h-full" }: { className?: string }) => (
  <svg viewBox="0 0 120 120" fill="none" className={className} aria-hidden="true">
    <circle cx="60" cy="60" r="59.5" fill="var(--lux-bg-mid)" />
    <circle cx="60" cy="60" r="59" stroke="var(--lux-border)" strokeWidth="1" />
    <circle cx="60" cy="46" r="17.5" fill="var(--lux-text-muted)" opacity="0.32" />
    <path d="M 26 102 C 26 80, 41 69, 60 69 C 79 69, 94 80, 94 102 Z" fill="var(--lux-text-muted)" opacity="0.25" />
  </svg>
);

const problemSteps = [
  {
    num: "01",
    title: "GUEST REQUEST",
    desc: "Spontaneous arrival or front-desk service requirement generated at check-in or room.",
  },
  {
    num: "02",
    title: "HUMAN COORDINATION",
    desc: "Manual relays dispatched across fragmented radio, messaging, and phone channels.",
  },
  {
    num: "03",
    title: "CART AVAILABILITY",
    desc: "Uncertain physical location and unverified luggage cart occupancy across floors.",
  },
  {
    num: "04",
    title: "FLOOR MOVEMENT",
    desc: "Unmonitored corridor traversal and unassisted floor-to-floor transit delays.",
  },
  {
    num: "05",
    title: "RESPONSE TIME",
    desc: "Reactive service execution instead of predictive, synchronized floor timing.",
  },
  {
    num: "06",
    title: "OPERATIONAL VISIBILITY",
    desc: "Complete black box to property management until service breakdown occurs.",
  },
];

const approachPillars = [
  {
    num: "01",
    keyword: "VISIBILITY",
    statement: "Know what is happening across every floor and corridor in real time.",
  },
  {
    num: "02",
    keyword: "COORDINATION",
    statement: "Connect management, floor staff, and carts into a unified response loop.",
  },
  {
    num: "03",
    keyword: "PRECISION",
    statement: "Eliminate manual guesswork, unverified claims, and redundant movement.",
  },
  {
    num: "04",
    keyword: "EXPERIENCE",
    statement: "Make superior back-of-house operations disappear into an effortless guest experience.",
  },
];

const differenceStatements = [
  {
    title: "BUILT FOR HOSPITALITY",
    desc: "Not generic enterprise software adapted to hotels, but purpose-engineered for five-star luxury properties.",
  },
  {
    title: "DESIGNED AROUND REAL OPERATIONS",
    desc: "Built around the physical, spatial, and human realities of hotel floor movement and bellstaff execution.",
  },
  {
    title: "ENGINEERED FOR THE DETAILS GUESTS NEVER SEE",
    desc: "Operating quietly behind the scenes to orchestrate fleet precision without intrusive hardware.",
  },
  {
    title: "TECHNOLOGY THAT DISAPPEARS INTO THE EXPERIENCE",
    desc: "Technology should elevate staff execution and guest delight without ever becoming the focus.",
  },
];

const teamRowTop = [
  { name: "SAHIL JAWALKAR ", linkedin: "https://www.linkedin.com/in/sahil-jawalkar-9125a2321/" },
  { name: "SUBRAMANYA KAMBLE", linkedin: "https://www.linkedin.com/in/subramanya-kamble-839574332/" },
  { name: "CHINAMAYA KULKARNI", linkedin: "https://www.linkedin.com/in/chinmayakulkarni10/" },
];

const teamRowBottom = [
  { name: "OMKAR BHOVI", linkedin: "https://www.linkedin.com/in/omkar-bhovi-8b30b737a/" },
  { name: "SHRISH KULKARNI", linkedin: "https://www.linkedin.com/in/shrish-sk/" },
];

export default function AboutPage() {
  const { isAuthenticated, setIsAuthOpen } = useAuth();
  const router = useRouter();

  useEffect(() => {
    if (isAuthenticated) {
      router.replace("/");
    }
  }, [isAuthenticated, router]);

  if (isAuthenticated) {
    return (
      <div className="min-h-screen flex items-center justify-center" style={{ backgroundColor: "var(--lux-bg)" }}>
        <div className="w-1.5 h-1.5 rounded-full animate-pulse" style={{ backgroundColor: "var(--lux-gold)" }} />
      </div>
    );
  }

  return (
    <main
      className="relative min-h-screen overflow-x-hidden pt-16 md:pt-[72px]"
      style={{
        backgroundColor: "var(--lux-bg)",
        color: "var(--lux-text-primary)",
        fontFeatureSettings: '"ss01" 1, "kern" 1',
      }}
    >
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      {/* SECTION 01 — WHAT IS PACKCHECK? */}
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-28 md:py-36">
        <ThemeAwareBackground />

        <div className="relative z-10 w-full px-[10%] max-w-[1600px] mx-auto">
          <div className="flex flex-col items-center text-center max-w-5xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.8, ease: [0.25, 0.46, 0.45, 0.94] }}
              className="flex flex-col items-center"
            >
              <Label>01 — WHAT IS PACKCHECK?</Label>
              <GoldRule />
            </motion.div>

            <motion.h1
              initial={{ opacity: 0, y: 24 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.9, delay: 0.1, ease: [0.25, 0.46, 0.45, 0.94] }}
              className="text-[clamp(2.4rem,4.6vw,4.8rem)] font-light leading-[1.08] tracking-tight mb-8"
              style={{ color: "var(--lux-text-primary)" }}
            >
              PackCheck is operational intelligence designed specifically for
              <br className="hidden md:block" />
              <span className="font-normal" style={{ color: "var(--lux-gold)" }}> luxury hospitality.</span>
            </motion.h1>

            <motion.p
              initial={{ opacity: 0, y: 16 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.8, delay: 0.22, ease: [0.25, 0.46, 0.45, 0.94] }}
              className="text-base md:text-lg lg:text-xl leading-relaxed font-light max-w-3xl mx-auto mb-16"
              style={{ color: "var(--lux-text-muted)" }}
            >
              We build precision fleet visibility and real-time coordination systems for the world&rsquo;s most distinguished properties—transforming back-of-house operational friction into an invisible discipline of excellence.
            </motion.p>

            {/* Editorial Highlight Strip */}
            <motion.div
              initial={{ opacity: 0, y: 12 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.7, delay: 0.35 }}
              className="w-full grid grid-cols-1 md:grid-cols-3 gap-px border"
              style={{
                borderColor: "var(--lux-border)",
                backgroundColor: "var(--lux-border)",
              }}
            >
              {[
                { label: "PRECISION FLEET INTELLIGENCE", sub: "Continuous cart & corridor telemetry" },
                { label: "REAL-TIME FLOOR VISIBILITY", sub: "Live occupancy & arrival status" },
                { label: "ZERO OPERATIONAL UNCERTAINTY", sub: "Verified service delivery records" },
              ].map((item, idx) => (
                <div
                  key={idx}
                  className="p-7 md:p-10 text-center transition-colors duration-300"
                  style={{ backgroundColor: "var(--lux-bg-card)" }}
                >
                  <p className="text-xs md:text-sm uppercase tracking-[0.35em] font-semibold mb-2.5" style={{ color: "var(--lux-gold)" }}>
                    {item.label}
                  </p>
                  <p className="text-sm font-light tracking-wide" style={{ color: "var(--lux-text-muted)" }}>
                    {item.sub}
                  </p>
                </div>
              ))}
            </motion.div>
          </div>
        </div>
      </section>

      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      {/* SECTION 02 — THE PROBLEM WE'RE SOLVING */}
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-28 md:py-36">
        <ThemeAwareBackground />

        <div className="relative z-10 w-full px-[10%] max-w-[1600px] mx-auto">
          <div className="flex flex-col items-center text-center max-w-5xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8 }}
              className="flex flex-col items-center"
            >
              <Label>02 — THE PROBLEM WE&apos;RE SOLVING</Label>
              <GoldRule />
            </motion.div>

            <motion.h2
              initial={{ opacity: 0, y: 20 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.9, delay: 0.1 }}
              className="text-[clamp(2.2rem,4.2vw,4.4rem)] font-light leading-[1.08] tracking-tight mb-8"
              style={{ color: "var(--lux-text-primary)" }}
            >
              Luxury is visible to the guest.
              <br />
              <span className="font-normal" style={{ color: "var(--lux-gold)" }}>The complexity behind it is not.</span>
            </motion.h2>

            <motion.p
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8, delay: 0.2 }}
              className="text-base md:text-lg leading-relaxed font-light max-w-3xl mx-auto mb-16"
              style={{ color: "var(--lux-text-muted)" }}
            >
              Five-star guest experiences demand total perfection. Yet behind the scenes, hotel operations still navigate unmonitored hallways, manual relays, and untracked cart movements.
            </motion.p>

            {/* Editorial Visual Narrative Grid */}
            <div className="w-full grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-px border" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-border)" }}>
              {problemSteps.map((step, idx) => (
                <motion.div
                  key={step.num}
                  initial={{ opacity: 0, y: 16 }}
                  whileInView={{ opacity: 1, y: 0 }}
                  viewport={{ once: true, amount: 0.25 }}
                  transition={{ duration: 0.7, delay: idx * 0.08 }}
                  className="p-8 md:p-10 text-left flex flex-col justify-between group transition-all duration-500"
                  style={{ backgroundColor: "var(--lux-bg-card)" }}
                >
                  <div>
                    <div className="flex items-center justify-between mb-6">
                      <span className="text-xs uppercase tracking-[0.35em] font-semibold" style={{ color: "var(--lux-gold)" }}>
                        STEP {step.num}
                      </span>
                      <div className="w-1.5 h-1.5 rounded-full" style={{ backgroundColor: "var(--lux-border-hover)" }} />
                    </div>
                    <h3 className="text-base md:text-xl font-medium tracking-tight mb-4" style={{ color: "var(--lux-text-primary)" }}>
                      {step.title}
                    </h3>
                    <p className="text-sm md:text-base leading-relaxed font-light" style={{ color: "var(--lux-text-muted)" }}>
                      {step.desc}
                    </p>
                  </div>
                  <div className="w-full h-px mt-8 transition-colors duration-500 group-hover:bg-[var(--lux-gold-border)]" style={{ backgroundColor: "var(--lux-border-subtle)" }} />
                </motion.div>
              ))}
            </div>
          </div>
        </div>
      </section>

      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      {/* SECTION 03 — OUR APPROACH */}
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-28 md:py-36">
        <ThemeAwareBackground />

        <div className="relative z-10 w-full px-[10%] max-w-[1600px] mx-auto">
          <div className="flex flex-col items-center text-center max-w-5xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8 }}
              className="flex flex-col items-center"
            >
              <Label>03 — OUR APPROACH</Label>
              <GoldRule />
            </motion.div>

            <motion.h2
              initial={{ opacity: 0, y: 20 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.9, delay: 0.1 }}
              className="text-[clamp(2.2rem,4.2vw,4.4rem)] font-light leading-[1.08] tracking-tight mb-16"
              style={{ color: "var(--lux-text-primary)" }}
            >
              Four principles of hotel fleet intelligence.
            </motion.h2>

            {/* Design Manifesto Grid */}
            <div className="w-full grid grid-cols-1 md:grid-cols-2 gap-px border" style={{ borderColor: "var(--lux-border)", backgroundColor: "var(--lux-border)" }}>
              {approachPillars.map((pillar, idx) => (
                <motion.div
                  key={pillar.num}
                  initial={{ opacity: 0, y: 20 }}
                  whileInView={{ opacity: 1, y: 0 }}
                  viewport={{ once: true, amount: 0.3 }}
                  transition={{ duration: 0.7, delay: idx * 0.1 }}
                  className="p-10 lg:p-14 text-left flex flex-col justify-between group transition-all duration-500"
                  style={{ backgroundColor: "var(--lux-bg-card)" }}
                >
                  <div>
                    <div className="flex items-center justify-between mb-8">
                      <span className="text-xs uppercase tracking-[0.4em] font-semibold" style={{ color: "var(--lux-gold)" }}>
                        {pillar.num}
                      </span>
                      <span className="text-[10px] uppercase tracking-[0.3em] opacity-40 font-mono" style={{ color: "var(--lux-text-muted)" }}>
                        PRINCIPLE
                      </span>
                    </div>
                    <h3 className="text-2xl lg:text-3xl font-light tracking-tight mb-4" style={{ color: "var(--lux-text-primary)" }}>
                      {pillar.keyword}
                    </h3>
                    <p className="text-sm lg:text-base leading-relaxed font-light" style={{ color: "var(--lux-text-muted)" }}>
                      {pillar.statement}
                    </p>
                  </div>
                  <div className="w-12 h-px mt-10 transition-all duration-500 group-hover:w-24" style={{ backgroundColor: "var(--lux-gold)" }} />
                </motion.div>
              ))}
            </div>
          </div>
        </div>
      </section>

      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      {/* SECTION 04 — THE PACKCHECK DIFFERENCE */}
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-28 md:py-36">
        <ThemeAwareBackground />

        <div className="relative z-10 w-full px-[10%] max-w-[1600px] mx-auto">
          <div className="flex flex-col items-center text-center max-w-5xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8 }}
              className="flex flex-col items-center"
            >
              <Label>04 — THE PACKCHECK DIFFERENCE</Label>
              <GoldRule />
            </motion.div>

            <motion.h2
              initial={{ opacity: 0, y: 20 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.9, delay: 0.1 }}
              className="text-[clamp(2.2rem,4.2vw,4.4rem)] font-light leading-[1.08] tracking-tight mb-16"
              style={{ color: "var(--lux-text-primary)" }}
            >
              Why PackCheck is not another software product.
            </motion.h2>

            {/* Editorial Statement Rows */}
            <div className="w-full space-y-px border-y" style={{ borderColor: "var(--lux-border)" }}>
              {differenceStatements.map((diff, idx) => (
                <motion.div
                  key={idx}
                  initial={{ opacity: 0, y: 16 }}
                  whileInView={{ opacity: 1, y: 0 }}
                  viewport={{ once: true, amount: 0.3 }}
                  transition={{ duration: 0.7, delay: idx * 0.08 }}
                  className="py-10 md:py-12 px-6 md:px-10 flex flex-col md:flex-row md:items-center justify-between text-left gap-6 group transition-colors duration-500"
                  style={{ backgroundColor: "var(--lux-bg-card)" }}
                >
                  <div className="md:w-5/12 shrink-0">
                    <h3 className="text-base md:text-lg lg:text-xl font-medium tracking-tight" style={{ color: "var(--lux-text-primary)" }}>
                      {diff.title}
                    </h3>
                  </div>
                  <div className="md:w-7/12">
                    <p className="text-sm md:text-base leading-relaxed font-light" style={{ color: "var(--lux-text-muted)" }}>
                      {diff.desc}
                    </p>
                  </div>
                </motion.div>
              ))}
            </div>
          </div>
        </div>
      </section>

      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      {/* SECTION 05 — OUR TEAM */}
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-28 md:py-36">
        <ThemeAwareBackground />

        <div className="relative z-10 w-full px-[10%] max-w-[1600px] mx-auto">
          <div className="flex flex-col items-center text-center max-w-5xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8 }}
              className="flex flex-col items-center"
            >
              <Label>05 — OUR TEAM</Label>
              <GoldRule />
            </motion.div>

            <motion.h2
              initial={{ opacity: 0, y: 20 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.9, delay: 0.1 }}
              className="text-[clamp(2.2rem,4.2vw,4.4rem)] font-light leading-[1.08] tracking-tight mb-16"
              style={{ color: "var(--lux-text-primary)" }}
            >
              The People Behind PackCheck
            </motion.h2>

            {/* Team Layout: 3 Top Row + 2 Bottom Row Centered */}
            <div className="w-full flex flex-col gap-14 md:gap-16 items-center">
              {/* Row 1 — 3 Members */}
              <div className="w-full grid grid-cols-1 sm:grid-cols-3 gap-10 md:gap-14 justify-items-center">
                {teamRowTop.map((member, idx) => (
                  <motion.div
                    key={member.name}
                    initial={{ opacity: 0, y: 20 }}
                    whileInView={{ opacity: 1, y: 0 }}
                    viewport={{ once: true, amount: 0.3 }}
                    transition={{ duration: 0.7, delay: idx * 0.1 }}
                    className="flex flex-col items-center text-center group w-full"
                  >
                    <div className="w-36 h-36 sm:w-40 sm:h-40 lg:w-44 lg:h-44 mb-6 relative">
                      <div className="w-full h-full rounded-full overflow-hidden transition-transform duration-500 group-hover:scale-[1.02]">
                        <BlankProfile />
                      </div>
                    </div>

                    <p className="text-xs md:text-sm font-semibold tracking-[0.2em] uppercase mb-4" style={{ color: "var(--lux-text-primary)" }}>
                      {member.name}
                    </p>

                    {member.linkedin ? (
                      <a
                        href={member.linkedin}
                        target="_blank"
                        rel="noopener noreferrer"
                        aria-label={`${member.name} LinkedIn Profile`}
                        className="inline-flex items-center justify-center w-8 h-8 rounded-full transition-all duration-300"
                        style={{
                          color: "var(--lux-text-muted)",
                          border: "1px solid var(--lux-border)",
                          backgroundColor: "var(--lux-bg-card)",
                        }}
                        onMouseEnter={(e) => {
                          e.currentTarget.style.color = "var(--lux-gold)";
                          e.currentTarget.style.borderColor = "var(--lux-gold-border)";
                          e.currentTarget.style.backgroundColor = "var(--lux-gold-bg)";
                        }}
                        onMouseLeave={(e) => {
                          e.currentTarget.style.color = "var(--lux-text-muted)";
                          e.currentTarget.style.borderColor = "var(--lux-border)";
                          e.currentTarget.style.backgroundColor = "var(--lux-bg-card)";
                        }}
                      >
                        <LinkedInIcon className="h-3.5 w-3.5" />
                      </a>
                    ) : (
                      <div
                        className="inline-flex items-center justify-center w-8 h-8 rounded-full cursor-not-allowed opacity-40"
                        style={{
                          color: "var(--lux-text-faint)",
                          border: "1px solid var(--lux-border-subtle)",
                          backgroundColor: "var(--lux-bg-card)",
                        }}
                        aria-disabled="true"
                      >
                        <LinkedInIcon className="h-3.5 w-3.5" />
                      </div>
                    )}
                  </motion.div>
                ))}
              </div>

              {/* Row 2 — 2 Members Centered */}
              <div className="w-full grid grid-cols-1 sm:grid-cols-2 gap-10 md:gap-14 justify-items-center max-w-2xl mx-auto">
                {teamRowBottom.map((member, idx) => (
                  <motion.div
                    key={member.name}
                    initial={{ opacity: 0, y: 20 }}
                    whileInView={{ opacity: 1, y: 0 }}
                    viewport={{ once: true, amount: 0.3 }}
                    transition={{ duration: 0.7, delay: 0.3 + idx * 0.1 }}
                    className="flex flex-col items-center text-center group w-full"
                  >
                    <div className="w-36 h-36 sm:w-40 sm:h-40 lg:w-44 lg:h-44 mb-6 relative">
                      <div className="w-full h-full rounded-full overflow-hidden transition-transform duration-500 group-hover:scale-[1.02]">
                        <BlankProfile />
                      </div>
                    </div>

                    <p className="text-xs md:text-sm font-semibold tracking-[0.2em] uppercase mb-4" style={{ color: "var(--lux-text-primary)" }}>
                      {member.name}
                    </p>

                    {member.linkedin ? (
                      <a
                        href={member.linkedin}
                        target="_blank"
                        rel="noopener noreferrer"
                        aria-label={`${member.name} LinkedIn Profile`}
                        className="inline-flex items-center justify-center w-8 h-8 rounded-full transition-all duration-300"
                        style={{
                          color: "var(--lux-text-muted)",
                          border: "1px solid var(--lux-border)",
                          backgroundColor: "var(--lux-bg-card)",
                        }}
                        onMouseEnter={(e) => {
                          e.currentTarget.style.color = "var(--lux-gold)";
                          e.currentTarget.style.borderColor = "var(--lux-gold-border)";
                          e.currentTarget.style.backgroundColor = "var(--lux-gold-bg)";
                        }}
                        onMouseLeave={(e) => {
                          e.currentTarget.style.color = "var(--lux-text-muted)";
                          e.currentTarget.style.borderColor = "var(--lux-border)";
                          e.currentTarget.style.backgroundColor = "var(--lux-bg-card)";
                        }}
                      >
                        <LinkedInIcon className="h-3.5 w-3.5" />
                      </a>
                    ) : (
                      <div
                        className="inline-flex items-center justify-center w-8 h-8 rounded-full cursor-not-allowed opacity-40"
                        style={{
                          color: "var(--lux-text-faint)",
                          border: "1px solid var(--lux-border-subtle)",
                          backgroundColor: "var(--lux-bg-card)",
                        }}
                        aria-disabled="true"
                      >
                        <LinkedInIcon className="h-3.5 w-3.5" />
                      </div>
                    )}
                  </motion.div>
                ))}
              </div>
            </div>
          </div>
        </div>
      </section>

      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      {/* SECTION 06 — WHAT WE BELIEVE / OUR VISION */}
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-28 md:py-36">
        <ThemeAwareBackground />

        <div className="relative z-10 w-full px-[10%] max-w-[1600px] mx-auto">
          <div className="flex flex-col items-center text-center max-w-5xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8 }}
              className="flex flex-col items-center"
            >
              <Label>06 — OUR VISION</Label>
              <GoldRule />
            </motion.div>

            <motion.h2
              initial={{ opacity: 0, y: 24 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.9, delay: 0.1 }}
              className="text-[clamp(2.4rem,4.6vw,4.8rem)] font-light leading-[1.08] tracking-tight mb-10"
              style={{ color: "var(--lux-text-primary)" }}
            >
              THE FUTURE OF HOTEL OPERATIONS
              <br />
              <span className="font-normal" style={{ color: "var(--lux-gold)" }}>SHOULD FEEL EFFORTLESS.</span>
            </motion.h2>

            <motion.p
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8, delay: 0.2 }}
              className="text-base md:text-lg lg:text-xl leading-relaxed font-light max-w-3xl mx-auto"
              style={{ color: "var(--lux-text-muted)" }}
            >
              Technology should work quietly in the background. Operations should feel exact, deliberate, and calm. Luxury must extend far beyond what guests see—shaping the unseen infrastructure that enables world-class hospitality to appear effortless.
            </motion.p>
          </div>
        </div>
      </section>

      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      {/* SECTION 07 — CLOSING STATEMENT */}
      {/* ══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */}
      <section className="relative z-10 min-h-screen w-full overflow-hidden flex flex-col justify-center py-28 md:py-36">
        <ThemeAwareBackground />

        <div className="relative z-10 w-full px-[10%] max-w-[1600px] mx-auto">
          <div className="flex flex-col items-center text-center max-w-5xl mx-auto">
            <motion.div
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8 }}
              className="flex flex-col items-center"
            >
              <Label>07 — THE PACKCHECK STANDARD</Label>
              <GoldRule />
            </motion.div>

            <motion.h2
              initial={{ opacity: 0, y: 24 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.9, delay: 0.1 }}
              className="text-[clamp(2.5rem,5vw,5rem)] font-light leading-[1.08] tracking-tight mb-8"
              style={{ color: "var(--lux-text-primary)" }}
            >
              THE FUTURE OF HOSPITALITY
              <br />
              <span className="font-normal" style={{ color: "var(--lux-gold)" }}>SHOULD FEEL EFFORTLESS.</span>
            </motion.h2>

            <motion.p
              initial={{ opacity: 0, y: 16 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.8, delay: 0.2 }}
              className="text-base md:text-lg leading-relaxed font-light max-w-2xl mx-auto mb-14"
              style={{ color: "var(--lux-text-muted)" }}
            >
              Elevating back-of-house hotel operations into an invisible discipline of excellence.
            </motion.p>

            <motion.div
              initial={{ opacity: 0, y: 12 }}
              whileInView={{ opacity: 1, y: 0 }}
              viewport={{ once: true, amount: 0.4 }}
              transition={{ duration: 0.7, delay: 0.3 }}
            >
              <button
                id="cta-experience-packcheck"
                onClick={() => setIsAuthOpen(true)}
                className="px-10 py-4 text-[11px] uppercase tracking-[0.4em] font-semibold transition-all duration-300 cursor-pointer rounded-[4px]"
                style={{ backgroundColor: "var(--lux-gold)", color: "var(--lux-bg)" }}
              >
                EXPERIENCE PACKCHECK
              </button>
            </motion.div>
          </div>
        </div>
      </section>
    </main>
  );
}
