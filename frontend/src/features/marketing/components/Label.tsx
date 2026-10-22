interface LabelProps {
  children: React.ReactNode;
}

export function Label({ children }: LabelProps) {
  return (
    <p className="uppercase tracking-[0.45em] text-xs md:text-sm mb-4 font-semibold" style={{ color: "var(--lux-gold)" }}>
      {children}
    </p>
  );
}

export function GoldRule() {
  return <div className="w-12 h-px mb-6" style={{ background: "linear-gradient(to right, var(--lux-gold), transparent)" }} />;
}
