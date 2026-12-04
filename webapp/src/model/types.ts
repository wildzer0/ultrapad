/**
 * Types of the profile format (schema/profile.schema.json, SPEC.md section 5).
 * Keep in sync with the schema and with firmware/src/storage/profile_parser.cpp.
 */

export type MediaCode =
  | 'VOL_UP' | 'VOL_DOWN' | 'MUTE' | 'PLAY_PAUSE' | 'NEXT' | 'PREV' | 'BRIGHT_UP' | 'BRIGHT_DOWN';

export type SimpleAction =
  | { type: 'none' }
  | { type: 'keys'; keys: string }
  | { type: 'text'; text: string }
  | { type: 'media'; code: MediaCode }
  | { type: 'mouse'; scroll?: number; hscroll?: number; click?: 'left' | 'right' | 'middle' }
  | { type: 'profile'; target: string }
  /** Timer / pomodoro on the pad. Without `mode` and `seconds` it uses the preset chosen on the pad's Timer screen. */
  | { type: 'timer'; op: TimerOp; mode?: 'pomodoro'; seconds?: number };

export type TimerOp = 'toggle' | 'start' | 'pause' | 'reset';

export type Step = SimpleAction | { type: 'delay'; ms: number };

/** How a sequence repeats: `repeat` rounds, or `loop`: "toggle" runs until the key is pressed again, "held" while it is held. */
export type SeqLoop = 'toggle' | 'held';

export type Action = SimpleAction | { type: 'seq'; steps: Step[]; repeat?: number; loop?: SeqLoop };

export interface KeyBinding {
  label: string;
  tap?: Action;
  hold?: Action;
  fn?: Action;
  /** Double and triple tap: the single tap then waits `tap_ms` to see whether another one follows. */
  tap2?: Action;
  tap3?: Action;
  /** Optional names (max 10 characters) for the other actions, shown on the pad instead of the automatic description. */
  hold_label?: string;
  tap2_label?: string;
  tap3_label?: string;
  fn_label?: string;
  /** A built-in icon name or `custom:<id>`; shown on the pad's Map screen. */
  icon?: string;
  /** Own colour of the key on the Map screen (#RRGGBB); the profile colour is used when absent. */
  color?: string;
}

/** Two keys pressed together (within `combo_ms`) run `action` instead of their own. Key numbers are 1..9 (K1..K9). */
export interface Combo {
  keys: [number, number];
  action: Action;
}

export interface EncoderBinding {
  label?: string;
  cw?: Action;
  ccw?: Action;
  click?: Action;
}

export interface Profile {
  id: string;
  name: string;
  icon?: string;
  color?: string;
  keys: KeyBinding[];
  encoder?: EncoderBinding;
  combos?: Combo[];
  /**
   * `press` (default): keys act when pressed and stay down while held. `release`: the display shows what a key will do
   * and it acts when released (turning the knob cancels); actions are short pulses, so a held key does not stay down.
   */
  trigger?: 'press' | 'release';
}

export interface ProfileMeta {
  id: string;
  name: string;
  icon: string;
  color: string;
}

export type HostOs = 'win' | 'mac' | 'linux';
export type HostLayout = 'us' | 'it-win' | 'it-mac';

export interface Settings {
  os: HostOs;
  layout: HostLayout;
  off_s: number;
  rotation: 0 | 180;
  /** Encoder held this long (no rotation) outside Home goes back, ms (300..2000). On Home a hold of ~0.5 s shows the key map. */
  long_press_ms: number;
  /** Key held this long runs its `hold` action, ms (150..1500). */
  hold_ms: number;
  /** Swap the rotation direction. */
  enc_invert: boolean;
  /** Seconds of inactivity before any other screen returns to Home (0 = never). */
  /** How long messages stay on the pad's display: the name of a pressed key, the key detail, the line under the map (ms, 300..10000). */
  message_ms: number;
  home_timeout_s: number;
  /** Keys fire when released; the display previews the key while held and turning the knob cancels. */
  /** Screensaver: what the display shows at rest. */
  standby: 'logo' | 'icon' | 'text' | 'blank';
  /** Up to 12 plain characters, shown by the logo and text styles. */
  standby_text: string;
  /** A built-in icon name or custom:<id>; empty = the profile's icon. */
  standby_icon: string;
  standby_color: string;
  /** Percent of the colour actually drawn (5..60). */
  standby_level: number;
  /** Timer colours (#RRGGBB); empty = the default (work: the profile colour). */
  timer_work: string;
  timer_rest: string;
  timer_done: string;
  /** The user's own countdowns, in seconds (up to 6, each 5..43200): they join the knob list of the Timer page. */
  timer_presets: number[];
  /** Two keys pressed within this time make a combo, ms (20..200). */
  combo_ms: number;
  /** The next tap of a double / triple tap must come within this time, ms (100..600). */
  tap_ms: number;
  active?: string;
  order?: string[];
}

export interface DeviceInfo {
  name: string;
  fw: string;
  proto: number;
  profiles: number;
  max_profiles: number;
  free: number;
  icons: string[];
}

export type PadEvent =
  | { evt: 'key'; k: number; state: 'down' | 'up' }
  | { evt: 'enc'; dir: 1 | -1 }
  | { evt: 'enc_btn'; state: 'down' | 'up' }
  | { evt: 'profile'; id: string };

/** Protocol version this web app speaks (firmware/src/version.h kProto). */
export const PROTO = 15;
