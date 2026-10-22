/*
  ═══════════════════════════════════════════════════════════════════════
  SCENE TOKENS — WebGL mirror of the CSS design tokens in globals.css
  ═══════════════════════════════════════════════════════════════════════
  Three.js cannot read CSS custom properties, so the 3D scene keeps a
  1:1 mirror of the existing luxury tokens. Values MUST stay in sync with:

    --lux-gold          dark #c9a96e   light #D8A84A
    --lux-gold-bright   dark #e4c97e   light #E8BC62

  No new colors are introduced here — only the same hues, re-expressed for
  the renderer (plus neutral white/warm-white light temperatures, which are
  light sources, not brand colors).
  ═══════════════════════════════════════════════════════════════════════
*/

export type ThemeKey = "dark" | "light";

/** Canvas clear color — must match the modal/panel background exactly. */
export const SCENE_BG: Record<ThemeKey, string> = {
  dark: "#050505",
  light: "#e8e3db",
};

/** --lux-gold */
export const SCENE_GOLD: Record<ThemeKey, string> = {
  dark: "#c9a96e",
  light: "#D8A84A",
};

/** --lux-gold-bright — used for rim light + rare bright stars */
export const SCENE_GOLD_BRIGHT: Record<ThemeKey, string> = {
  dark: "#e4c97e",
  light: "#E8BC62",
};

/* ─────────────────────────────────────────────────────────────────────
   LIGHT RIG — hero product-shot staging (jewelry / watch photography):
     key   : front 3/4 angle, defines the form
     rim   : behind + above, traces a bright edge on the silhouette
     kick  : opposite-side back light, keeps the far edge from dying
     fill  : very low intensity, lifts shadow areas off pure black
     env   : local Lightformer HDRI — drives specular highlights on metal
   ───────────────────────────────────────────────────────────────────── */
export type LightRig = {
  ambientIntensity: number;
  key: { color: string; intensity: number; position: [number, number, number] };
  rim: { color: string; intensity: number; position: [number, number, number] };
  kick: { color: string; intensity: number; position: [number, number, number] };
  fill: { color: string; intensity: number; position: [number, number, number] };
  /** Warm halo behind the cart — atmosphere only, never brighter than the cart. */
  halo: { color: string; intensity: number; distance: number };
  envIntensity: number;
  /** Soft pool beneath the cart so it sits on a surface instead of floating.
      Dark theme adds light (warm glow pool); light theme subtracts (shadow). */
  ground: { color: string; opacity: number; additive: boolean; size: number };
};

export const LIGHT_RIG: Record<ThemeKey, LightRig> = {
  dark: {
    ambientIntensity: 0.24,
    key:  { color: "#fff6e8", intensity: 4.2, position: [-3.2, 4.0, 4.4] },
    rim:  { color: SCENE_GOLD_BRIGHT.dark, intensity: 6.5, position: [2.6, 3.8, -4.4] },
    kick: { color: "#dfe7f2", intensity: 3.2, position: [-3.0, 2.4, -4.2] },
    fill: { color: "#cdd6e4", intensity: 0.85, position: [3.8, 0.4, 3.4] },
    halo: { color: SCENE_GOLD.dark, intensity: 7, distance: 12 },
    envIntensity: 1.15,
    ground: { color: "#8a6f40", opacity: 0.5, additive: true, size: 4.4 },
  },
  light: {
    ambientIntensity: 0.5,
    key:  { color: "#ffffff", intensity: 3.4, position: [-3.2, 4.0, 4.4] },
    rim:  { color: SCENE_GOLD.light, intensity: 5.0, position: [2.6, 3.8, -4.4] },
    kick: { color: "#ffffff", intensity: 2.4, position: [-3.0, 2.4, -4.2] },
    fill: { color: "#f5efe6", intensity: 1.0, position: [3.8, 0.4, 3.4] },
    halo: { color: SCENE_GOLD.light, intensity: 5, distance: 12 },
    envIntensity: 1.35,
    ground: { color: "#3a3026", opacity: 0.34, additive: false, size: 4.0 },
  },
};

/* ─────────────────────────────────────────────────────────────────────
   GOLD METAL — polished warm gold, not matte plastic.
   High metalness + low roughness + env map = visible specular hot spots.
   ───────────────────────────────────────────────────────────────────── */
export const GOLD_MATERIAL = {
  metalness: 1.0,
  roughness: 0.15,
  envMapIntensity: 2.1,
} as const;

/* ─────────────────────────────────────────────────────────────────────
   STAR FIELD — sparse depth-tiered pinpricks (NOT confetti).
   Mostly tiny + dim; a rare few brighter for depth cues.
   Colors are desaturated toward white / pale gold so the cart keeps
   ownership of saturated gold.
   ───────────────────────────────────────────────────────────────────── */
export type StarTier = {
  count: number;
  size: number;
  opacity: number;
  minRadius: number;
  maxRadius: number;
  color: Record<ThemeKey, string>;
  driftSpeed: number;
};

export const STAR_TIERS: readonly StarTier[] = [
  // deep background — the bulk: barely-there dust
  {
    count: 70,
    size: 0.09,
    opacity: 0.3,
    minRadius: 17,
    maxRadius: 30,
    color: { dark: "#e8ecf3", light: "#8d8578" },
    driftSpeed: 0.004,
  },
  // mid depth
  {
    count: 26,
    size: 0.07,
    opacity: 0.42,
    minRadius: 9.5,
    maxRadius: 17,
    color: { dark: "#f2f4f8", light: "#7d7365" },
    driftSpeed: 0.008,
  },
  // rare near highlights — pale gold, still dimmer than the cart's highlights
  {
    count: 6,
    size: 0.06,
    opacity: 0.55,
    minRadius: 6.5,
    maxRadius: 9.5,
    color: { dark: "#efe3c8", light: "#9c8a63" },
    driftSpeed: 0.013,
  },
] as const;
