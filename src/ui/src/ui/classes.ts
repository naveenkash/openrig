// Tailwind classes for parts drawn in more than one place. State is a plain
// class beside them (is-on, is-small), which their own variants look for.
export const menuItemClass = `
  menuItem block w-full text-left [background:none] border-0 py-6 px-10 rounded-[5px] cursor-pointer
  [.menuItem+&]:mt-3
  [&&]:hover:[background:#f2c14e] [&&]:hover:text-[#1c1503] [&&]:hover:[outline:none]
  focus-visible:[background:#f2c14e] focus-visible:text-[#1c1503] focus-visible:[outline:none]
  [&&]:focus:[outline:none]
  [&&]:[&.is-danger]:text-[#ff8a8a]
  [&&]:[&.is-danger]:hover:[background:#b3302c] [&&&]:[&.is-danger]:hover:text-white
  [&.is-danger]:focus-visible:[background:#b3302c] [&&]:[&.is-danger]:focus-visible:text-white
  disabled:opacity-40
  in-[.slotMenuMain]:py-7 in-[.slotMenuMain]:pr-12 in-[.slotMenuMain]:pl-26 in-[.slotMenuMain]:text-[14px]
  in-[.slotMenu]:[&.is-current]:before:my-0 in-[.slotMenu]:[&.is-current]:before:mr-9 in-[.slotMenu]:[&.is-current]:before:-ml-16
  [&&]:in-[.slotMenuList]:py-7 [&&]:in-[.slotMenuList]:pr-12 [&&]:in-[.slotMenuList]:pl-26 [&&]:in-[.slotMenuList]:text-[14px] in-[.slotMenuList]:whitespace-nowrap
  [&&]:in-[.selectMenu]:whitespace-nowrap
  in-[.selectMenu]:[&.is-current]:pl-10
  in-[.selectMenu]:[&:not(.is-current)]:pl-24
  [&&]:in-[.selectMenu]:[&.is-current]:before:my-0 [&&]:in-[.selectMenu]:[&.is-current]:before:mr-7 [&&]:in-[.selectMenu]:[&.is-current]:before:ml-0
  [&&&&]:in-[.selectMenu]:[&.is-active]:[background:#f2c14e] [&&&&&]:in-[.selectMenu]:[&.is-active]:text-[#1c1503]
  [&&&]:in-[.selectMenu]:[&.is-active.is-current]:before:text-[#1c1503]
  [&&&]:[&.is-current]:text-[#f4e3b5]
  [&&&&&]:[&.is-current]:hover:text-[#1c1503]
  [&&&&]:[&.is-current]:focus-visible:text-[#1c1503]
  [&.is-current]:before:content-['●'] [&.is-current]:before:text-[7px] [&.is-current]:before:[vertical-align:2px] [&.is-current]:before:my-0 [&.is-current]:before:mr-7 [&.is-current]:before:-ml-3 [&.is-current]:before:text-path
  [&&]:[&.is-current]:hover:before:text-[#1c1503]
  [&.is-current]:focus-visible:before:text-[#1c1503]`;

export const faderMarkClass = `
  absolute right-0 [transform:translateY(-50%)] font-display text-[10px] font-semibold text-[#7d838e] tabular-nums
  after:content-[''] after:absolute after:-right-6 after:top-[50%] after:w-4 after:h-1 after:[background:#5b6069]
  [&.is-unity]:text-[#e3e6ea]`;

export const btnClass = `
  relative [background:linear-gradient(#34373e,#26282e)] [border:1px_solid_#0b0b0d] rounded-[5px] py-6 px-12 cursor-pointer whitespace-nowrap text-[#ddd9d0] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.1),0_1px_2px_rgba(0,0,0,0.5)] [transition:filter_0.15s,transform_0.1s_var(--ease-out)]
  hover:[filter:brightness(1.15)]
  active:[transform:translateY(1px)] [&&&]:active:[box-shadow:inset_0_1px_3px_rgba(0,0,0,0.6)]
  [&.is-small]:py-4 [&.is-small]:px-10 [&.is-small]:text-[12px]
  disabled:opacity-40 disabled:cursor-default disabled:[filter:none] disabled:[transform:none]
  [&.is-danger]:[background:linear-gradient(#d4453f,#a8302b)] [&.is-danger]:text-white [&.is-danger]:border-[#4d1210] [&.is-danger]:font-semibold [&.is-danger]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.25),0_1px_2px_rgba(0,0,0,0.5)]
  [&&]:[&.is-accent]:[background:linear-gradient(#f7d27a,#e0a92d)] [&&]:[&.is-accent]:text-[#231a04] [&&]:[&.is-accent]:border-[#6b4f10] [&&]:[&.is-accent]:font-semibold [&&]:[&.is-accent]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.45),0_1px_2px_rgba(0,0,0,0.5)]
  [&.is-icon]:inline-flex [&.is-icon]:items-center [&.is-icon]:justify-center [&.is-icon]:gap-6
  [&.is-icon]:[&_svg]:size-14 [&.is-icon]:[&_svg]:flex-none [&.is-icon]:[&_svg]:opacity-85
  [&.is-icon.is-on]:before:hidden
  [&.is-icon.is-on]:[&_svg]:text-ok [&.is-icon.is-on]:[&_svg]:opacity-100 [&.is-icon.is-on]:[&_svg]:[filter:drop-shadow(0_0_4px_var(--ok))]
  [&&]:[&.is-on]:text-[#b9f5cf]
  [&.is-on]:before:size-6 [&.is-on]:before:content-[''] [&.is-on]:before:inline-block [&.is-on]:before:rounded-[50%] [&.is-on]:before:mr-6 [&.is-on]:before:[vertical-align:1px] [&.is-on]:before:[background:var(--ok)] [&.is-on]:before:[box-shadow:0_0_6px_var(--ok)]
  [&&&]:in-[.autoMid]:justify-center
  [&&&]:[&.is-learning]:text-[#f7d27a] [&&&]:[&.is-learning]:[box-shadow:0_0_0_1px_rgba(242,193,78,0.6)] [&.is-learning]:[animation:learn-led_0.9s_ease-in-out_infinite]
  motion-reduce:[&.is-learning]:[animation:none]`;

export const prefsSwitchClass = `
  flex-none relative w-42 h-24 p-0 border-0 rounded-[12px] cursor-pointer bg-[#08090a] [box-shadow:inset_0_1px_3px_rgba(0,0,0,0.9),0_1px_0_rgba(255,255,255,0.08)] [transition:background_0.15s]
  [&_span]:size-18 [&_span]:absolute [&_span]:top-3 [&_span]:left-3 [&_span]:rounded-[50%] [&_span]:[transition:transform_0.15s] [&_span]:[background:radial-gradient(circle_at_38%_30%,#f5f6f7,#b5b9be_55%,#7c8086)] [&_span]:[box-shadow:0_1px_3px_rgba(0,0,0,0.7)]
  [&.is-on]:[background:linear-gradient(#2fbf6a,#1f8f48)]
  [&.is-on]:[&_span]:[transform:translateX(18px)]
  focus-visible:[outline:2px_solid_rgba(242,193,78,0.7)] focus-visible:[outline-offset:2px]`;

export const tempoValueClass = `
  min-w-58 h-24 py-0 px-8 grid place-items-center rounded-[5px] [border:1px_solid_#000] bg-[#0a0b0c] [box-shadow:var(--recess)] cursor-ns-resize select-none [touch-action:none] font-display text-[15px] font-bold tabular-nums text-[#ffc44d] [text-shadow:0_0_8px_rgba(255,196,77,0.35)]
  focus-visible:[outline:2px_solid_rgba(242,193,78,0.6)] focus-visible:[outline-offset:1px]
  [&.is-preset]:text-[#ff9f43] [&.is-preset]:[text-shadow:0_0_10px_rgba(255,159,67,0.45)]`;

export const selectorItemClass = `
  flex items-center gap-10 flex-1 min-w-0 [background:none] border-0 py-5 pr-4 pl-6 cursor-grab text-left
  active:cursor-grabbing`;

export const chainClass =
  'group/chain [grid-column:1] [grid-row:3] flex min-w-0 min-h-214 [border-top:1px_solid_#000] [background:linear-gradient(#0f1012,#131417_30%,#0d0e10)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.04),inset_0_6px_12px_rgba(0,0,0,0.6)]';

export const chainIconClass = `
  size-46 flex-none mt-[calc(var(--cable-y,var(--spine))_-_23px)] [box-sizing:border-box] grid place-items-center p-0 rounded-[7px] cursor-pointer text-[#8d9097] relative z-1 bg-[#111214] [border:1.5px_solid_#6b6e75] [transition:color_0.12s,border-color_0.12s,box-shadow_0.12s]
  [&&]:hover:text-[#e6e6e6] [&&]:hover:border-[#a3a6ad]
  [&.is-split]:cursor-default
  [&.is-split]:hover:text-[#8d9097] [&.is-split]:hover:border-[#6b6e75]
  [&.is-jack]:[background:none] [&.is-jack]:border-transparent [&.is-jack]:text-[#8d9097] [&.is-jack]:w-40
  [&&]:[&.is-jack]:hover:border-transparent
  [.wires+&]:[&.is-jack]:mr-14
  [&.is-jack]:last:ml-34
  [&.is-tuner.is-on]:text-[#6dff7c] [&&]:[&.is-tuner.is-on]:border-[#4de35f] [&.is-tuner.is-on]:[box-shadow:0_0_10px_rgba(77,227,95,0.4)]
  [&&&]:[&.is-selected]:text-white [&&&&]:[&.is-selected]:border-select [&&&]:[&.is-selected]:[box-shadow:0_0_10px_rgba(242,193,78,0.35)]
  [&&&]:[&.is-jack.is-selected]:text-select [&&&&]:[&.is-jack.is-selected]:border-transparent [&&&]:[&.is-jack.is-selected]:[box-shadow:none]`;

export const wireClass = `
  wire group/wire [--c:#f6a623] [--hi:#ffe2ad]
  [&.is-branch]:[--c:#ff5a26] [&.is-branch]:[--hi:#ffd0bd]
  [&.is-di]:[--c:#3894ff] [&.is-di]:[--hi:#d3e8ff]
  [&.is-off]:[--c:#3a5f8f]
  [&.is-target]:[--c:#fff] [&.is-target]:[--hi:#fff]`;

export const segBtnClass = `
  flex-1 [background:none] border-0 rounded-[4px] py-4 px-0 cursor-pointer text-muted text-[11.5px] font-semibold
  [&.is-on]:[background:linear-gradient(#3a3d45,#2a2c32)] [&.is-on]:text-ink [&.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.1),0_1px_2px_rgba(0,0,0,0.6)]
  group-[.is-inline]/seg:py-4 group-[.is-inline]/seg:px-14
  [&&]:in-[.tunerUnitModes]:py-9 [&&]:in-[.tunerUnitModes]:px-30 in-[.tunerUnitModes]:font-display in-[.tunerUnitModes]:text-[14px] in-[.tunerUnitModes]:font-bold in-[.tunerUnitModes]:tracking-[0.14em] in-[.tunerUnitModes]:uppercase
  in-[.tunerUnitModes]:[&.is-on]:text-path in-[.tunerUnitModes]:[&.is-on]:[background:#0c0c0e] in-[.tunerUnitModes]:[&.is-on]:[box-shadow:inset_0_2px_4px_#000]
  in-[.midiPanelTabs]:whitespace-nowrap [&&&]:in-[.midiPanelTabs]:py-5 [&&&]:in-[.midiPanelTabs]:px-16
  [&&&&]:in-[.loopSeg]:py-3 [&&&&]:in-[.loopSeg]:px-9 [&&]:in-[.loopSeg]:text-[11px] [&&]:in-[.loopSeg]:whitespace-nowrap
  [&&&&]:in-[.recTools]:py-3 [&&&&]:in-[.recTools]:px-7 in-[.recTools]:grid in-[.recTools]:place-items-center
  [&&&&]:in-[.selectorParts]:py-4 [&&&&]:in-[.selectorParts]:px-0 [&&]:in-[.selectorParts]:text-[11.5px]`;

export const selectorCaretClass = `
  size-0 [border-left:4px_solid_currentColor] [border-top:4px_solid_transparent] [border-bottom:4px_solid_transparent] [transition:transform_0.15s_var(--ease-out)]
  [&.is-open]:[transform:rotate(90deg)]`;

export const liveClass = `
  [grid-column:1_/_-1] [grid-row:2_/_4] relative flex flex-col min-h-0 overflow-hidden [background:radial-gradient(120%_70%_at_50%_-10%,rgba(255,196,120,0.13),rgba(255,196,120,0)_60%),radial-gradient(140%_120%_at_50%_120%,rgba(0,0,0,0.9),rgba(0,0,0,0)_60%),linear-gradient(#141518,#0a0a0c)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.04)]
  [&.is-loading]:grid [&.is-loading]:place-items-center [&.is-loading]:text-muted [&.is-loading]:text-[13px]`;

export const liveRowClass = `
  [grid-column:1] relative grid grid-cols-[34px_repeat(4,minmax(0,1fr))_34px] gap-14 min-h-0 pt-12
  before:content-[''] before:absolute before:top-0 before:left-48 before:right-48 before:h-4 before:rounded-[2px] before:[background:rgba(255,255,255,0.05)] before:[transition:background_0.2s,box-shadow_0.2s]
  [&.is-active]:before:[background:linear-gradient(90deg,#2fbf6a,#7dffaf_50%,#2fbf6a)] [&.is-active]:before:[box-shadow:0_0_14px_rgba(77,255,142,0.55)]`;

export const livePadClass = `
  group/livePad [--tone:#ffc44d] relative flex flex-col min-w-0 min-h-0 px-14 pt-12 pb-14 cursor-pointer text-left [border:1px_solid_#000] rounded-[12px] text-ink [background:linear-gradient(170deg,#26282e,#18191d_55%,#121316)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08),inset_0_-2px_0_rgba(0,0,0,0.5),0_10px_24px_rgba(0,0,0,0.55)] [transition:transform_0.06s,box-shadow_0.12s,background_0.2s]
  [&&]:hover:not-disabled:[background:linear-gradient(170deg,#2b2d34,#1b1c21_55%,#141518)]
  active:not-disabled:[transform:translateY(2px)] [&&]:active:not-disabled:[box-shadow:inset_0_2px_6px_rgba(0,0,0,0.6),0_3px_8px_rgba(0,0,0,0.5)]
  [&.is-down]:[transform:translateY(2px)] [&&]:[&.is-down]:[box-shadow:inset_0_2px_6px_rgba(0,0,0,0.6),0_3px_8px_rgba(0,0,0,0.5)]
  focus-visible:[outline:2px_solid_rgba(242,193,78,0.7)] focus-visible:[outline-offset:3px]
  disabled:cursor-default
  [&&]:[&.is-empty]:[background:repeating-linear-gradient(135deg,#16171a_0_10px,#131417_10px_20px)]
  [&.is-preset.is-current]:[background:linear-gradient(170deg,#3b3021,#241d14_55%,#17130e)] [&.is-preset.is-current]:[box-shadow:inset_0_0_0_1.5px_rgba(255,196,77,0.75),inset_0_1px_0_rgba(255,230,170,0.25),0_0_26px_rgba(255,180,60,0.22),0_10px_24px_rgba(0,0,0,0.55)]
  [&.is-stomp.is-on]:[background:linear-gradient(170deg,#1f3527,#15241b_55%,#101813)] [&.is-stomp.is-on]:[box-shadow:inset_0_0_0_1.5px_rgba(77,255,142,0.55),inset_0_1px_0_rgba(190,255,215,0.18),0_0_24px_rgba(77,255,142,0.14),0_10px_24px_rgba(0,0,0,0.55)]
  [&.is-green]:[background:linear-gradient(170deg,#1f3527,#15241b_55%,#101813)] [&.is-green]:[box-shadow:inset_0_0_0_1.5px_rgba(77,255,142,0.55),inset_0_1px_0_rgba(190,255,215,0.18),0_0_24px_rgba(77,255,142,0.14),0_10px_24px_rgba(0,0,0,0.55)]
  [&.is-red]:[background:linear-gradient(170deg,#3a1e1b,#261412_55%,#190e0d)] [&.is-red]:[box-shadow:inset_0_0_0_1.5px_rgba(255,90,72,0.7),0_0_24px_rgba(255,75,59,0.2),0_10px_24px_rgba(0,0,0,0.55)]
  [&&]:[&.is-amber]:[background:linear-gradient(170deg,#3b3021,#241d14_55%,#17130e)] [&&]:[&.is-amber]:[box-shadow:inset_0_0_0_1.5px_rgba(255,196,77,0.7),0_10px_24px_rgba(0,0,0,0.55)]`;

export const metronomeBeatClass = `
  size-11 rounded-[50%] bg-[#2b2f35] [box-shadow:inset_0_1px_2px_rgba(0,0,0,0.8)]
  [&.is-down]:[background:#3d3220]
  [&.is-lit]:[background:#4dff8e] [&.is-lit]:[box-shadow:0_0_7px_rgba(77,255,142,0.85)] [&.is-lit]:[animation:beat-fade_0.35s_ease-out_forwards]
  [&.is-down.is-lit]:[background:#ffc44d] [&.is-down.is-lit]:[box-shadow:0_0_7px_rgba(255,196,77,0.9)]
  in-[.recMetro]:size-8
  motion-reduce:[&.is-lit]:[animation:none]`;

export const midiTableRowClass = `
  midiTableRow grid grid-cols-[minmax(0,1fr)_122px_70px_64px_64px_104px_112px_26px] items-center gap-6 py-5 pr-8 pl-12 [border-top:1px_solid_rgba(0,0,0,0.6)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.025)]
  [&.is-head]:[border-top:0] [&.is-head]:pt-7 [&.is-head]:pb-6 [&.is-head]:[background:rgba(255,255,255,0.025)] [&.is-head]:font-display [&.is-head]:text-[11px] [&.is-head]:font-bold [&.is-head]:tracking-[0.14em] [&.is-head]:uppercase [&.is-head]:text-faint
  [&.is-learning]:[background:rgba(242,193,78,0.07)]`;

export const autoItemClass = `
  group/autoItem flex items-center justify-between gap-10 py-5 pr-10 pl-26 border-0 rounded-[5px] [background:none] text-[12.5px] text-ink cursor-pointer text-left
  hover:[background:rgba(255,255,255,0.05)]
  [&.is-on]:[background:rgba(242,193,78,0.16)] [&.is-on]:[box-shadow:inset_0_0_0_1px_rgba(242,193,78,0.45)]
  [&.is-slot]:pl-10 [&.is-slot]:justify-start`;

export const stripBtnClass = `
  w-24 h-22 p-0 border-0 rounded-[3px] cursor-pointer font-display text-[12px] font-extrabold text-[#8f96a2] [background:linear-gradient(#383b42,#212328)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.13),0_2px_3px_rgba(0,0,0,0.7),0_0_0_1px_#000]
  active:[transform:translateY(1px)] [&&]:active:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.08),0_1px_1px_rgba(0,0,0,0.7),0_0_0_1px_#000]
  [&.is-blank]:inline-block [&.is-blank]:[background:rgba(0,0,0,0.18)] [&.is-blank]:[box-shadow:inset_0_1px_2px_rgba(0,0,0,0.6)] [&.is-blank]:cursor-default
  [&.is-solo.is-on]:text-[#2b2000] [&.is-solo.is-on]:[background:linear-gradient(#ffd977,#d9a21f)] [&.is-solo.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.6),0_0_10px_rgba(255,196,60,0.6),0_0_0_1px_#000]
  [&&]:[&.is-mute.is-on]:text-[#fff0ec] [&&]:[&.is-mute.is-on]:[background:linear-gradient(#e4513f,#a32518)] [&&]:[&.is-mute.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.35),0_0_10px_rgba(240,80,60,0.55),0_0_0_1px_#000]
  [&&&]:[&.is-invert.is-on]:text-[#eaf5ff] [&&&]:[&.is-invert.is-on]:[background:linear-gradient(#4f9dea,#1f5fa8)] [&&&]:[&.is-invert.is-on]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.4),0_0_10px_rgba(74,163,255,0.55),0_0_0_1px_#000]`;

export const presetsItemClass = `
  flex items-center gap-8 w-full py-6 px-10 border-0 rounded-[6px] [background:none] text-[#cfcbc2] text-left text-[12.5px] cursor-pointer [transition:background-color_0.12s,color_0.12s]
  [&_svg]:flex-none [&_svg]:text-faint
  hover:[background:rgba(255,255,255,0.05)]
  [&.is-on]:[background:rgba(242,193,78,0.12)] [&.is-on]:text-[#f4e3b5]
  [&.is-on]:[&_svg]:text-path`;

export const presetsRowClass = `
  group/presetsRow grid grid-cols-[36px_minmax(150px,2.2fr)_minmax(96px,0.8fr)_minmax(0,1.2fr)_minmax(0,1.3fr)_minmax(0,0.9fr)] items-center min-h-44 [border-bottom:1px_solid_rgba(255,255,255,0.035)] cursor-pointer [transition:background-color_0.1s]
  [&&&]:in-[.presetsBody]:hover:[background:rgba(255,255,255,0.035)]
  [&&]:[&.is-current]:[background:linear-gradient(90deg,rgba(242,193,78,0.15),rgba(242,193,78,0.03)_70%)] [&&]:[&.is-current]:[box-shadow:inset_3px_0_0_var(--path)]
  [&.is-head]:min-h-32 [&.is-head]:pr-9 [&.is-head]:cursor-default [&.is-head]:[background:#17181c] [&.is-head]:[border-bottom:1px_solid_#000] [&.is-head]:[box-shadow:0_1px_0_rgba(255,255,255,0.04)]
  [@media_(max-width:_1180px)]:grid-cols-[34px_minmax(130px,2fr)_minmax(92px,0.8fr)_minmax(0,1.2fr)_minmax(0,1.2fr)]`;

export const recMiniClass = `
  h-22 min-w-22 py-0 px-6 cursor-pointer [border:1px_solid_#000] rounded-[5px] text-muted text-[11px] font-bold [background:linear-gradient(#34373e,#24262b)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08)]
  hover:text-ink
  [&.is-on]:text-[#ffc44d]`;

export const recRegionClass = `
  absolute top-1 bottom-1 rounded-[3px] cursor-grab opacity-45
  [&.is-on]:opacity-100
  [&.is-loop]:[background:linear-gradient(#41c977,#23894b)] [&.is-loop]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.35),0_0_6px_rgba(77,255,142,0.25)]
  [&.is-punch]:[background:linear-gradient(#e2574a,#9e2a20)] [&.is-punch]:[box-shadow:inset_0_1px_0_rgba(255,255,255,0.3),0_0_6px_rgba(255,75,59,0.25)]
  before:content-[''] before:absolute before:top-0 before:bottom-0 before:w-6 before:cursor-ew-resize before:-left-3
  after:content-[''] after:absolute after:top-0 after:bottom-0 after:w-6 after:cursor-ew-resize after:-right-3`;

export const toolBtnClass = `
  h-28 min-w-30 py-0 px-7 inline-flex items-center justify-center gap-5 [background:linear-gradient(#2e3137,#212328)] [border:1px_solid_#08080a] rounded-[5px] cursor-pointer text-[#c9c5bc] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08),0_1px_2px_rgba(0,0,0,0.5)] [transition:color_0.15s,filter_0.15s,transform_0.1s_var(--ease-out)]
  hover:not-disabled:text-ink hover:not-disabled:[filter:brightness(1.18)]
  active:not-disabled:[transform:translateY(1px)] active:not-disabled:[box-shadow:inset_0_1px_3px_rgba(0,0,0,0.6)]
  disabled:opacity-35 disabled:cursor-default
  [&.is-on]:text-path [&.is-on]:[background:linear-gradient(#1b1c20,#24262b)] [&.is-on]:[box-shadow:inset_0_1px_3px_rgba(0,0,0,0.7),0_1px_0_rgba(255,255,255,0.05)]
  [&.is-on]:[&_svg]:[filter:drop-shadow(0_0_4px_rgba(242,193,78,0.6))]
  [&.is-text]:font-display [&.is-text]:font-bold [&.is-text]:text-[12.5px] [&.is-text]:tracking-[0.06em]
  [@media_(max-width:_1180px)]:[&.is-text]:[&_span]:hidden`;

export const tunerArrowClass = `
  size-0 [border-top:11px_solid_transparent] [border-bottom:11px_solid_transparent] [transition:filter_0.1s]
  [&.is-flat]:[border-left:19px_solid_#2a1110]
  [&.is-sharp]:[border-right:19px_solid_#2a1110]
  [&.is-flat.is-lit]:[border-left-color:#ff4b3b] [&.is-flat.is-lit]:[filter:drop-shadow(0_0_6px_rgba(255,75,59,0.85))]
  [&.is-sharp.is-lit]:[border-right-color:#ff4b3b] [&.is-sharp.is-lit]:[filter:drop-shadow(0_0_6px_rgba(255,75,59,0.85))]
  in-[.tunerWindow]:[border-top-width:8px] in-[.tunerWindow]:[border-bottom-width:8px]
  in-[.tunerWindow]:[&.is-flat]:[border-left-width:14px]
  in-[.tunerWindow]:[&.is-sharp]:[border-right-width:14px]`;

export const tunerLedClass = `
  [fill:#171a1d] [stroke:rgba(255,255,255,0.04)] [stroke-width:1]
  [&.is-lit]:[stroke:none]
  [&.is-green]:[fill:#6dffa6]
  [&&]:[&.is-amber]:[fill:#ffcc4d]
  [&&]:[&.is-red]:[fill:#ff4b3b]`;

export const menuClass = `
  fixed z-100 min-w-190 p-5 rounded-[8px] max-h-[calc(100vh_-_12px)] overflow-y-auto [box-sizing:border-box] bg-[rgba(32,34,39,0.97)] [backdrop-filter:blur(10px)] [box-shadow:0_0_0_1px_#000,inset_0_1px_0_rgba(255,255,255,0.08),0_14px_32px_rgba(0,0,0,0.6)]
  in-[.slotMenu]:relative`;

export const knobLabelClass = `
  group-[.is-four]/micChannelKnobs:text-[8px] group-[.is-four]/micChannelKnobs:tracking-[0.06em]`;

export const menuHeadingClass = 'px-10 pt-8 pb-3 font-display text-[11.5px] font-bold tracking-[0.14em] uppercase text-faint';

export const iconBtnClass = `
  size-26 rounded-[5px] [border:1px_solid_transparent] [background:none] cursor-pointer text-[18px] leading-none text-muted inline-grid place-items-center [transition:color_0.15s,background-color_0.15s]
  [&&]:hover:not-disabled:text-ink hover:not-disabled:[background:rgba(255,255,255,0.06)]
  disabled:opacity-30 disabled:cursor-default
  [&&]:in-[.autoMidMove]:w-30 [&&]:in-[.autoMidMove]:h-26`;

export const modalMessageClass = 'm-0 leading-[1.55] text-[#d8d4cb] text-pretty';

export const fieldClass = `
  w-full py-6 px-10 [background:var(--well)] [border:1px_solid_#000] rounded-[6px] text-ink [font:inherit] [box-shadow:var(--recess)] [outline:none]
  focus:border-[#5a4511] focus:[box-shadow:var(--recess),0_0_0_2px_rgba(242,193,78,0.25)]
  placeholder:text-faint
  [&.is-area]:[resize:vertical] [&.is-area]:min-h-46 [&.is-area]:leading-[1.4]
  in-[.midiPanelChannel]:w-76 [&&]:in-[.midiPanelChannel]:py-4 [&&]:in-[.midiPanelChannel]:px-6
  [&&]:in-[.midiTableRow]:py-4 [&&]:in-[.midiTableRow]:px-6 in-[.midiTableRow]:text-[12px]
  [&&]:in-[.midiNumber]:w-full in-[.midiNumber]:tabular-nums
  [&&&&]:group-[.is-suffixed]/midiNumber:pr-20
  [&&&]:in-[.midiProgramsRow]:py-4 [&&&]:in-[.midiProgramsRow]:px-6 [&&]:in-[.midiProgramsRow]:text-[12px]
  [&&&]:in-[.metronomeField]:w-auto [&&&&]:in-[.metronomeField]:py-3 [&&&&]:in-[.metronomeField]:px-6 [&&&]:in-[.metronomeField]:text-[11.5px]
  [&&&]:in-[.recGroup]:w-auto [&&&&]:in-[.recGroup]:py-3 [&&&&]:in-[.recGroup]:px-6 [&&&]:in-[.recGroup]:text-[11.5px]
  [&&&&]:in-[.liveSetupSwitch]:w-96 in-[.liveSetupSwitch]:flex-none`;

export const selectorRowClass = `
  group/selectorRow flex items-center my-1 mx-6 rounded-[7px] [transition:background-color_0.12s]
  hover:[background:rgba(255,255,255,0.05)]`;

export const gearTileClass = `
  group/gearTile flex flex-col items-center gap-3 w-full min-w-0 h-full pt-6 pb-7 px-4 [box-sizing:border-box] [border:1px_solid_transparent] rounded-[7px] cursor-grab [transition:background-color_0.12s,border-color_0.12s]
  hover:[background:rgba(255,255,255,0.06)] active:cursor-grabbing
  [&.is-current]:border-[#a8741c] [&.is-current]:[background:rgba(246,166,35,0.13)]`;

export const gearTileNameClass = `
  text-[11.5px] leading-[1.2] text-center text-pretty text-[#aeb1b8]
  group-hover/gearTile:text-ink group-[.is-current]/gearTile:text-[#ffd98f]`;

export const cabPartClass = `
  group/cabPart relative [&&]:py-7 [&&]:px-8
  [&.is-mic]:gap-10 [&.is-mic]:py-6 [&.is-mic]:px-8 [&&]:[&.is-mic]:gap-8`;

export const cabPartArtClass = `
  flex-none w-62 h-50 grid place-items-center
  [&_svg]:block
  [&.is-speaker]:[&_img]:size-46 [&.is-speaker]:[&_img]:[filter:drop-shadow(0_2px_3px_rgba(0,0,0,0.7))]
  [&.is-mic]:w-34
  [&&]:[&.is-mic]:[&_svg]:h-56 [&&]:[&.is-mic]:[&_svg]:w-20 [&.is-mic]:[&_svg]:[transform:rotate(-24deg)] [&&]:[&.is-mic]:[&_svg]:[filter:drop-shadow(2px_3px_2px_rgba(0,0,0,0.6))]
  [&&]:[&.is-room]:[&_img]:w-62 [&&]:[&.is-room]:[&_img]:h-40 [&.is-room]:[&_img]:rounded-[4px] [&.is-room]:[&_img]:[box-shadow:0_0_0_1px_#000,0_2px_4px_rgba(0,0,0,0.6)]`;

export const selectorNameClass = `
  truncate font-semibold text-[12.5px] text-ink
  group-[.is-mic]/cabPart:flex-1 group-[.is-mic]/cabPart:whitespace-normal group-[.is-mic]/cabPart:leading-[1.2]
  group-[.is-on]/cabPart:text-[#f7d27a]`;

export const selectorDescClass =
  'text-[11px] text-muted leading-[1.3] [display:-webkit-box] [-webkit-line-clamp:2] [-webkit-box-orient:vertical] overflow-hidden';

export const cabPartWhereClass =
  'flex-none ml-auto py-2 px-7 rounded-[9px] text-[10.5px] font-bold tracking-[0.04em] text-[#1c1505] [background:linear-gradient(#f7d27a,#d9a531)]';

export const selectorSearchClass = `
  py-6 px-10 [background:var(--well)] [border:1px_solid_#000] rounded-[6px] text-ink [font:inherit] [box-shadow:var(--recess)] [outline:none]
  focus:border-[#5a4511] focus:[box-shadow:var(--recess),0_0_0_2px_rgba(242,193,78,0.25)]
  placeholder:text-faint`;

export const segClass = `
  group/seg flex flex-1 [background:var(--well)] rounded-[6px] p-2 gap-2 [box-shadow:var(--recess)]
  [&.is-inline]:flex-none [&.is-inline]:w-[max-content]
  [&&&]:group-[.is-search]/presetsCol:flex-none`;

export const importReportCellClass = `
  group/importReportCell flex flex-col gap-3 min-w-0
  [&.is-quiet]:text-[#7f838b]
  [&&]:[&.is-kept]:text-[#8fd694]`;

export const importReportNameClass = `
  text-[#f1ede4] font-semibold text-[13px] [overflow-wrap:anywhere]
  [&.is-none]:text-[#ffb27a]
  group-[.is-skipped]/importReportRow:group-first/importReportCell:text-[#b9b5ac]`;

export const importReportDetailClass = `
  text-[#9d9a92] text-[11.5px] text-pretty [overflow-wrap:anywhere]
  empty:hidden`;

export const importReportSetClass = `
  importReportSet group/importReportSet flex flex-col gap-4
  [.importReportSet+&]:mt-5`;

export const importReportSetLabelClass = `
  font-display font-bold text-[10px] tracking-[0.1em] uppercase text-[#8fd694]
  group-[.is-missed]/importReportSet:text-[#ffb27a]`;

export const importReportTagClass = 'py-0 px-5 rounded-[3px] bg-[rgba(255,255,255,0.07)] text-[#a9a59c] text-[10.5px] leading-[1.6] tracking-[0.03em]';

export const liveIconClass = `
  size-30 grid place-items-center p-0 cursor-pointer [border:1px_solid_#000] rounded-[7px] text-muted [background:linear-gradient(#34373e,#24262b)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.08)]
  hover:text-ink`;

export const liveBankClass = `
  self-center w-34 h-64 grid place-items-center p-0 cursor-pointer [border:1px_solid_#000] rounded-[8px] text-muted [background:linear-gradient(#2b2d33,#1b1c20)] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.07),0_3px_8px_rgba(0,0,0,0.5)]
  hover:text-ink`;

export const livePadSwitchClass =
  'size-24 flex-none grid place-items-center rounded-[50%] font-display text-[14px] font-extrabold text-[#1a1b1d] [background:radial-gradient(circle_at_38%_30%,#f5f6f7,#b5b9be_45%,#6c7076)] [box-shadow:0_0_0_2px_#0b0c0d,0_2px_4px_rgba(0,0,0,0.7)]';

export const livePadNameClass = `
  flex-1 min-h-0 mt-6 overflow-hidden font-display text-[length:clamp(22px,2.6vw,38px)] font-bold leading-[1.05] tracking-[0.02em] text-[#d9d3c6] [display:-webkit-box] [-webkit-line-clamp:2] [-webkit-box-orient:vertical] [align-content:center] text-balance
  [&&]:group-[.is-empty]/livePad:text-[#4a4d55] group-[.is-empty]/livePad:font-semibold
  [&&]:group-[.is-preset.is-current]/livePad:text-[#ffe2a8] group-[.is-preset.is-current]/livePad:[text-shadow:0_0_16px_rgba(255,190,90,0.35)]
  [&&]:group-[.is-stomp.is-on]/livePad:text-[#d4ffe3]
  group-[.is-green]/livePad:text-[#d4ffe3]`;

export const livePadHoldClass = `
  text-[10.5px] font-semibold tracking-[0.06em] uppercase text-[#6f737c]
  [@media_(max-height:_700px)]:hidden`;

export const livePadStateClass = `
  flex-1 font-display text-[13px] font-bold tracking-[0.16em] uppercase text-faint
  [&&]:group-[.is-stomp.is-on]/livePad:text-[#5fd487]
  group-[.is-green]/livePad:text-[#5fd487]
  group-[.is-red]/livePad:text-[#ff8a7c]
  [&&]:group-[.is-amber]/livePad:text-[#ffc44d]`;

export const liveTakeoverClass = `
  group/liveTakeover [grid-column:1] [grid-row:1_/_3] relative flex flex-col items-center justify-center gap-14 border-0 rounded-[16px] text-ink bg-[rgba(0,0,0,0.3)] [box-shadow:inset_0_1px_6px_rgba(0,0,0,0.8),0_1px_0_rgba(255,255,255,0.05)]
  [&.is-tap]:cursor-pointer [&.is-tap]:overflow-hidden`;

export const liveTakeoverHintClass = 'm-0 text-[13px] font-semibold tracking-[0.08em] uppercase text-faint';

export const formRowClass = `
  grid grid-cols-[86px_minmax(0,1fr)] [align-items:start] gap-12
  in-[.liveSetupOptions]:grid-cols-[60px_minmax(0,1fr)] in-[.liveSetupOptions]:items-center
  in-[.liveSetupExp]:grid-cols-[60px_minmax(0,1fr)] in-[.liveSetupExp]:items-center`;

export const formLabelClass = 'pt-6 text-right text-[12px] font-semibold text-muted';

export const looperClass = `
  [grid-column:1] [grid-row:3] relative grid grid-cols-[minmax(356px,1fr)_372px_minmax(356px,1fr)] gap-14 min-w-0 overflow-x-auto overflow-y-hidden min-h-214 py-14 px-18 [border-top:1px_solid_#000] bg-[#24262b] [background-image:linear-gradient(180deg,rgba(255,255,255,0.07),rgba(255,255,255,0)_22%,rgba(0,0,0,0.3))] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.12),inset_0_8px_16px_-8px_rgba(0,0,0,0.7)]
  [&.is-loading]:grid [&.is-loading]:place-items-center [&.is-loading]:grid-cols-[1fr] [&.is-loading]:text-muted [&.is-loading]:text-[12px]`;

export const loopButtonDotClass = `
  size-13 rounded-[50%] bg-[#b3302c] [box-shadow:inset_0_1px_1px_rgba(255,255,255,0.4)]
  [&&]:group-[.is-recording]/loopButton:[background:#ff4b3b] group-[.is-recording]/loopButton:[box-shadow:0_0_6px_rgba(255,75,59,0.9)]
  [&.is-dub]:[background:linear-gradient(90deg,#ff4b3b_50%,#2fbf6a_50%)]`;

export const metronomeRowClass = `
  flex items-center gap-10
  [&.is-settings]:gap-8`;

export const metronomeSwitchClass =
  'flex items-center gap-7 h-26 py-0 px-10 [border:1px_solid_#000] rounded-[6px] cursor-pointer [background:linear-gradient(#3a3d44,#26282d)] text-ink [box-shadow:inset_0_1px_0_rgba(255,255,255,0.1)] font-display text-[12px] font-bold tracking-[0.12em] uppercase';

export const metronomeBeatsClass = `
  flex gap-5 flex-1
  in-[.recMetro]:flex-none
  [@container_(max-width:_1060px)]:in-[.recMetro]:hidden`;

export const metronomeFieldClass = 'metronomeField flex items-center gap-6 text-[11px] font-semibold text-muted';

export const loopMeterClass = `
  w-6 h-128 rounded-[3px] bg-[#050506] overflow-hidden flex items-end [box-shadow:inset_0_1px_2px_#000]
  [&_span]:w-full [&_span]:[background:linear-gradient(0deg,#1f8f48,#5fd474_70%,#e8c547)] [&_span]:[transition:height_0.05s_linear]
  [&_span.is-clip]:[background:var(--danger)]`;

export const midiPanelLeadClass = `
  m-0 text-muted text-[12px] leading-[1.5] text-pretty
  [&.is-row]:flex [&.is-row]:items-center [&.is-row]:justify-between [&.is-row]:gap-16`;

export const autoPaneClass = 'flex flex-col min-h-0 rounded-[8px] overflow-hidden [background:var(--well)] [box-shadow:var(--recess)] [border:1px_solid_#000]';

export const autoPaneHeadClass =
  'py-7 px-12 font-display text-[11px] font-bold tracking-[0.14em] uppercase text-faint [background:linear-gradient(#26272b,#1d1e21)] [border-bottom:1px_solid_#000]';

export const autoPaneListClass = 'h-330 overflow-y-auto p-4 flex flex-col gap-1';

export const mixerCheekClass = `
  w-26 bg-[#3b2214] [background-image:linear-gradient(90deg,rgba(255,255,255,0.14),transparent_30%,rgba(0,0,0,0.45)),url(/art/boards.small.webp)] [background-size:auto,480px] [background-blend-mode:normal,overlay] [box-shadow:inset_0_1px_0_rgba(255,230,200,0.25),inset_0_-2px_4px_rgba(0,0,0,0.6)]
  [&.is-left]:[border-radius:10px_0_0_10px]
  [&.is-right]:[border-radius:0_10px_10px_0] [&.is-right]:[transform:scaleX(-1)]`;

export const mixerGroupClass = `
  mixerGroup flex flex-col relative py-0 px-2
  [.mixerGroup+&]:ml-8
  [.mixerGroup+&]:before:content-[''] [.mixerGroup+&]:before:absolute [.mixerGroup+&]:before:-left-6 [.mixerGroup+&]:before:top-6 [.mixerGroup+&]:before:bottom-0 [.mixerGroup+&]:before:w-4 [.mixerGroup+&]:before:rounded-[2px] [.mixerGroup+&]:before:[background:linear-gradient(90deg,rgba(0,0,0,0.85),rgba(0,0,0,0.4)_50%,rgba(255,255,255,0.07))]`;

export const prefsItemClass = `
  flex items-center gap-20 py-13 px-0 [border-top:1px_solid_rgba(255,255,255,0.06)]
  first:[border-top:0] first:pt-2`;

export const prefsTextClass = `
  flex-1 min-w-0
  [&_h3]:mx-0 [&_h3]:mt-0 [&_h3]:mb-3 [&_h3]:text-[13.5px] [&_h3]:font-[650] [&_h3]:text-ink
  [&_p]:m-0 [&_p]:text-[12px] [&_p]:leading-[1.5] [&_p]:text-muted`;

export const presetsColClass = `
  group/presetsCol min-h-0 flex flex-col [border-right:1px_solid_#000] [box-shadow:1px_0_0_rgba(255,255,255,0.035)]
  [&.is-search]:py-10 [&.is-search]:px-8 [&.is-search]:gap-9 [&.is-search]:[background:linear-gradient(90deg,#15161a,#131417)]
  [&.is-tags]:[background:#131417]
  [&.is-results]:[border-right:0] [&&]:[&.is-results]:[background:#0e0f11]`;

export const presetsSectionTitleClass = 'px-4 pt-4 pb-0 font-display text-[12.5px] font-bold tracking-[0.14em] uppercase text-muted';

export const presetsCellClass = `
  truncate py-0 px-10 min-w-0 text-[#aaa69d] text-[12px]
  [&.is-name]:flex [&.is-name]:flex-col [&.is-name]:gap-2
  [@media_(max-width:_1180px)]:[&.is-author]:hidden`;

export const recRulerStripClass = `
  relative h-10 cursor-crosshair
  [&.is-loop]:[background:rgba(77,255,142,0.03)]
  [&.is-punch]:[background:rgba(255,75,59,0.03)]
  [&&]:hover:bg-[rgba(255,255,255,0.04)]`;

export const recClipFadeClass = `
  size-8 absolute top-0 my-0 -mx-4 cursor-ew-resize
  after:content-[''] after:absolute after:inset-1 after:rounded-[2px] after:[background:#f6f3ea] after:[box-shadow:0_0_0_1px_rgba(0,0,0,0.6)] after:opacity-0 after:[transition:opacity_0.1s]
  [&&]:group-hover/recClip:after:opacity-100
  group-[.is-selected]/recClip:after:opacity-100`;

export const recClipEdgeClass = `
  absolute top-[40%] bottom-0 w-6 cursor-ew-resize
  [&.is-start]:left-0
  [&.is-end]:right-0
  hover:[background:linear-gradient(90deg,rgba(255,255,255,0.35),transparent)]
  [&.is-end]:hover:[background:linear-gradient(270deg,rgba(255,255,255,0.35),transparent)]`;

export const recorderClass = `
  [grid-column:1] [grid-row:3] relative flex flex-col min-w-0 h-[clamp(320px,48vh,480px)] [border-top:1px_solid_#000] [outline:none] [container-type:inline-size] bg-[#0b0c0e] [box-shadow:inset_0_1px_0_rgba(255,255,255,0.05)]
  [&.is-loading]:grid [&.is-loading]:place-items-center [&.is-loading]:text-muted [&.is-loading]:text-[12px]`;

export const recGroupClass = 'recGroup flex items-center gap-6 flex-none';

export const slotMenuRuleClass = 'h-1 my-4 mx-8 bg-[rgba(255,255,255,0.12)]';

export const topBarGroupClass = `
  topBarGroup flex items-center gap-6
  [.topBarGroup+&]:pl-14 [.topBarGroup+&]:[border-left:1px_solid_rgba(0,0,0,0.55)] [.topBarGroup+&]:[box-shadow:inset_1px_0_0_rgba(255,255,255,0.045)]
  [@media_(max-width:_1180px)]:[.topBarGroup+&]:pl-10`;

export const tunerDisplayIdleClass = '[font-family:Inter,sans-serif] text-[13px] font-semibold tracking-[0.12em] uppercase text-faint';

export const tunerDisplayMutedClass = 'text-[#ff6b5e] text-[10.5px] tracking-[0.16em] uppercase [text-shadow:0_0_8px_rgba(255,75,59,0.6)]';

export const tunerDisplayGlassClass =
  'absolute inset-0 pointer-events-none rounded-[inherit] [background:linear-gradient(158deg,rgba(255,255,255,0.075),rgba(255,255,255,0)_36%),radial-gradient(ellipse_at_15%_-20%,rgba(255,255,255,0.07),transparent_55%)]';

// The window's frame: the bars, the headers and the column down the side.
export const frameClass = '[background-color:var(--frame-1)] [background-image:linear-gradient(rgba(255,255,255,0.035),rgba(0,0,0,0.18))]';
