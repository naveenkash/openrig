# Where the gear's numbers come from

This page lists the published circuits and data behind OpenRig's gear, and says which numbers are estimates. The product names are trademarks of their owners; see [TRADEMARKS.md](TRADEMARKS.md).

**How to read it.** A model here follows a circuit. It isn't a copy of one unit. Nothing here was measured on a bench or judged by ear against the real amp. Seven amps were compared with captures or recordings of real ones, each for one thing only (how low notes compress on five high-gain amps, Lamplight's level and drive, the upper limit of Porchlight's drive): the sections below say which. Schematics were read by eye, some from poor scans, and several are redraws, clones or one version out of many. Speaker and microphone curves were read off data sheets.

**What is estimated everywhere but on Porchlight and Silverbell** (which are worked out in volts from their drawings and checked against Fender's service manuals: see Porchlight in volts and Silverbell in volts, below)**:** how much signal arrives at each stage, the range of the Gain and Drive knobs, the output level, how the power supply sags, the exact shape of each clipping curve, and what the presence and depth controls do, and the bright control on every amp but the five below. Amps with no Middle, Depth or Presence knob still have ours. A stage that hardly amplifies lows (a small cathode capacitor) and a bright capacitor across a resistor are both drawn as a simple step below a frequency.

## Amps

From the drawings: the tone circuit and where it sits, how many stages follow the volume knob, which one is biased cold, and the capacitors between them.

| Model | Follows | Drawing |
|---|---|---|
| Silverbell | Fender Twin Reverb AB763 | [el34world][e] `Fender/Fender_twin_reverb_ab763_schem.pdf` |
| Porchlight | Fender Deluxe Reverb AB763 | [robrobinette.com](https://robrobinette.com/images/Guitar/Deluxe_Models/AB763_Deluxe_Reverb_Annotated_Schematic.jpg) |
| Lamplight | Fender Princeton Reverb AA1164 | [el34world][e] `Fender/Fender_princeton_reverb_aa1164_schem.pdf`. Its own six knobs, with the spring reverb and the tremolo (below) |
| Hearthlight | Fender Princeton 5F2-A | [el34world][e] `Fender/Fender_princeton_5f2a_schem.pdf` |
| Little Ember | Fender Champ 5F1 | [el34world][e] `Fender/Fender_champ_5f1_schem.pdf` |
| Haystack | Fender Deluxe 5E3 | [el34world][e] `Fender/Fender_deluxe_5e3.pdf`, [ampbooks](https://ampbooks.com/mobile/classic-circuits/fender-deluxe-5e3/) |
| Bramble | Fender Bassman 5F6-A | [el34world][e] `Fender/Fender_bassman_5f6a_schem.gif`. Worked out part by part: Bramble in volts, below |
| Glasswing | Roland JC-120 | [el34world][e] `Roland/Roland_jazz_chorus.pdf` |
| Highmoor | Hiwatt DR103, serial 903 | [hiwatt.org](https://hiwatt.org/Schematics/DR103sn903pre.gif) (serial 1489 differs) |
| Amberline | Marshall JTM45 | [el34world][e] `Marshall/Marshall_jtm45_readable.pdf`. Worked out part by part: Amberline in volts, below |
| Foxglove | Marshall 1959 Super Lead | [el34world][e] `Marshall/Marshall_jmp_superlead_100w_1959.pdf`, Unicord's sheet of July 1970. Worked out part by part: Foxglove in volts, below |
| Larkspur | Marshall 18 Watt | [drtube.com](https://www.drtube.com/schematics/marshall/18w.gif) |
| Nightjar | Marshall JCM800 2203 | [el34world][e] `Marshall/Marshall_jcm800_lead_mstvol_100w_2203.pdf` |
| Redline | Marshall Silver Jubilee 2555 | [el34world][e] `Marshall/Marshall_25aniv_silverjubilee_50_100w_2555.pdf`. Its tone circuit isn't a standard one: ours is the nearest fit |
| Chimewood | Vox AC30 Top Boost | [el34world][e] `Vox/Vox_ac30hwschematic.pdf` (a reissue); for the Normal and Vib-Trem channels the maker's 1960 drawing OS/065 (AC30/6) and the Top Boost unit's OS/010, from voxac30.org.uk and drtube.com |
| Rustwater | Orange OR120 | [el34world][e] `Orange/Orange_graphic_mkii_or120.pdf` |
| Quickthorn | Trainwreck Express | [ampgarage.com](https://ampgarage.com/forum/files/wreckxpr.pdf) (redraws, which disagree) |
| Dustbowl | Supro 1624T and S6420 | [el34world][e] `Supro/` |
| Tarpit | Sunn Model T, 1973 | [el34world][e] `Sunn/Sunn_model_t.pdf`. Worked out part by part: Tarpit in volts, below |
| Stormglass | Mesa/Boogie Mark IIC+ | [el34world][e] `Mesa_boogie/Boogie_mkiic_plus.pdf` (the hardest scan to read). Its graphic EQ isn't part of the model |
| Blackthorn | Mesa/Boogie Dual Rectifier, Rev F | [el34world][e] `Mesa_boogie/Boogie_dualrectifier.pdf` |
| Sawtooth | ENGL Powerball | [el34world][e] `Engl/Engl_powerball.pdf` |
| Skylark | Soldano SLO-100 | [el34world][e] `Soldano/Soldano_slo100.pdf` |
| Thornback | Peavey 5150 | [thetubestore.com](https://www.thetubestore.com/lib/thetubestore/schematics/Peavey/Peavey-EVH5150-Schematic.pdf) |
| Goldfinch | Dumble Overdrive Special | [el34world][e] `Dumble/Preamp.pdf` (drawings conflict, and whether they are genuine is debated) |
| Cinderblock | Randall RG100ES | [el34world][e] `Randall/Randall_rg100.PNG` |
| Undertow | Ampeg B-15N, 1968 | [drtube.com](https://drtube.com/schematics/ampeg/b15n68-jp.gif) |
| Groundswell | Ampeg SVT | [drtube.com](https://drtube.com/schematics/ampeg/svtpre-jp.gif); [its reissue's manual](https://images.static-thomann.de/pics/atg/atgdata/document/manual/svtcl_om.pdf) and [schematic](https://www.bustedgear.com/images/schematics/Ampeg_SVT-VR.pdf) for the tone controls: 40 Hz, 800 Hz (829 from its parts) and 4 kHz. How far Middle goes, 20 dB, is from the anniversary model |
| Longwave | SWR SM-400 | [el34world][e] `Swr/Swr_sm400.pdf`. Four sweepable bands are one Middle knob here |
| Switchback | Gallien-Krueger 800RB | [elektrotanya.com](https://elektrotanya.com/PREVIEWS/63463243/23432455/gallien-krueger/gallien-krueger_gk800rb_sch.pdf_1.png) (low resolution) |
| Foghorn | Acoustic 360 | **Weakest.** Second-hand, from [a description of the drawings](https://github.com/LuhOli42/OpenGuitarMultiFx/pull/144) and [a clone](https://aionfx.com/app/files/docs/360_preamp_documentation.pdf), which agree on the 411 Hz midrange. Its reach, 12.5 dB, is worked out from the parts |

Clearwater, Ironclad, Evensong and Deepwell are OpenRig's own designs.

**Low notes on the high-gain amps.** Most real high-gain heads drive low notes far less than the midrange, so a palm-muted low E stays tight. Read from the drawings alone, OpenRig's did not: low E began to compress only 2 to 8 dB later than a note at 880 Hz. Neural Amp Modeler captures of real amps, played and measured the same way, gave:

| OpenRig amp | Captures of its kind | Low E later than 880 Hz, real | Before | Now |
|---|---|---|---|---|
| Thornback | Peavey 5150 and 6505+ ([pelennor2170/NAM_models](https://github.com/pelennor2170/NAM_models)); Bugera 333 and 6262 | 17 to 26 dB | 8 | 18 |
| Nightjar | Marshall JMP 2203, four settings ([guitarlum/VoLum](https://github.com/guitarlum/VoLum)) | 9 to 16 dB | 3 | 8 |
| Skylark | Soldano SLO-100, three settings (the same collection) | 11 to 22 dB | 4 | 11 |
| Sawtooth | ENGL Powerball II, one capture ([AnthonySf/TheStringTheory](https://github.com/AnthonySf/TheStringTheory)) | 28 dB | 3 | 17 |
| Blackthorn | Mesa/Boogie Single Rectifier 50, three gains ([SimD404/ToneHuntersDream](https://github.com/SimD404/ToneHuntersDream)) | 4 to 6 dB | 6 | 6 |

The first stage of each amp but Blackthorn now gets that much less of the lows, and the gain knobs of Thornback, Nightjar and Sawtooth reach 6 dB further, because the captures were driven harder than the knob could go. On three recorded guitar parts, what an EQ cannot fix between each amp and the captures of its kind (best knob setting, mean) went from 3.8 to 3.2 dB for Thornback, 3.0 to 2.2 for Nightjar, 3.8 to 3.3 for Skylark and 4.3 to 3.5 for Sawtooth. How the captured amps' knobs were set is not known, the Rectifier is the single, not the dual, and the Powerball is one capture. The captures were only measured; none is in OpenRig. Redline has not been compared: no capture of a Jubilee was found.

**Panels.** An amp that follows a real product is getting that product's own knobs, in its order and with its printed names, for the channel the model follows. A knob the real amp lacks isn't shown and stays where its circuit has it; where the circuit has a bright capacitor and the panel no switch, the capacitor is always in. Done so far:

| Amp | Panel, left to right | Read from | Not shown, and why |
|---|---|---|---|
| Lamplight | Instruments sockets 1 and 2, Volume, Treble, Bass, Reverb, Speed, Intensity | The AA1164 drawing, and a photograph of a Princeton Reverb (Wikimedia Commons) for the word under the sockets | |
| Nightjar | Presence, Bass, Middle, Treble, Master Volume, Preamp Volume | Marshall's 2203 manual | Depth (the amp has none); its bright capacitor has no switch |
| Redline | Presence, Bass, Middle, Treble, Output Master, Input Gain | Marshall's 2555X manual; the order assumes the input is at the right, as on other Marshall heads | Depth; Lead Master and the pull switches (that channel isn't modelled) |
| Highmoor | Normal Vol, Brill Vol, Bass, Treble, Middle, Presence, Master Vol | A photograph of an early-1970s four-input DR103 (hiwatt.org) | Depth |
| Tarpit | Brite Volume, Normal Volume, Bass, Mid Range, Treble, Presence, Master Volume | A photograph of a 1973 Model T (Premier Guitar): it prints them in lower case | Depth |
| Skylark | Preamp, Bass, Middle, Treble, Master, Presence | Soldano's SLO-100 manual, which says Depth was a later addition | Depth; the Normal channel and its switches |
| Blackthorn | Master, Presence, Bass, Mid, Treble, Gain | Mesa's two-channel Dual Rectifier manual, the front-panel drawing: the socket is at the right, so the row reads from Master to Gain | Depth; the second channel; the switches on the back |
| Thornback | Pre Gain, Low, Mid, High, Post Gain, Resonance, Presence | Peavey's 5150 manual: the set is confirmed, the order is not | The rhythm channel and its switches |
| Porchlight | Sockets 1 and 2 for each channel. Normal: Volume, Treble, Bass. Vibrato: Volume, Treble, Bass, Reverb, Speed, Intensity | A photograph of a 1965 Deluxe Reverb (Wikimedia Commons) and Fender's manual for the reissue | Middle is a fixed 6.8k in both channels; the Vibrato channel's 47 pF bright capacitor has no switch |
| Silverbell | Sockets 1 and 2 for each channel. Normal: Bright, Volume, Treble, Middle, Bass. Vibrato: Bright, Volume, Treble, Middle, Bass, Reverb, Speed, Intensity | A photograph of a 1965 Twin Reverb (Wikimedia Commons) and Fender's manual for the reissue | |
| Glasswing | Bright, Volume, Treble, Middle, Bass | Roland's JC-120 manual | Distortion, Reverb and the chorus and vibrato: not modelled |
| Hearthlight | Tone, Volume | The field guide, narrow-panel Princeton | The old Bright switch: on the real amp that capacitor is part of Tone |
| Little Ember | Volume | The field guide, narrow-panel Champ | Everything else: the real amp has one knob |
| Haystack | Tone, Volume 1, Volume 2 | A photograph of an original's chassis and Fender's layout drawing: Tone, Volume, Volume in that order. What an original prints over the two volumes wasn't read | |
| Larkspur | Tone, Volume | Marshall's 1974X manual, channel 1 | The tremolo channel, with its Speed and Intensity |
| Bramble | Presence, Middle, Bass, Treble, Vol. Bright, Vol. Normal | [Fender's '59 Bassman reissue manual](https://manualslib.mx/manual/340452/Fender-59-Bassman.html?page=6) numbers them Presence, Middle, Bass, Treble, Volume Bright, Volume Normal (the reissue, not an original) | |
| Amberline | Presence, Bass, Middle, Treble, Loudness 1, Loudness 2 | Marshall's handbook for the reissue (2245): High Treble is printed over Loudness 1 and Normal over Loudness 2. No 1960s panel was checked | Its bright capacitor has no switch |
| Foxglove | Presence, Bass, Middle, Treble, Loudness 1, Loudness 2 | Marshall's handbook for the reissue (1959SLP): the same row as the JTM45. No 1960s panel was checked | |
| Chimewood | Speed, Vib-Trem, Vib-Trem Volume, Normal Volume, Brilliant Volume, Treble, Bass, Cut | a photograph of the top panel, and OS/065 | The six input sockets: the guitar is in all three channels at once, as with leads looped between them. The vibrato's foot pedal is a switch on the panel, off as a new amp stands |
| Quickthorn | Bright, Volume, Treble, Mid, Bass, Presence | [The maker's brochure](https://trainwreck.com/brochure.html) numbers them in this order. The switch is drawn with the other switches at the right | The switch's third position |
| Rustwater | Bass, Treble, HF Drive, Gain | [Orange Field Guide](http://www.orangefieldguide.com/graphic_page.htm): FAC, Bass, Treble, H.F. Drive (presence), Gain; no master | F.A.C.: its six capacitors are on the drawing (68 nF alone, then 4.4 nF, 2.3 nF, 1.1 nF, 530 pF and 200 pF in series), but not the resistance they work into |
| Stormglass | Treble, Bass, Middle, Lead Drive, Lead Master, Presence | [Mesa's Mark IIC+ manual](https://www.gibson.com/cdn/shop/files/135420-MarkIICplus_241127_4fbb314e-10cd-4955-9a05-5882d432e5e0.pdf): Volume 1, Treble, Bass, Middle, Master 1, Lead Drive, Lead Master, then the equaliser | Volume 1, Master 1, the pull switches, and the graphic equaliser (80, 240, 750, 2200 and 6600 Hz, about 12 dB each way), which is a separate unit here |
| Dustbowl | Volume, Tone | [Supro's Thunderbolt manual](https://www.suprousa.com/uploads/supro/2020/11/S6420_Thunderbolt_Manual.pdf) (a reissue); the original is described as two jacks, two knobs and a switch | |
| Sawtooth | Gain, Bass, Middle, Treble, Presence, Depth Punch, Master | The first Powerball's manual (an archived copy), lead channel; Presence and Depth Punch are on the row above | The second gain channel, the Bottom and open/focused buttons, the lead volume |
| Groundswell | Volume, Treble, Midrange, Bass, Ultra Hi, 1·2·3, Ultra Lo | Ampeg's SVT-VR manual (a reissue), channel one: the midrange switch's 220 Hz, 800 Hz and 3 kHz. Ultra Lo is two filters that meet the figures in [Ampeg's SVT-CL manual](https://ampeg.com/support/manuals/svt_cl) (+2 dB at 40 Hz, -10 dB at 500 Hz); the 1972 drawing's own network (150k, 150k and 2 nF beside 2 nF, 2 nF and 820k + 68k) could not be traced with certainty and, as read, does not give those figures | The switch's Bass Cut side (no published figure) |

With the capacitor in and no Depth lift, Nightjar and Skylark were compared again with the captures of their kind on a guitar part: 2.11 to 1.98 dB and 3.98 to 3.86 dB (lower is closer). Highmoor and Tarpit have no capture to compare with.

**Amps with no master volume.** With the Master knob gone the power stage is always driven as hard as `powerGainDb` says, so that number was measured: each amp was played at five power-stage drives and seven volumes, and compared with captures of its own kind on how much each input level is compressed and how strong the second and third harmonics are (lower is closer; the old Master position is given because that is how the drive was stepped).

| Amp | Captures (from [namstack-oss](https://github.com/0xtam225/namstack-oss) unless said) | Score at Master 2, 4, 6, 8, 10 | Drive chosen |
|---|---|---|---|
| Amberline | A 1964 JTM45; a 1966 Bluesbreaker | 9.2, 8.3, **7.8**, 8.7, 10.0 and 9.5, 8.2, **6.2**, 6.3, 7.0 | −2.4 dB then; since worked out from its drawing (Amberline in volts), and not scored against the captures again |
| Foxglove | A 1968 Super Lead; a 1959 reissue | 18.5, 17.8, 16.1, 13.1, **10.5** and 18.8, 18.1, 16.1, 12.9, **10.5** | 14 dB then; since worked out from its drawing (Foxglove in volts), and not scored against the captures again |
| Bramble | A 5F6-A, channels jumpered | 8.2, 8.2, **7.2**, 7.3, 8.5 | −1.8 dB then; since worked out from its drawing (Bramble in volts), and not scored against the capture again |
| Haystack | A 1957 5E3 | 8.4, 7.7, 7.9, **7.4**, 7.5 | 7.2 dB. The scores are nearly level: weak evidence |
| Chimewood | A 1964 AC30 Top Boost | 11.2, 9.5, 6.7, **6.6**, 7.0 | 5.6 dB |
| Porchlight | A Deluxe Reverb reissue; the one used for Lamplight | 6.7, **6.6**, 6.9, 7.9, 8.8 and **7.4**, 7.6, 7.5, 8.0, 8.6 | −2.4 dB (Master 6). Both captures are clean, so they only say the drive is not higher than this |
| Silverbell | A 1967 Twin Reverb (from the earlier set) | 6.9, 6.9, 6.4, **5.9**, 6.2 | 0.8 dB |
| Groundswell | An SVT with its 8x10, driven | 10.7, 10.7, 10.4, **10.4**, 11.4 | 5.6 dB. A poor match at every setting: weak evidence |
| Glasswing | A JC-120, miked | 12.9, 12.9, 12.9, 12.8, 12.8 | The drive makes no difference, as expected of a transistor power stage that isn't overdriven; left where Master 5 had it |

**Foxglove against its captures, note by note.** With the old bright, the two captures compressed an 880 Hz note about 7 dB more than Foxglove at every level, a 3.5 kHz note 3 to 10 dB more, and an 82 Hz note 4 to 6 dB less. More drive doesn't close that: 6 dB more before the tubes scored 10.5 and 10.4 against 10.5 and 10.5, and 6 dB more into the power stage scored worse, 11.2 and 11.2. With the bright capacitor computed (below) the 82 Hz note is within 1 to 3 dB and the others are where they were. What is left depends on where those two amps' tone knobs stood and on whether a speaker is in the captures, and their pages say neither, so it was not fitted.

**Bright capacitors.** On five amps the drawing has a capacitor across the upper part of the volume pot: 5 nF on Foxglove, 500 pF on Amberline, 100 pF on Bramble, 120 pF behind Silverbell's two Bright switches and 47 pF, with no switch, on Porchlight's Vibrato volume. These are now that circuit: the pot's lower part over its upper part and the capacitor side by side, a step that rises from 1 / (2π × the upper part × the capacitor) by exactly as much as the pot is turned down, so it is gone with the volume at 10. Before, each was a shelf at 1.2 kHz of a size that was chosen. Tests hold each amp to the computed figure at 110 Hz and 4 kHz. What the step takes from the model and not from a drawing: how much the pot passes at each number on the knob, which is the model's own volume range; the pots are taken as 1M and what they feed as no load. Scored against the captures before and after (lower is closer): Amberline 7.79 and 6.21, then 7.87 and 6.43; Foxglove 10.49 and 10.46, then 10.09 and 10.54; Bramble 7.20, then 7.19; Porchlight 8.15 and 7.55, then 8.07 and 7.56 with the treble step of its Vibrato channel as well; Silverbell 9.19, then 9.05. The captures can't tell the old from the new: most were best matched with the volume near 10, where the capacitor does nothing. Each of the five was trimmed again to −14 dBFS, and the nine factory presets that use Amberline were set again to −16 dBFS on the test guitar (they had dropped 2 to 5 dB).

**Looked for and not found** (searched in December 2026): the setting of the AC30 vibrato's preset, which one source says was chosen for each amp when it was built; and a measured clipping point or gain for a 1959 or a JTM45. So those two stay as they were, unverified. (The tremolos and the reverb's level have since been worked out: Tremolo and Reverb under Porchlight in volts, and Lamplight in volts.) Captures of a real tweed Princeton, Champ, 18 Watt or Trainwreck were not found either (clones and replicas only); real ones of an OR120, a 1624T, a DR103 and a Model T are listed on tone3000.com, whose licence doesn't allow passing them on, and were not fetched.

No capture of an 18 Watt or a Trainwreck was found in the collections searched, so Larkspur and Quickthorn keep the drive they had with Master at 5, its old default: they sound as before, and that figure is not measured. (Hearthlight and Little Ember are worked out from their drawings now: Hearthlight in volts, Little Ember in volts.) Each changed amp was trimmed again to −14 dBFS at Volume 5.

Porchlight's and Silverbell's tremolo is a lamp and a light-dependent resistor that pull the Vibrato channel down before it meets the Normal channel (Tremolo, under Porchlight in volts). Lamplight's sways its power tubes' bias (Lamplight in volts). How loud the springs are at 10 is under Reverb, under Porchlight in volts.

Six amps have a second volume for the channel their drawing calls Normal: Bramble, Amberline, Foxglove, Tarpit, Highmoor and Haystack. In each the two channels meet before the tubes they share, so the Normal one is the bright one with a filter and a level in front, and both overdrive together. The filter is what the drawing's parts give for Normal against bright with both volumes at noon (audio pots as a square law; Tarpit's are marked linear), fitted with two shelves to within 0.35 dB, and tests hold each amp to it at 110 Hz and 4 kHz:

| Amp | Drawing | Normal against bright: 110 Hz, 1 kHz, 4 kHz | Why |
|---|---|---|---|
| Bramble | [el34world][e] `Fender/Fender_bassman_5f6a.pdf` | 0, 0, 0 dB, less the bright volume's 100 pF | The two halves are alike |
| Amberline | [el34world][e] `Marshall/Marshall_jtm45_readable.pdf` (the 2001 reissue drawing) | Solved with the whole circuit now (Amberline in volts): −0.3, −11.3 and −27.7 dB at 110 Hz, 1 kHz and 4 kHz, each channel alone at 5 | 500 pF across the first volume and 500 pF across its mixing resistor |
| Foxglove | [el34world][e] `Marshall/Marshall_jmp_superlead_100w_1959.pdf`, the July 1970 sheet | Solved with the whole circuit now (Foxglove in volts) | 820 Ω, 250 µF and 22 nF where the bright half has 2.7k, 0.68 µF and 2.2 nF; 500 pF across the bright mixer |
| Tarpit | [el34world][e] `Sunn/Sunn_model_t.pdf`, 1973 | Solved with the whole circuit now (Tarpit in volts): −0.1 and −15.2 dB at 110 Hz and 4 kHz, each volume alone at 5 | 470 pF across the bright mixing resistor, against the grid's own capacitance |
| Highmoor | [el34world][e] `Hiwatt/Hiwatt.pdf`, the 1979 preamp sheet, and the 1995 one | +9.2, +0.1, −3.0 dB | 22 nF into its volume against 1 nF; no capacitor under its second tube |
| Haystack | [el34world][e] `Fender/Fender_deluxe_5e3.pdf` | Solved with the whole circuit now (Haystack in volts): −1.0 and −5.9 dB at 110 Hz and 4 kHz, each volume alone at 5 | The tone control's 500 pF goes to the other volume |

What this leaves out: on the real amps the two volumes load each other, so turning one changes the other's level and tone (most of all on the 5E3); on Highmoor each is still the noon figure at every setting, and the other five are solved as their drawings wire them. The model's own brightness, which fades as the bright volume rises, stands for the capacitor on that volume; it was not refitted. The 12AY7 in the two tweed amps was first taken as gain 44 and 25k; [RCA's sheet](https://frank.pocnet.net/sheets/049/1/12AY7.pdf) gives 40 and 22.8k, and with those every figure in the table is the same to 0.1 dB. No recording of a real Normal channel was measured.

Porchlight and Silverbell have their Normal channel, computed from the AB763 drawings ([el34world][e] `Fender/Fender_deluxe_reverb_ab763.pdf` and `Fender/Fender_twin_reverb_ab763.pdf`). It has the Vibrato channel's first tube, tone controls, volume and second tube, then goes through 47 nF and 220k straight to the phase inverter, upside down beside the other. The Vibrato channel instead loses 27 dB in the 3.3M that lets the reverb in (against 220k and 470k to ground) and gains 35 dB in the tube after it: with every knob alike the Normal channel is 8.3 dB under it at 1 kHz and 8.0 dB under at 110 Hz, the same in both amps, and a test holds the model there. Its tone controls are the same network with their own knobs; the Twin's has its own 120 pF bright switch. Left out: its two tubes are modelled clean, so it overdrives only in the power stage; the wiring's own capacitance, which no drawing gives. The 10 pF across the 3.3M lifts the Vibrato channel's treble against it, and the tube after the 3.3M takes some back through its own capacitances (1.7 pF grid to plate and 1.6 pF input, from [GE's 12AX7A sheet](https://frank.pocnet.net/sheets/093/1/12AX7A.pdf), multiplied by that stage's gain as the circuit gives it): 1.6 dB more at 4 kHz and 3.8 dB more at 8 kHz than at 1 kHz. The model has that step (from 4.8 kHz, levelling off at 11 kHz) and a test holds it at both frequencies. The Normal channel has the same top-end low-passes as the Vibrato one's first two tubes, so that the difference between them is the drawing's. On Lamplight the same 3.3M and 10 pF feed a tube with feedback around it and only 470k to ground: there the tube's capacitance cancels the lift to within 0.4 dB up to 16 kHz, so nothing was added. No recording of a real Normal channel was measured.

On these three amps the lead goes in one socket, as on the real ones. The AB763 and AA1164 drawings give every channel the same input: socket 1 reaches the first tube through the two 68k in parallel with 1M to ground, and socket 2 through one 68k with the other to ground through socket 1's switch, which halves the signal (−6.0 dB, held by a test). A channel with no lead in it is silent whatever its volume. The Princeton drawing's two resistor values are too blurred to read; its wiring is the same. Left out: socket 2 loads the guitar with 136k where socket 1 loads it with 1M, which dulls a passive pickup by an amount that depends on the pickup. Their knobs are numbered 1 to 10 on the skirt and the only thing at the right of the panel is the pilot lamp, as in the photographs; the lamp is also the on-off switch here, since the real one is on the back.

Chimewood's other two channels are computed from OS/065 and OS/010 (triodes as their data sheets give them: ECC83 gain 100 and 62.5k, ECC82 gain 17 and 7.7k), and tests hold the model to the results. With every volume alike and the tone controls at noon the Normal channel is 10.1 dB under the Brilliant one at 1 kHz and 4.5 dB under at 82 Hz; the Vib-Trem channel with its oscillator stopped is 6.4 dB under the Normal one at 1 kHz and 18.6 dB under at 82 Hz, its capacitors thinning the lows. The vibrato's two networks turn a 1 kHz note 105 degrees apart; the oscillator's three speeds come out at 6.4, 8.0 and 9.5 Hz. Three things are not from the drawing. How far the oscillator rocks the modulator is a trimmer inside the amp with no setting given: it is 0.8 of full here, a choice. Which network the Vib-Trem switch shorts couldn't be read: the first is kept. And the side channels are clean: their one tube stage each and the modulator are modelled as their gain and tone only, so they overdrive only in the power stage they share. No recording of a real one's Normal or Vib-Trem channel was measured.

Chimewood's Cut is computed from its parts (4.7 nF and a 500k pot with 470k across it, between 100k plate loads and 220k grid leaks, from the reissue's drawing): a first-order cut whose corner is 246 Hz with the knob at 10, and 3.9 dB off the treble with it at 0. The drawing marks the pot A500K, an audio taper, which is modelled as a square law like the other audio pots here and the tubes' own output resistance is left out.

Imported presets: a Marshall JCM800 in an AmpliTube or Guitar Rig file now becomes Nightjar, which follows that amp and has its master volume, where it used to become Amberline.

Rustwater and Dustbowl have no master volume and no capture of their kind was found, so their drive is what Master at 5 gave: they sound as before, and that figure is not measured. Not done, and why: Undertow (with only the B-15N's Volume, Treble and Bass it measured 0.92 dB from Hearthlight, under the 1 dB the suite asks between any two amps, so it keeps the usual panel until its tone network at noon is checked against its drawing); Longwave, Foghorn and Cinderblock (the order of their controls was not found on any page that could be opened); Switchback (four tone bands and three voicing switches, where the model has three bands; the maker gives the bands as 60 Hz, 250 Hz, 1 kHz and 4 kHz but no ranges); Goldfinch (its drawings conflict and no panel was confirmed). Clearwater, Ironclad, Evensong and Deepwell follow no real amp and keep the usual panel too. Glasswing's distortion, reverb and chorus are not modelled: no drawing of that amp could be fetched (the one found is of a smaller, single-channel model).

**Combos.** An amp whose real product has its speaker in the same box is drawn as that whole box, in its proportions; its speaker is still the cab unit that comes with it. Sizes are width by height in inches.

| Amp | Size | Read from |
|---|---|---|
| Lamplight | 20 × 16 | The usual figure for a Princeton Reverb: not read from a source in this work |
| Porchlight | 24.2 × 16.9 | [Mojotone's Fender field guide](https://mojotone.com/blogs/fender-field-guide/fender-blackface-deluxe-reverb), which lists three numbers without saying which is which; read as height, width, depth |
| Silverbell | 26.1 × 20 | The same guide, Twin Reverb |
| Hearthlight | 18 × 16.75 | The same guide, narrow-panel Princeton |
| Little Ember | 13.5 × 12.5 | The same guide, narrow-panel Champ |
| Haystack | 20 × 16 | The same guide, narrow-panel Deluxe |
| Bramble | 22.5 × 23 | The same guide, narrow-panel Bassman |
| Glasswing | 29.9 × 24.5 | Roland's JC-120 manual; the height includes its casters |
| Larkspur | 24 × 21 | Marshall's 1974X manual (a reissue) |
| Chimewood | 27.7 × 22.6 | [Vox's page](https://voxamps.com/en-gb/?p=13422) for its hand-wired reissue of the 1964 amp; the 1960s cabinet's size wasn't found |

On Hearthlight, Little Ember, Haystack, Bramble, Larkspur and Chimewood the real controls are on a plate on top of the cabinet. Here they are drawn along the top of the front, where they can be seen and turned. Dustbowl stays a head: it follows a family of combos, not one cabinet. Undertow stays a head: the real one is played with its amp standing on top of the cabinet. Stormglass and Goldfinch were sold both ways.

**Lamplight** is now worked out from its drawing, part by part: see Lamplight in volts, below. The two captures of a '65 Princeton Reverb reissue it was first tuned to (from [tone3000](https://www.tone3000.com/tones/65-fender-princeton-with-various-mics-42319)) have not been compared with it again; they include a speaker and a microphone, and neither is in OpenRig.

[e]: https://el34world.com/charts/Schematics/files

## Drives and fuzzes

From the circuits: which frequencies are amplified and how that moves with Drive, the kind of clipping, and the peaks and dips after it.

| Model | Follows | Source |
|---|---|---|
| Overdrive | Ibanez TS808 | [ElectroSmash](https://www.electrosmash.com/posts/tube-screamer-analysis/) |
| Treble Boost | Dallas Rangemaster | [ElectroSmash](https://www.electrosmash.com/posts/dallas-rangemaster-analysis/) |
| Tape Boost | Echoplex EP-3 preamp | [madbean EpiPen](https://madbeanpedals.com/projects/_folders/DistBoostOD/pdf/EpiPen.pdf), a derivative |
| Open Drive | Marshall Bluesbreaker | [General Guitar Gadgets](https://generalguitargadgets.com/pdf/ggg_mbb_orig_sc.pdf) |
| Stack Drive | Marshall Guv'nor | [madbean Monocle](https://madbeanpedals.com/projects/_folders/DistBoostOD/pdf/Monocle.pdf), a clone |
| Gold Drive | Klon Centaur | [ElectroSmash](https://www.electrosmash.com/posts/klon-centaur-analysis/). The gain range, and how the clean signal falls as Drive rises, are solved from its parts for 1 kHz; the real one keeps more clean in the lows |
| Wide Drive | Fulltone OCD | [madbean EgoDeath](https://madbeanpedals.com/projects/_folders/DistBoostOD/pdf/EgoDeath.pdf), a clone |
| Valve Drive | Chandler Tube Driver | [madbean Archibald](https://madbeanpedals.com/projects/_folders/Tube/pdf/Archibald2022.pdf), a clone |
| Brown Drive | Wampler Pinnacle | [a traced drawing](https://revolutiondeux.blogspot.com/2012/02/wampler-pinnacle-distortion-limited.html) said to have errors |
| Raspy Distortion | MXR Distortion+ | [ElectroSmash](https://electrosmash.mas-effects.com/mxr-distortion-plus-analysis.html) |
| Distortion | Boss DS-1 | [ElectroSmash](https://www.electrosmash.com/posts/boss-ds1-distortion-anaysis/) |
| Grit Distortion | ProCo RAT | [General Guitar Gadgets](https://generalguitargadgets.com/effects-projects/distortion/rat/), [a simulation](https://cushychicken.github.io/ltspice-proco-rat) |
| Scooped Metal | Boss MT-2 | [Electric Druid](https://electricdruid.net/boss-mt-2-metal-zone-pedal-analysis/). Peaks and their widths are from its simulation. It has a Mid knob; ours stands 12 dB down |
| Buzzsaw Metal | Boss HM-2 | [Aion Graviton](https://aionfx.com/app/files/docs/graviton_documentation.pdf), a clone; [Catalinbread](https://catalinbread.com/blogs/kulas-cabinet/boss-hm-2) |
| Bass Drive | Tech 21 SansAmp Bass Driver | Simulations of [an early unit](https://kanengomibako.github.io/pages/00283.html) and [a near copy](https://fpgacpu.ca/analog/bdi21.html), for the notch, the gain and the speaker filter. Its Presence knob is left out |
| Round Fuzz | Arbiter Fuzz Face | [ElectroSmash](https://www.electrosmash.com/posts/fuzz-face-analysis/) |
| Biting Fuzz | Tone Bender MkII | [Fuzz Central](https://fuzzcentral.ssguitar.com/mkII.php) |
| Wasp Fuzz | Mosrite Fuzzrite | [a drawing and simulation](https://vero-p2p.blogspot.com/2022/10/mosrite-fuzzrite-silicon-version.html) |
| Wall Fuzz | Big Muff Pi, V3 | [ElectroSmash](https://www.electrosmash.com/posts/big-muff-pi-analysis/) |
| Octave Fuzz | Octavia | [madbean Retrograde](https://madbeanpedals.com/projects/_folders/Octave/pdf/Retrograde.pdf), a clone |
| Canyon Fuzz | Univox Super-Fuzz | [madbean Bonesaw](https://madbeanpedals.com/projects/_folders/StandardSeries/pdf/Bonesaw.pdf), a clone |

## Modulation, echo, filters and dynamics

| Model | Follows | Source |
|---|---|---|
| Phaser | MXR Phase 90 | [a measured unit, DAFx-14](https://dafx14.fau.de/papers/dafx14_felix_eichas_physical_modeling_of_the_.pdf) |
| Two-Stage Phaser | MXR Phase 45 | [drawing](https://generalguitargadgets.com/pdf/ggg_p45_sc.pdf). The top of its sweep is an estimate |
| Pebble Phaser | EHX Small Stone | [drawing](https://generalguitargadgets.com/wp-content/uploads/ggg_smallstj_sc.pdf). The sweep is an estimate, guided by [another model](https://gist.github.com/jpcima/5f38a16ca61d3996bc488e330966e216). Colour's feedback is worked out from the parts |
| Ten-Stage Phaser | MXR Phase 100 | [drawing](https://generalguitargadgets.com/pdf/ggg_p100_sc.pdf) |
| Orbit Vibe | Univox Uni-Vibe | [a measured unit, DAFx-19](https://ccrma.stanford.edu/~champ/files/DAFx2019_paper_31.pdf); [its usual sweep](https://www.openvmshobbyist.com/~patj/univibe.txt) |
| Analog Chorus | Boss CE-2 | [ElectroSmash](https://www.electrosmash.com/posts/boss-ce2-analysis/). Its delay is longer than the real one's: at the 4 to 7 ms from owners' clock measurements ([one](https://www.diystompboxes.com/smfforum/index.php?topic=89044.0), [another](https://www.diystompboxes.com/smfforum/index.php?topic=120428.0), which disagree by up to a half) ours lost the low notes |
| Deep Chorus | EHX Small Clone | [madbean Touchstone](https://madbeanpedals.com/projects/_folders/FilterMod/pdf/Touchstone24.pdf), a clone. Delay times within about 25% |
| Liquid Flanger | EHX Electric Mistress | [an owner's measurements](https://forum.fractalaudio.com/threads/moaee-electric-mistress-flanger.76166/page-5) |
| Vibrato | Boss VB-2 | Published rate (2 to 15 Hz) and depth (4 ms) |
| Drift Echo | EHX Deluxe Memory Man | [a calibration guide](https://sites.google.com/site/davidmorrinoldsite/home/trouble/troubleeffects/electro-harmonix-memory-man/eh-7850-calibration) |
| Analog Echo | Boss DM-2 | [filters of its sister, the DM-3](https://toshi.life.coocan.jp/review/en_diy_analog_delay.html). Ours goes on to 800 ms; the real one stops at 300. [Its own filters](https://aionfx.com/app/files/docs/amethyst_documentation.pdf) reach higher, 3.3 kHz, and fall off far more steeply than ours |
| Spring Reverb | Fender 6G15 | Published times and range of [its kind of spring tank](https://sound-au.com/articles/reverb.htm) |
| Wah | Dunlop Cry Baby | [A measured one](https://ccrma.stanford.edu/realsimple/faust_strings/Digitizing_CryBaby.html) (450 Hz to 2.2 kHz, and how the peak widens on the way up); [ElectroSmash](https://www.electrosmash.com/posts/crybaby-gcb-95-analysis/) simulates a lower top, 1.6 kHz |
| Envelope Filter | Mu-Tron III | [drawing](https://generalguitargadgets.com/pdf/ggg_neutron_sc.pdf) |
| Compressor | MXR Dyna Comp | [a measured unit, DAFx-11](https://www.dafx.de/paper-archive/2011/Papers/22_e.pdf): threshold, how flat it holds, attack, release and how far a pick overshoots, read off its plots. Attack and Blend knobs are ours |
| Octaver | Boss OC-2 | [how it works](https://synth-diy.org/pipermail/synth-diy/2024-October/174605.html); the octaves' filters are worked out from [a redrawn schematic](https://thermionic-studios.com/wiki/images/8/8b/Boss_OC-2Schematic.png). Note detection is ours |

## Racks

| Model | Follows | Source |
|---|---|---|
| FET Compressor | UREI 1176 | [published attack, release and ratios](https://en.wikipedia.org/wiki/1176_Peak_Limiter) |
| Opto Leveler | Teletronix LA-2A | [its manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf), for the two-part release |
| Vari-Mu Compressor | Fairchild 670 | [the manual of a recreation](https://images.static-thomann.de/pics/atg/atgdata/document/manual/unfairchild_670m_manual.pdf), for attack and release |
| Program EQ | Pultec EQP-1A | [MusicTech](https://musictech.com/2014/05/pultec-eqp-1a/), for the ranges and the boost-and-cut trick |
| Console EQ | Neve 1073 | [its manual](https://vintageking.com/cdn/shop/files/neve-1073lbeq-manual.pdf). Ours has two mid bands, not one |
| Rotary Speaker | Leslie 122 | [published speeds](https://en.wikipedia.org/wiki/Leslie_speaker) |
| Tape Echo | Roland RE-201 | [an emulation's manual](https://help.uaudio.com/hc/en-us/articles/33538271334164), for the three evenly spaced heads; [a measured unit](https://hajim.rochester.edu/ece/sites/zduan/teaching/ece472/projects/2016/Downing_Terjesen_paper.pdf) for how slowly the motor changes speed. Tone and flutter depth are estimates |
| Plate Reverb | EMT 140 | [its manual](https://www.barryrudolph.com/recall/manuals/emt140ts.pdf), for how the lows decay |

## Speakers, cabinets and microphones

Speaker peaks, dips and top ends come from the makers' curves: [Celestion](https://celestion.com), [Jensen C12N](https://media.tubetown.net/info/datenblaetter/jensen/c12n.pdf), [Electro-Voice EVM12L](https://media.tubetown.net/info/datenblaetter/misc/evm12l-data.pdf). Two close peaks are drawn as one, a fifth less tall than measured. The curves are of bare speakers, so how a **cabinet** sounds is mostly an estimate. What moving a close mic out from the cone's centre does to the highs is fitted to [108 impulse responses of a Mesa 4x12 with Vintage 30s and an SM57](https://www.tone3000.com/tones/celestion-vintage-30-2002-mesa-boogie-4x12-sm57-45023), every quarter inch out to 2 inches; further out, and for other speakers and mics, it is the same line carried on. Five have a published low resonance: the vintage, bright, chime and tweed ones from [cabIR.eu](https://www.cabir.eu) (method not stated; [an owner](https://thegearforum.com/threads/ncd-marshall-4x12-1960b-w-g12t-75s.12256/) and [Zollner](https://www.gitec-forum-eng.de/wp-content/uploads/2019/03/poteg-11-8-1-enclosures-and-boxes-basics.pdf) measured close to it), and the bass 8x10, 3 dB down at 58 Hz and 10 at 40, from its manual. The tweed 1x12 uses the [Jensen P12R](https://cdn.shopify.com/s/files/1/0543/2003/8061/files/Specification_Sheet_-_P12R___Jensen_Loudspeakers.pdf), and the bass 8x10 the [Eminence B102](https://en.toutlehautparleur.com/media/catalog/product/datasheet/eminence/LEGEND_B102-8.pdf), a modern replacement.

Microphones follow their data sheets on axis: [SM57](https://collegeofsanmateo.edu/theatre/docs/sm57_specsheet.pdf), [MD 421](https://sennheiser.com/globalassets/digizuite/47848-en-md-421-ii-product-specification-v1.1-en.pdf), [e 609](https://www.la-bs.com/Objets/E609_dt.pdf), [R-121](https://media.sweetwater.com/store/media/r121_R-121cutsheet.pdf), [U 87](https://vintageking.com/cdn/shop/files/neumann_u_87_ai_manual.pdf), [U 67](https://vintageking.com/cdn/shop/files/neumann_u_67_manual.pdf), [D112](https://support.harmanaudio.com/on/demandware.static/-/Sites-masterCatalog_Harman/default/dwef0475a5/pdfs/AKG_d112_mkII_cutsheet.pdf), [RE20](https://www.la-bs.com/Objets/RE20_dt.pdf), [520DX](https://www.doctorharp.it/armonica/wp-content/uploads/2019/02/520dx.pdf). How much the lows rise up close is published only for the e 609, D112 and RE20.

## Porchlight in volts

Porchlight's Vibrato channel is computed part by part from the AB763 drawing, with the signal in volts from the lead to the speaker. Silverbell is the other one done this way; the rest still have a gain and a bias for each stage that were chosen.

**What it was checked against.** Three things, none of them a listening test or a bench:

1. *Fender's service manual for the '65 Deluxe Reverb reissue*, which prints the signal at each test point for a 1 kHz note with every knob at 5 (reverb and vibrato off), and the resting voltages, all "within 20%". The manual is Fender's own and was only read; none of it is in OpenRig.
2. *The whole drawing solved as one circuit* outside the app (a nodal solver written for this: every resistor and capacitor, three 12AX7 stages, the 12AT7 pair, two 6V6 and the transformer at once). OpenRig works stage by stage, so this says the stages were joined up right. It uses the same tube laws as the app, so it says nothing about the tubes themselves.
3. *The tubes' data sheets*, for what each tube draws.

**The tubes.**

- All of them follow Norman Koren's law ("Improved vacuum tube models for SPICE simulations", Glass Audio vol. 8 no. 5, 1996; [his page](https://www.normankoren.com/Audio/Tubemodspice_article.html)). **The constants are OpenRig's own**, fitted here to curves read off General Electric's data sheets: 12AX7 (ET-T509B), 12AT7 (ET-T1440), 6V6GT (ET-T914), 6L6GC (ET-T1515A), all at frank.pocnet.net. None of Koren's own constants, and none of anyone else's fit, is in OpenRig. The sheets' curves were traced from the page images by a script and each fit is over 60 to 150 points.
- How close each fit is to its sheet:

| Tube | Read off the sheet | The fit against it | The sheet's printed figures (ours first) |
|---|---|---|---|
| 12AX7 | 77 points of the plate curves, grid 0 to −5 V, 0.1 to 3 mA | within 6 V of plate voltage on every curve from −0.5 V down, 10 to 15 V on the grid-at-0 curve | 1.20 mA, 1.61 mA/V and 62.0k at 250 V and −2 V (1.2, 1.6, 62.5k); 0.50 mA, 1.29 mA/V and 82.7k at 100 V and −1 V (0.5, 1.25, 80k) |
| 12AT7 | 62 points, grid 0 to −8 V, 1 to 30 mA | 8% in current on average, 24% at worst (low currents) | 10.4 mA, 5.7 mA/V and 11.1k at 250 V and −2 V (10, 5.5, 10.9k); 3.3 mA at 100 V and −1 V (3.7) |
| 12AY7 | 129 points of the GL-6072 sheet's plate curves, grid 0 to −8 V, 0.1 to 7 mA | 10% in current on average, 38% at worst (below 0.3 mA) | 3.04 mA, 1.84 mA/V and 24.5k at 250 V and −4 V (3.0, 1.75, 25k) |
| KT66 | 61 points of GEC's plate curves at 250 and 300 V on the screen and of its grid-at-0 curves, 50 to 300 V on the screen (a coarse scan: about ±5 mA) | 6% in current on average above 30 mA, 20% at worst | 85.5 mA and 6.6 mA/V at 250 V, 250 V and −15 V (85 on its life test, 7). Its screen current is fitted at grid 0 only (21 mA at 300 V), so it idles with none where the sheet has 2.5 mA |
| EL34 | 182 points of Philips' plate curves at 250 and 360 V on the screen and of its transfer curves (read to about ±2 mA) | 8% in current on average above 30 mA: 3 to 6% between 150 and 500 V on the plate, up to 27% low at the knee (50 V) and 17% low at 740 V | 30.1 mA at Philips' own rest point for a pair into 3.4k (425 V, 1k to the screens, −38 V: 30). 98.6 mA at Mullard's 250 V, 250 V, −12.2 V (100); Philips' table has 100 mA at −13.5 V there, which its own curves do not (82 mA). Screen current fitted to the transfer chart is a quarter to a third under the tables' |
| 6V6GT | 35 points of plate current against grid volts with 100 to 250 V on the screen, 31 of screen current, 9 along the knee | plate 2.4% on average above 10 mA, 8% at worst; **screen current 24% out on average** | 45.6 mA, 4.2 mA/V and 3.3 mA at the screen at 250 V, 250 V and −12.5 V (45, 4.1, 4.5) |
| 6L6GC | 103 points of plate current with 50 to 400 V on the screen and 250 and 400 V on the plate, 78 of screen current, 11 along the knee | plate 6.5% on average above 10 mA, 17% at worst; within 5% from −30 to −55 V with 400 V on the screen, which is where these amps idle; **screen current 24 to 34% out on average** | 77.5 mA and 4.5 mA at 250 V, 250 V and −14 V (72 and 5); 58 mA at 450 V, 400 V and −37 V (59, from the sheet's 26.5 W of plate dissipation) |

- **Where Koren's law is weak.** A power tube's plate and screen share two of its constants, so it can follow one closely and not both: the fit leans on the plate, which makes the sound, and the screen current, which only moves the screen a few volts through its 470 Ω, is a quarter to a third out. It also has the screen's current the same whatever the plate does, where the sheets show it rising as the plate falls below the knee. And its knee is an arctangent, rounder than a beam tube's.
- **The grid's current once it is above its cathode**, which is what blocks a power stage and clips a preamp tube. The 12AX7's is the one Dempwolf and Zölzer measured and fitted ("A physically-motivated triode model for circuit simulations", DAFx-11, table 1, the valve they call RSD-2; read from the paper). The other three are now read off the same GE sheets, which draw it: the 12AT7 takes 2, 5, 8.5, 13, 17.5, 23.5, 29 and 36.5 mA at 1 to 8 V (ours 1.9 × volts to the power 1.39, within 5%); the 6L6GC 5.3, 13, 21.5, 30 and 40 mA at 4, 8, 12, 16 and 20 V (within 2%); the 6V6GT 2.5, 7 and 10.8 mA at 5, 10 and 15 V (within 7%). Before, these three were a formula's guess. Below 0 V the sheets show nothing and ours take nothing.
- **The power stage's own distortion, against the 6L6GC sheet.** The sheet has two tubes in push-pull at 450 V, 400 V on the screens, −37 V and 5,600 Ω, with power and distortion against drive. The same set-up worked out with OpenRig's 6L6: 18, 31, 48, 57, 65 and 75 W at 37.5, 50, 62.5, 69, 75 and 84 V peak between the grids, where the sheet has 15, 27, 44, 54, 62 and 70 W; distortion 0.4, 0.5, 1.0, 1.7, 2.9 and 5.6%, where the sheet has 1.0, 1.35, 1.7, 1.55, 3.6 and 7%. So ours is a little louder and, below the knee, has half the sheet's distortion. The amps here run their tubes colder than that test (−50 V and −35 V), where crossover distortion is larger: 2 to 4% from a tenth of full power up on both amps. No published figure for the amps themselves at part power was found.
- Against Fender's manuals: they print eight stage gains across three reissue amps on supplies from 250 to 393 V. This 12AX7 is 0.06 dB under them on average and 1.0 dB at worst (the Twin's second stage, 59 times where the manual has 66).
- Each stage is solved once into a table (`dsp/Triode.cpp`, `dsp/PowerSection.cpp`), with a cathode's capacitor taken as holding its resting voltage.

**Stage by stage**, with what the manual measured on the reissue beside it:

| Part | From the drawing | What it comes to | The manual |
|---|---|---|---|
| Supply | +420 V at the rectifier, +415 V on the plates and screens, +325 V at the inverter; the preamp's node isn't printed | 273 V for the preamp: 325 V less six triodes' current through the 10k | the reissue runs lower: 396, 394, 311 and 261 V |
| First tube | 100k plate, 1.5k and 25 µF cathode, fed through the two 68k (34k) against the 1M to ground, which leaves 0.967 of the lead's voltage on the grid | rests at 178 V and 1.43 V (the drawing prints +170 and +1.3); amplifies 44 times into the tone controls, which are 102k at 1 kHz | 43 times |
| Tone controls | 250 pF, 0.1 µF, 0.047 µF, 100k, two 250k pots, 6.8k | solved fed from the plate's own 38k and loaded by the 1M volume pot; matches the whole circuit to four figures | |
| Pots | the reissue's parts list: volume 1M "30A", treble 250k "30A", bass 250k "10A" | 30%, 30% and 10% of the pot half way round | second grid over first plate 0.029, which is a volume pot at 23%, inside a pot's tolerance |
| Second tube | 100k plate, 820 Ω shared with another triode (1.64k for one) | 58 times; then the 3.3M against 220k and 470k passes 0.044 of it at 1 kHz, and its 10 pF against the next tube's 63 pF (1.7 pF from grid to plate, 36 times over, and 1.6 pF) lets the highs by: 9.85 dB more above 14 kHz | 57 times; 0.043 |
| Third tube | the same, with the Intensity pot (50k) across its output whether the tremolo runs or not, then the two 220k and 1 nF | 33 times. Open, the two 220k leave 0.541 of it at their join, behind 125k, the 0.1 µF passing from 20 Hz. The 1 nF and the inverter's 1M grid leak come after that and are solved with the power stage, because the leak goes to the top of the tail resistor, which carries the feedback: the leak looks many times its size, and more of the lows reach the grid when the speaker's resonance raises the feedback. In circuit 0.52 of the third plate is at the join at 1 kHz | 33 times; 0.49 |
| Phase inverter | 12AT7, 82k and 100k plates, 470 Ω and 22k tail, 0.1 µF into 220k | solved as a pair with both power-tube grid leaks on: cathodes at 71.2 V on the reissue's supply | cathodes +68 V; 22 and 23 V on the plates for 1.87 V in, less the feedback's 0.67 V: 18 times |
| Power tubes | two 6V6GT, −35 V bias, 470 Ω screen resistors, 1.5k grid stoppers | solved with the transformer: 6,600 Ω plate to plate, 428 Ω and 0.41 Ω of copper ([Hammond 1750H](https://www.hammfg.com/files/parts/pdf/1750H.pdf), the replacement for that part), into the speaker below | |
| Feedback | 820 Ω from the speaker to 47 Ω | solved each sample with the power stage, so it lowers the gain and sharpens the knee as it does | 0.67 V at the feedback grid; ours 0.63 |
| Whole power stage, on the reissue's voltages, into an 8 Ω resistor as the manual's bench has it | | 11.6 V at the speaker for 1.87 V at the inverter (the whole-circuit solve: 11.5). Distortion reaches 5% at 23 W with the supply sagging as below; on the original's higher voltages, 29 W | 11 V; "22 W minimum at 5%" |
| Grid blocking | 0.1 µF and 220k on each power grid | a grid driven above its cathode charges its capacitor and the bias moves down: after a hard chord a quiet note is under 70% for a moment and back within half a second (a test holds it) | not in the manual |
| Supply sag | 32 µF reservoir; a replacement transformer's maker measured 422 V at 100 mA and 413 V at 120 mA with this rectifier ([ClassicTone 40-18016](https://www.classictone.net/40-18016.pdf)) | 450 Ω | not in the manual |

**How far the whole chain is from the manual.** With the volume pot put where that amp's was (23% at 5), the whole circuit gives 1.64 V, 48 mV, 2.80 V, 127 mV, 4.14 V, 2.15 V and 13.2 V at the manual's seven test points, where it prints 1.6 V, 47 mV, 2.7 V, 115 mV, 3.8 V, 1.87 V and 11 V. Each tube is within 4% of the manual; the divider after the second tube passes 0.045 where that amp's passed 0.043, and the small excesses add up: **the speaker is 1.6 dB over that one amp** (it was 0.5 dB over with the tube constants used before these). With the pot at the parts list's 30%, as Porchlight has it, everything after the volume is 2.3 dB louder again.

**The speaker.** Fender's owner's manual for the '65 Deluxe Reverb (P/N 047059) lists "12-inch, 8Ω, Jensen C12K (P/N-057146)"; the '65 Twin Reverb's (P/N 037969) lists two 8 Ω Jensens under the same part number, 4 Ω together. Jensen publishes the C12K's impedance as numbers behind the chart on its [product page](https://www.jensentone.com/vintage-ceramic/c12k) (121 points from 20 Hz to 20 kHz, in free air): 7.5 Ω at 20 Hz, 118 Ω at 119 Hz, 8.2 Ω at 300 Hz, 12.3 Ω at 1 kHz, 23 at 5 kHz, 52 at 20 kHz. Those were fitted with the voice coil's resistance (7.44 Ω), two inductors each with a resistor across it (1.06 mH and 6.5 Ω, 0.46 mH and 54.8 Ω) and the cone's resonance (112.8 Ω at 118.6 Hz, Q 15.3): 2.4% out on average, 18% at worst (a ripple at 2 kHz). The points are 6% apart, so the top of the resonance is set by its sides, and the same page prints figures the curve doesn't match (resonance 115 Hz, 210 Ω of loss); a 2005 sheet for the same speaker draws it at 109 Hz and 145 Ω. It is a current C12K in free air, not a 1960s speaker in the amp's own cabinet, where the resonance sits differently. The power tubes are solved each sample into that load, so a note is louder where the speaker's impedance is high, as far as the feedback lets it be: against an 8 Ω resistor, on the reissue's voltages, +1.5 dB at 60 Hz, +8.3 at 119 Hz, +1.2 at 200 Hz, +0.4 at 400 Hz, +2.4 at 1 kHz, +4.9 at 4 kHz and +6.3 at 8 kHz in a separate solve of the same circuit, which a test holds the power stage to within 0.3 dB. This is the voltage at the speaker's terminals; what the cone and cabinet do with it is the cab's part, as before. Silverbell has two of them side by side. The manuals' bench figures are into a resistor, and the checks against them are run that way.

**Against the whole circuit**, knobs at 5, reverb off, the tubes' data-sheet capacitances in, the speaker on: the whole circuit gives 55.3, 64.3, 55.7, 52.5, 56.6, 62.3, 67.2 and 72.0 dB from socket to speaker at 50, 100, 200, 400, 1k, 2k, 4k and 8 kHz, and 41.3, 49.7, 61.7 and 67.0 dB at Volume 2, 3, 7 and 10. A test holds Porchlight within 0.9 dB of each (it reads 0.1 to 0.8 dB over). This uses the same tubes as the amp does, so it says the stages were joined up right, not that the tubes are right. The Normal channel, grid for grid, is 3.15 dB under the Vibrato channel at 1 kHz in the whole circuit (2.9 at 110 Hz, 5.0 at 4 kHz, 7.9 at 8 kHz; worked out with the earlier tube constants and not again); it was 8.3 dB before, from a third-tube gain that left out the Intensity pot. A test holds that too (1.2 dB out at 8 kHz).

With the volume at 10 a 1 kHz note of about 4 mV at the lead reaches the point where the power tubes' grids reach their bias; at 5 it takes about 13 mV. A guitar gives 100 mV and more, so **Porchlight is at full power from about 5 on its volume, as the manual's own figures say the real one is** (37 mV in for 11 V out of a 22 W amp), and it overdrives earlier than it did before this change. No factory preset uses it. Its output was trimmed again to −14 dBFS at Volume 5.

**Tremolo.** The drawing has a neon lamp facing a light-dependent resistor that goes from the wiper of the 50k Intensity pot to ground; the pot is across the third tube's output and the parts list has it as a reverse 30% taper, so at 5 the resistor reaches the signal through 15k and at 10 directly. What feeds the pot is 36.7k in the whole circuit. Nothing was found for Fender's lamp and resistor (part 037836): no sheet, and Raytheon's catalogue of such parts lists others (0.6 to 14 kΩ lit, 1 to 2 ms to take hold, 60 to 105 ms to let go). What there is: Fender's service drawing shows the lamp's drive at full speed dipping for 30 ms in every 90, and Zollner ([10.8.2](https://gitec-forum-eng.de/wp-content/uploads/2019/02/poteg-10-08-02-tremolo-vibrato.pdf), fig. 10.8.13) shows a 600 Hz note through a lamp tremolo of this kind, on an amp he doesn't name, at eleven dips a second: down to about a third in some 10 ms and not back up for 60. A lamp lit for 0.22 of each turn and a resistor that heads for 3.8k with a time of 35 ms while lit, and lets go with 9 ms, follow thirteen points read from that picture within 4% on average (9% at worst). The lit resistance and its time are not separately fixed by it: a lower resistance reached more slowly fits as well, and would be deeper at slow speeds. A test holds the depth and the two times at full speed.

**Reverb.** The service drawing's test at 1 kHz with the knobs at 5: 1.9 V on the driver's grid, 60 V on its plates, 900 mV across the tank's input, no less than 1.4 mV out of the tank and no less than 80 mV after the recovery tube. With Reverb at 10 that least figure is a quarter of the dry note on the third tube's grid. The tank is a 4AB3C1B (8 Ω in, 2,250 Ω out), so 900 mV is about 112 mA; its maker rates it for 28 mA and prints "6.5 mV typical" without saying at what drive, and says only that a tank's output "should be about 1 to 5 mV". Rod Elliott measured that same tank ([project 203](https://sound-au.com/project203.htm)): 4 to 5.3 mV at 30 mA and 12 to 16 mV at 90 mA over a sweep from 150 Hz to 4.5 kHz, in step with the current. At Fender's 112 mA that is 12 to 20 mV, so the springs at 10 are 2.1 to 3.6 times the dry note. Porchlight's are 3.3 times, taken over the third of an octave round 1 kHz because springs ring at some notes and not others (at 1 kHz exactly ours ring 8 times, at 1,160 Hz once), and Silverbell's 3.4. A test holds Porchlight inside that range. It is one tank on one bench, and whether his millivolts are peak or RMS isn't said.

**Distortion below clipping.** Zollner (*Physics of the Electric Guitar*, [10.10.4](https://gitec-forum-eng.de/wp-content/uploads/2019/02/poteg-10-10-4-distortion-comparison.pdf) and [10.5.8](https://gitec-forum-eng.de/wp-content/uploads/2019/02/poteg-10-05-8-bias.pdf)) measured it at 500 Hz, one amp of each kind, read here from his plots. A Deluxe Reverb from socket to speaker: the third harmonic under 0.32% to within 2 dB of clipping, then rising at once; the second 0.3% to 1.1% over the last 16 dB, which he says moves with the tubes' matching. Porchlight, 6 dB below clipping: third 0.17%, second 0.43%. A Super Reverb's power stage (two 6L6GC, half of a Twin's four, the same feedback) at six bias settings: 10 dB below clipping the third harmonic is 0.2% at the hottest, 0.35%, 0.9% and 1.6% through the middle, and 5.9% nearly cut off. Silverbell there: 1.0%. A test holds both. No measurement of a Twin Reverb itself was found.

**The first tube against a real amp.** A capture of a Deluxe Reverb reissue set clean, which states its input level (15 dBu), loses 0.7, 3.3 and 8.2 dB of a 0.8, 1.6 and 3 V note. That is the whole amp, so the first tube loses no more. A test holds Porchlight's first tube alone under the capture's figures; how the rest divides among the later stages isn't known, since the capture's knob settings aren't given.

**Still not from a drawing or a measurement.**

- The tremolo's lamp and resistor are fitted to one oscillogram of an amp that isn't named (Tremolo, above), not to Fender's part, for which no data was found. Its depth at slow speeds rests on that fit alone.
- How loud the springs are rests on the manual's least figure and one bench measurement of the same tank (Reverb, above); the tank's maker gives no figure with its conditions.
- The low-pass after each tube (11 kHz, 11 kHz and 40 kHz), which stands for the tubes' own capacitance. With the data-sheet capacitances in the whole circuit the two agree within 1 dB to 8 kHz; wiring adds more that nothing gives.
- The original's transformers: the figures are from current replacements, since no sheet for the 1960s parts was found.
- The speaker's impedance is a current one's on a flat baffle (above), not the 1960s part in its cabinet. The amps not yet done from their drawings still have no speaker on their power stage.
- The third tube shares its cathode with the reverb's recovery tube, which feeds a little of the signal round through the Reverb pot: up to 1 dB at 100 Hz with Reverb at 5 in the whole circuit, not in OpenRig.
- The Normal channel is still clean up to the power stage.

## Silverbell in volts

Silverbell's Vibrato channel is the second amp done from its drawing, the Twin Reverb AB763: Porchlight's preamp on a +410 V supply with a Middle pot and a Bright switch, the same phase inverter on +450 V, four 6L6GC at +460 V and −52 V, and silicon rectifiers. Checked against Fender's service manual for the '65 Twin Reverb reissue (1 kHz, the Vibrato channel's knobs at 5; read only, none of it in OpenRig), which runs on 393, 428 and 440 V with −50 V of bias.

| Part | From the drawing | What it comes to | The manual |
|---|---|---|---|
| First tube | 100k, 1.5k and 25 µF, into the tone controls (100k at 1 kHz) | 45 times; cathode at 2.1 V (the drawing prints +2.0) | 43 times; +1.9 V |
| Second tube | 100k, 820 Ω shared | 59 times; 0.044 of it on the third grid | 66 times; 0.039 |
| Third tube | the same, with the Intensity pot's 50k | 33 times; 0.539 of it at the two 220k's join, open | 35 times; 0.49 |
| Pots | the reissue's parts list: volume and treble "30A", bass and middle "10A" | 30%, 30%, 10% and 10% half way | |
| Phase inverter | 12AT7, 82k and 100k, 470 Ω, 22k, feedback from 820 Ω to 100 Ω | cathodes at 96.8 V on the reissue's supply | +99 V |
| Power tubes | four 6L6GC, 470 Ω screens, 1.5k stoppers, 220k leaks | with a 2,000 Ω transformer, 22.8 Ω and 0.41 Ω of copper ([Hammond 1750W](https://www.hammfg.com/files/parts/pdf/1750W.pdf), listed as the replacement) into a 4 Ω resistor: 9.6 V at the speaker for 5.8 V peak to peak at the inverter | 9.0 V; 2.8 V peak to peak at the feedback grid, ours 2.95 |
| Rated power | | 103 W before distortion passes 5%, the supply sagging as below | "85 W minimum at 5%" |
| Supply | 340 V each side, silicon diodes, two 70 µF in series (35 µF) | the replacement transformer's windings (20.8 Ω across the secondary, 0.785 Ω primary: [Hammond 290FX](https://www.hammfg.com/files/parts/pdf/290FX.pdf)) into that reservoir, worked out sample by sample over a mains cycle: 450 V at 120 mA falling to 411 V at 500 mA, which is 100 Ω | +442 V at rest; ours 440 at the same current |

With the volume at 10 about 7 mV at the lead brings the power tubes' grids to their bias; at 5 about 25 mV. The manual has 37 mV in for 9 V out, a fifth of the amp's power, with the knobs at 5. **Silverbell overdrives far earlier than it did**: it was a model that stayed clean to the top of its volume, and that was not the circuit. No factory preset uses it; a preset of yours that does, or one brought in from another program onto it, will be louder and dirtier at the same Volume. Its Normal channel is 3.15 dB under the Vibrato channel as on Porchlight (same circuit; computed on Porchlight's voltages).

Not checked for Silverbell: the whole circuit solved as one (done for Porchlight only; the parts between the tubes are the same); the tremolo, reverb and Normal channel, which are as on Porchlight.

## Lamplight in volts

Lamplight is the third amp done from its drawing, the Princeton Reverb AA1164 ([el34world][e] `Fender/Fender_princeton_reverb_aa1164_schem.pdf`), with the voltages that drawing prints: +240 V for the small tubes, +420 V on the 6V6s' plates, +400 V on their screens and −34 V on their grids. It has Porchlight's first tube, tone controls (the same parts, with the fixed 6.8k) and 1M volume pot, a second tube, and the 3.3M with 10 pF across it against the reverb's 470k, which leaves an eighth of the signal at every pitch (0.1245 at 50 Hz, 0.125 at 1 kHz, 0.136 at 15 kHz in the whole circuit, so no step is modelled). From there on it is a different amp, and the power section learned it:

- **The driver.** Half a 12AX7 with 100k on its plate and 1500 Ω, bypassed, on top of 47 Ω under its cathode. The speaker's voltage comes back through 2700 Ω onto the 47 Ω, so the feedback (47 in 2747) and the tube's own current through the 47 Ω both work against the grid. The springs come back onto this stage's grid.
- **The splitter.** The other half: 56k on its plate, 1k then 56k under its cathode, its grid's 1M leak to where those two meet, and 0.02 µF from the driver's plate. Its cathode feeds one 6V6 and its plate the other, each through 0.1 µF into a 220k leak. Its two sides are solved together for every voltage on its grid. Swung up, the grid passes the cathode and takes current, which the driver can only supply through its own plate; that current charges the 0.02 µF, the splitter then rests lower, and the other half of the wave reaches the point where the tube shuts off sooner. Fender's service manual for the later Princeton Recording Amp says of this stage that its bias "is intentionally non-ideal as per the vintage Princeton Reverb. Single sided clipping can be observed", and that this keeps the amp from "the full capability that the 6V6s can provide".
- **The supply.** A 5U4GB into 20 µF. General Electric's sheet for the tube (ET-T1255) draws its output against load with 350 V a side, 36 Ω in each plate lead and 40 µF: 446, 415 and 392 V at 50, 100 and 150 mA. A rectifier worked out from the sheet's own drop (50 V at 275 mA) gives 436, 410 and 390 V there. With the winding resistance of a replacement transformer for this amp (Hammond 290AX: 277 Ω across the secondary, 3.9 Ω primary) it loses 43 V between 70 and 130 mA: 710 Ω. The screens' node hangs under it on 1k with 20 µF of its own, and sags by what the screens draw.
- **The transformer and speaker.** Hammond's replacement, 1750E: 8.5k across the primary as measured (the catalogue says 8k), 150 Ω of copper in each half and 0.45 Ω in the secondary. The speaker is Fender's own for the reissue, a Jensen C10R (the owner's manual: "One 8Ω, 10", Jensen Special Design C-10R"), fitted to the impedance Jensen publishes as numbers the same way as Porchlight's: 7.1 Ω at 20 Hz, 46.8 Ω at 95 Hz, 7.4 at 267 Hz, 9.6 at 1 kHz, 17.6 at 5 kHz and 37 at 20 kHz (rms error 1.7%, worst 6.4%).
- **The pots.** The reissue's diagram gives them: Volume 1M 30%, Treble 250k 30%, Bass 250k 15%, Speed 3M reverse 10%, Intensity 250k 30%. The AA1164 drawing doesn't print tapers.

**Against the whole circuit.** The drawing solved as one circuit outside the app (every part, four triodes, both 6V6s, the transformer and the speaker, the tubes' data-sheet capacitances; knobs at 5, reverb off): 54.4, 59.2, 50.2, 46.3, 49.5, 54.7, 57.6 and 58.6 dB from socket to speaker at 50, 96, 200, 400, 1000, 2000, 4000 and 8000 Hz, and 34.1, 42.5, 54.7 and 60.0 dB at 1 kHz with the volume at 2, 3, 7 and 10. The amp gives 54.4, 59.3, 50.3, 46.4, 49.9, 55.3, 58.5 and 59.3, and 34.3, 42.8, 55.1 and 60.3. A test holds it within 0.9 dB.

**Against Fender's service diagram for the '65 Princeton Reverb reissue** (read only, none of it is in OpenRig; 30 mV at 1 kHz, knobs at 5.5, an 8 Ω resistor; its voltages are higher than the AA1164's, +445 and +250 V, and the 6V6s are set to 23 mA at about −40 V):

| The diagram | Ours, on the diagram's voltages |
|---|---|
| First tube: 30 mV in the socket to 1.3 V (× 43.3) | × 42.7 |
| Second tube: 56 mV to 3.2 V (× 57) | × 60.7 |
| 3.2 V becomes 350 mV on the driver's grid (0.109) | 0.125, which is what 3.3M against 470k comes to |
| Driver, with the feedback: 350 mV to 14.7 V (× 42) | × 38.9 |
| Splitter: 14.7 V to 13.9 V on each side | 0.95 and 0.97 |
| 13.9 V on the grids is 117 V on each plate (× 8.4) | × 9.6 |
| 350 mV on the driver's grid is 6.6 V at the speaker | 7.0 V |
| Splitter's cathode +56 V, its plate +195 V | +57 V, +195 V |
| Each 6V6 at 23 mA with about −40 V | 23 mA at −40.5 V |
| Driver's plate +125 V and reverb recovery's +130 V | +164 V. The diagram is wrong here: a reissue measured on a bench read 177 and 172 V with 266 V on the supply ([music-electronics-forum, thread 28538](https://music-electronics-forum.com/forum/amplification/guitar-amps/maintenance-troubleshooting-repair/28538-trouble-shooting-a-princeton-reverb-reissue)), and the AA1164 drawing prints +160 V |

**What is still unlike the real amp: it stays clean about 2 dB too long.** The diagram rates the reissue at 10.5 V into 8 Ω (13.8 W) at 10% distortion. One reissue measured on a bench gave "a fairly clean 13.1 watts" and 15.3 W clipping, with its supply falling from 446 to 406 V ([Greg Cutshaw](https://www.gregcutshaw.com/Sweetwater%20Tweed%20Princeton%20Reverb/Sweetwater%20Tweed%20Princeton%20Reverb.html)); a copy of the AA1164 gave 13.1 W clean. Ours, on the diagram's voltages with the sagging supply, is at 2.7% distortion at 13.5 V (22.8 W) and passes 10% near 14 V. The splitter does clip on one side first, as Fender says, but later than on those amps. The 6V6s' gain accounts for 1 dB of it (× 9.6 against the diagram's × 8.4). The rest was not found: the 12AX7's grid current is one measured tube's (Dempwolf and Zölzer's), and how soon the splitter clips depends on microamps of it.

**Tremolo.** On this amp the oscillator's plate goes through 1M, with 0.02 µF to ground, and 0.1 µF to the top of the 250k Intensity pot; the pot's other end is the bias supply and its wiper feeds both 6V6s' grid leaks. So the tremolo moves the power tubes' bias. The oscillator was solved as a circuit in time (half a 12AX7, 220k to the screens' supply, 3.3k and 25 µF under the cathode, 0.02 µF into Speed's 3M and 100k, then 0.01 µF and 1M twice), at seven settings of the Speed pot and five of Intensity:

| Speed pot left in | 3M | 2M | 1.2M | 600k | 300k | 100k | none |
|---|---|---|---|---|---|---|---|
| Hz | 3.68 | 4.03 | 4.62 | 5.64 | 6.81 | 8.52 | 10.39 |
| Volts on the grids, peak, Intensity at 10 | 12.3 | 11.8 | 10.8 | 9.2 | 7.9 | 6.4 | 5.2 |

The swing is close to a sine (second harmonic 4 to 6%, third under 2.5%), so a sine is what the amp uses. With a tenth, a quarter, a half and three quarters of Intensity's track behind its wiper the swing is 0.19, 0.41, 0.67 and 0.86 of that (at 5.6 Hz; 0.64 and 0.70 at the two ends of Speed for the half, which the amp does not follow). On grids that rest at −34 V, 12 V either way moves a quiet note 5.4 dB and 5 V moves it 2.4 dB; a loud note more. The reissue's diagram prints 11 V of signal at one point of the oscillator (TP27, Speed and Intensity at 0); the same circuit on the reissue's voltages gives 14.7 V there. It is the only figure to check against, at 3.7 Hz, where a meter's reading is in doubt. Before, this tremolo was a guess at how far Intensity pulled the drive down, over 3.1 to 11.9 Hz.

**Not modelled, or not checked.** The reverb's level is the one Porchlight's was held to (its manual's drive and a measured tank): this amp's diagram is measured with the tank unplugged, so it says nothing about it. The driver's and the first tubes' supply is taken as steady. The speaker's figures are a current C10R in free air, not a 1965 one in a cabinet. Nothing here was listened to against a real amp.

## Bramble in volts

Bramble is worked out from the 5F6-A drawing ([el34world][e] `Fender/Fender_bassman_5f6a_schem.pdf`), part by part, the same way as Porchlight.

- **First tube**: a 12AY7 on 325 V, 100k on each plate and one 820 Ω, with 250 µF across it, under both halves. It rests at 160 V and 2.7 V (the drawing prints +150 and +2.5, and says its voltages may be 20% out) and gains 35. No sheet gives a 12AY7's grid current, so the 12AX7's measured one stands in: an estimate, which matters only when the lead's peaks pass about 2.5 V.
- **The two volumes**: each 1M pot's wiper reaches the next grid through 270k, so each loads the other; what one passes is worked out from where both are set (`mixedShare`). The Bright one has 100 pF across its upper part. With no input sockets on this panel the lead is in both channels, as before.
- **Second tube**: a 12AX7 with 100k on its plate and 820 Ω, no capacitor, under its cathode, and its other half following it with 100k under that cathode (`TriodeStageParts::followerOhms`). The two are solved together, with the follower's grid current on the first half's plate. They rest at 182 V, 1.17 V and 183 V (+180, +1.2, +180), gain 39.7, and hand the tone controls 630 Ω.
- **Tone controls**: 56k, 250 pF, two 0.02 µF, 250k, 1M and 25k, after both tubes.
- **Phase inverter**: a 12AX7 pair, 82k and 100k, 470 Ω, a 10k tail that stands on the 5k Presence pot, 1M leaks, 0.02 µF in, on 385 V. The pair's current lifts the pot, with the feedback's 27k beside it to ground, to about 12.5 V, and the pair is solved from there. The feedback comes through 27k from the 2 Ω tap to the top of the pot, so the pot and the 27k set its share, and the tail's own current lifts that point too (as a 21.6k resistor from the grid would). The 0.1 µF from the pot's wiper to ground takes the feedback off the highs as Presence is turned up (`PowerParts::tailFootOhms`, `PowerSection::setPresence`). The drawing's own figures for this stage disagree with each other: its plate voltages (+236, +230) mean 3.4 mA through the pair and its tail voltage (+32.5) means 2.2; solved from the parts it is 2.9.
- **Power tubes**: two 5881s, −48 V, 220k leaks, 0.1 µF, 470 Ω on each screen, no resistors in the grid leads, on 432 V. Tung-Sol's sheet calls the 5881 "the electrical equivalent" of the 6L6, and the 6L6GC constants here give its printed figures: 77.5 mA and 6.05 mA/V at 250 V, 250 V and −14 V (75 and 6.1), 55.3 mA and 5.2 mA/V at 350 V, 250 V and −18 V (53 and 5.2).
- **Transformer**: Hammond's part for the tweed Bassman, the [1750K](https://static.chipdip.ru/lib/700/DOC029700493.pdf): 4,000 Ω to 2 Ω, 89.43 Ω across the primary, 0.18 Ω in the secondary. Its 12.5 H and 3.34 mH of leakage are not modelled.
- **Speakers**: four Jensen P10R, 8 Ω, side by side, each fitted to the 121 points of the impedance curve on [the maker's page](https://www.jensentone.com/vintage-alnico/p10r) (1.7% rms, 5% at worst). These are today's P10R, in free air.
- **Supply**: a GZ34 from 325 V a side into two 20 µF. GE's sheet gives the tube's drop (17 V at 225 mA a plate); the winding's resistance is published nowhere I found (Hammond's 290DX table gives ratings only). Solved with 20 to 80 Ω a side the supply loses 220 to 350 V for each amp more: **300 is an estimate inside that range**. The screens are fed through the choke; 108 Ω is Hammond's 194B, which no maker lists for this amp, so that too is an estimate.
- **Pots**: the 5F6-A drawing prints no tapers. Fender's drawing for the '59 Bassman reissue (036356 rev. E) does: both volumes, Treble and Middle linear, Bass audio. Which audio taper is not said; 10% is used.

**Checked against the whole circuit.** The drawing solved as one circuit (every part above, the four speakers on the tap), Bright volume at 3, tone knobs at 5: 47.5, 52.8, 45.6, 42.5, 42.5, 48.1, 54.2 and 58.6 dB at the speaker for a volt in the socket at 60, 100, 200, 400, 1k, 2k, 4k and 8k Hz with Presence at 0, and 47.3, 53.3, 46.5, 44.6, 47.1, 54.7, 62.5, 68.8 with it at 10. Bramble gives 48.0, 53.2, 45.9, 42.7, 42.6, 48.3, 54.4, 58.5 and 47.9, 53.7, 46.9, 44.8, 47.3, 54.9, 62.6, 68.8. A test holds it within 0.9 dB, and the two volumes' pull on each other within 1 dB.

**Checked against Fender's test points** for the reissue (same drawing, 1 kHz, every control full up; its voltages may be 20% out). The reissue has more volts, 6L6GCs, a 4,150 Ω transformer and a 6.8k tail, so the same model was solved with those: second tube ×41.2 (Fender's 111 mV and 4.81 V make ×43.3), phase inverter ×20.3 (×21.3), power tube ×7.6 (×8.1), plate of the phase inverter to the 2 Ω tap 0.306 (0.334).

**Not checked**: where it breaks up (no bench figure for a 5F6-A into 2 Ω was found: Fender rates the reissue at 50 W at 5% distortion, on 491 V where this has 432), the 12AY7's grid current, and the supply's sag. Nothing here was listened to.

## Amberline in volts

Amberline is worked out from Marshall's JTM45 drawing (JTM45.DGM issue 7; [el34world][e] `Marshall/Marshall_jtm45_readable.pdf`), which is Bramble's circuit with these differences.

- **First tube**: a 12AX7, both halves on one 820 Ω with 250 µF. The supplies are from Marshall's sheet with a voltage chart ("JTM 45, basic schematic for Marshall trem amps", [thetubestore](https://www.thetubestore.com/lib/thetubestore/schematics/Marshall/Marshall-JTM45-Lead-45W-Schematic.pdf)): 310 V for the first two tubes, 380 V for the phase inverter, 440 V on the screens' side of the choke, 450 V at the rectifier. Solved from the parts the tubes rest at 208 V and 1.7 V (the chart: 220, 1.6), 174 V, 1.1 V and 174 V (190, 1.1, 190) and 43 V on the phase inverter's cathodes (40). The chart was taken with a 20,000 Ω/V meter.
- **The two volumes**: 500 pF across the first one's upper part and another 500 pF across its 270k mixing resistor (`mixerFarads`), none on the second.
- **Tone controls**: 270 pF where Bramble has 250.
- **Power tubes**: two KT66s, constants fitted to GEC's sheet (Tubes, below); 470 Ω on each screen and 1k they share from the choke. Bias −45 V: the chart's figure there is barely legible, and the drawing's bias parts (180k, a diode, 15k, 56k and two 8 µF from a 350 V winding) work out to about −41 V. Either way the KT66s rest near 60 mA each, at the top of what GEC allows, which is how these amps are known to run.
- **Transformer**: Hammond's part for the JTM45, the [1750Q](https://www.hammfg.com/files/parts/pdf/1750Q.pdf): 7,371 Ω to 4, 8 and 16 Ω, 41.74 and 43.14 Ω in the primary's halves, 0.58 Ω in the 16 Ω secondary. The feedback is from the 16 Ω tap, as drawn. No measured figures were found for the Radiospares or Drake originals (a Radiospares catalogue page gives 6.6k, 8k or 9k, 175 Ω of primary and 67 H).
- **Speaker**: a plain 16 Ω resistor. Celestion publishes no impedance curve, in numbers or as a picture, for any speaker of this kind, so the cone's resonance and the coil's inductance are **not modelled** on this amp.
- **Supply**: a GZ34 from 350 V a side (the chart) into 32 µF. Hammond's JTM45 mains transformer, the [290MAEX](https://www.hammfg.com/files/parts/pdf/290MAEX.pdf), prints 129.9 Ω across its high-voltage winding and 4.5 to 4.9 Ω in its primary, which is 108 Ω a side as the rectifier sees it; with GE's figure for the tube that solves to 425 V lost for each amp more.
- **Pots**: Marshall's drawing for the JTM45 reissue (2245-01-60-02 issue 4): both volumes and Bass log, Treble, Middle and Presence linear. Which log taper is not said; 10% is used.

**Checked against the whole circuit**, tone knobs at 5 and the first volume at 5 alone: 48.3, 49.0, 48.7, 48.1, 53.2, 62.1, 68.3 and 70.8 dB at the speaker for a volt in the socket at 60, 100, 200, 400, 1k, 2k, 4k and 8k Hz; Amberline gives 48.7, 49.3, 48.9, 48.1, 53.2, 62.1, 68.4, 70.9. With Presence at 10 the circuit gives 48.4 to 86.3 and Amberline 48.8 to 84.7: within 0.5 dB everywhere but the top of Presence, which is 1.6 dB short at 8 kHz. A test holds 1 dB (1.8 dB at 8 kHz), and the second channel alone against the first (−0.3, −11.3 and −27.7 dB at 110 Hz, 1 kHz and 4 kHz) within 1 dB.

**Not checked**: no maker's signal voltages and no bench measurement of a JTM45 were found, so its gain and where it breaks up rest on the tubes' sheets and the drawing alone. Nothing here was listened to.

## Two volumes that meet at one grid

Bramble, Amberline and Foxglove each have two volume pots whose wipers go through mixing resistors to one grid (Haystack's meet with none: Haystack in volts). The capacitor from each first tube, the capacitor across a pot's upper part, the one across a mixing resistor and the grid's own capacitance all load each other, so they are solved as one network every sample (`dsp/Network`, wired by `dsp/TwoVolumes`), from the parts on the drawing and each first tube's worked-out plate resistance. The grid's capacitance is the 12AX7's 1.6 pF to its cathode and 1.7 pF to its plate, the second multiplied by the stage's gain plus one: 71 pF where that stage's cathode has no capacitor, 104 pF on Foxglove. A test compares the network with the same parts worked out a different way, at five frequencies and twelve knob positions, within 0.1 dB (0.5 dB above 5 kHz).

## Foxglove in volts

Foxglove is worked out from Unicord's drawing of the Marshall 1959, July 1970 ([el34world][e] `Marshall/Marshall_jmp_superlead_100w_1959.pdf`, its third page).

- **First tube**: each socket pair has its own half of a 12AX7. The High Treble half stands on 2.7k with 0.68 µF and feeds its volume through 2.2 nF; the Normal half stands on 820 Ω with 250 µF and feeds its volume through 22 nF. A cathode capacitor that small only holds the cathode still above a few hundred hertz: the stage gains 56.5 with it and 21.0 without, so the lows are 8.6 dB down below 234 Hz.
- **The two volumes**: 5 nF across the High Treble pot's upper part, 470k mixing resistors, 500 pF across the High Treble one.
- **Second tube**: 820 Ω with 0.68 µF (3.6 dB down below 430 Hz), then the half that follows it, then 33k, 500 pF, two 22 nF and the 250k, 1M and 25k pots.
- **Phase inverter and power tubes**: as Amberline's, with 22 nF couplings, 5.6k on each grid, 1k on each screen, four EL34s (constants fitted to Philips' sheet: Tubes, below) and 47k of feedback from the 16 Ω tap onto the 5k Presence pot. The drawing gives 100k as the other value for the feedback resistor; 47k is used.
- **Supply**: the drawing prints no voltages. Hammond's mains transformer for the 100 W Marshalls, the [290HX](https://www.hammfg.com/files/parts/pdf/290HX.pdf), gives 370.3 V with no load and has 21.08 Ω in that winding and 4.83 Ω in its primary; through the bridge into the drawing's two 100 µF in series that solves to 498 V at 100 mA and 483 V at 200 mA (130 V lost for each amp more). At the 146 mA this amp idles on that is 491 V. The drawing's 20k, 10k and 10k droppers then put the phase inverter on 340 V and the first two tubes on 291 V and 272 V. Whether a 1970 amp's own transformer matched Hammond's replacement is **not known**.
- **Bias**: set by a trimmer, so no drawing gives it. Philips' sheet has a pair of EL34s into 3.4k (this amp's two pairs share 1.7k) resting at 30 mA each; −46 V gives that here.
- **Choke**: the screens are fed through one whose resistance is not published; 105 Ω is **assumed**.
- **Transformer**: Hammond's part for the 100 W Marshalls, the [1750U](https://www.hammfg.com/files/parts/pdf/1750U.pdf): 1,700 Ω to 4, 8 and 16 Ω, 15.36 and 16.56 Ω in the primary's halves, 0.32 Ω in the 16 Ω secondary. No measured figures were found for the Dagnall or Drake originals.
- **Speaker**: a plain 16 Ω resistor, as on Amberline and for the same reason.
- **Pots**: Marshall's drawing 78331-1 (Lead models 1987 and 1959): both volumes and Bass log, Treble and Middle linear; 78331-2: Presence linear.

**Checked against the whole circuit**, tone knobs at 5. The High Treble volume at 5 alone: 42.0, 48.4, 56.3, 62.5, 70.6, 75.7, 77.7 and 78.1 dB at the speaker for a volt in the socket at 60, 100, 200, 400, 1k, 2k, 4k and 8k Hz; Foxglove gives 42.0, 48.5, 56.5, 62.5, 69.8, 75.2, 77.7, 78.2. The Normal volume at 5 alone: 53.3, 54.2, 53.9, 52.1, 50.7, 48.9, 44.6, 38.9; Foxglove gives 53.5, 54.3, 53.9, 51.7, 49.6, 48.2, 44.3, 38.8. With Presence at 10 both stay within 1 dB. A test holds 1.2 dB.

**Not checked**: no maker's voltage chart, signal voltages or bench measurement was found for this drawing, so its rest points, gain and where it breaks up rest on the drawing, the tubes' sheets and Hammond's transformer figures. The EL34 fit is weakest at the knee, which is where a power tube clips. Nothing here was listened to.

## Haystack in volts

Haystack is worked out from Fender's schematic and layout of the Deluxe, model 5E3 ([el34world][e] `Fender/Fender_deluxe_5e3.pdf`). Neither sheet prints a voltage. Fender's own figures for this circuit are on the service diagram of its '57 Deluxe, the same circuit built again ([its service diagram](https://www.thetubestore.com/lib/thetubestore/schematics/Fender/Fender-57-Deluxe-Schematic.pdf), 0073201000 rev. B): at rated line, no signal, give or take 20%, +370 V at the rectifier, +320 V on the screens, +250 V on the small tubes' resistors, +21.2 V on the 6V6GTs' cathodes, +204 V and +46 V on the splitter, +165 V and +1.25 V on the tube before it.

- **First tube**: a 12AY7, both halves on one 820 Ω with 25 µF, 100k on each plate, one half for each pair of sockets.
- **Volumes and Tone** (`dsp/TweedVolumes`): there are no mixing resistors. Each plate goes through 0.1 µF to its volume pot's wiper; one end of each pot is at ground and the other ends meet on the next grid. The Tone pot's wiper is on that grid as well, with 500 pF from the first volume's wiper on its top and 5 nF to ground under it. So a volume turned up puts its tube's plate nearly straight onto the grid, where it loads the other channel, and the Tone moves both. All of it is solved as one network every sample (`dsp/Network`, the same solver the two-volume amps use), with the grid's capacitance as 107 pF (the 12AX7's 1.6 pF and 1.7 pF, the second times the stage's gain of 61 plus one).
- **Second tube and splitter**: a 12AX7 half on 1.5k with 25 µF and 100k, then 20 nF (the layout's value; the schematic's is unmarked) into the other half, which splits the signal with 56k on its plate and 1.5k and 56k under its cathode, its grid's 1M going to where those two meet. No feedback.
- **Power tubes**: two 6V6GT, 0.1 µF and 220k and 1.5k on each grid, their cathodes sharing 250 Ω with 25 µF, their screens fed through 5k with 16 µF. They bias themselves: the rest point is solved from the resistor and the tube's law, and the capacitor's charge follows the current, so the bias grows when they are driven (Power tubes that bias themselves, below).
- **Supply**: +370 V at rest, Fender's printed figure. On it the 5E3 drawing solved as one circuit has 326.6 V on the screens (320 printed), 237 V on the small tubes' resistors (250 printed, with a 12AX7 first where the drawing has a 12AY7, which draws more), 20.5 V on the cathodes (21.2), 192.6 V and 45.7 V on the splitter (204 and 46), 153.9 V and 1.25 V before it (165 and 1.25). The gain of that tube is 61 where the diagram's own signal voltages give 58 (300 mV in, 17.4 V out). Each 6V6GT rests at 13.3 W, inside RCA's 14 W. How far the supply falls when played hard is not printed anywhere: it is 895 V for each amp drawn, worked out from GE's 5Y3GT sheet ([ET-T965](https://frank.pocnet.net/sheets/093/5/5Y3GT.pdf)) and the windings of Hammond's replacement mains transformer (the [290BBX](https://www.hammfg.com/files/parts/pdf/290BBX.pdf)), and that part is **not Fender's**. The reissue differs from the drawing in a 4.7k for the 5k, 470 Ω on each screen, diodes before the rectifier and its transformers; the 5E3's values are the ones used.
- **Transformer**: Hammond's for the 5E3, the [1750E](https://www.hammfg.com/files/parts/pdf/1750E.pdf): 8,500 Ω to 8 Ω, 150 Ω in each half of the primary, 0.45 Ω in the secondary. No figures were found for Fender's own (the Triad parts).
- **Speaker**: Jensen's curve for today's P12R, 8 Ω, in free air ([its sheet](https://www.jensentone.com/specification-sheet/41)): 6.7 Ω at the bottom, 38 Ω at 80 Hz, 8.9 at 1 kHz, 34 at 20 kHz, fitted to 2.8% rms. A fifties one in its cabinet was not measured.
- **Pots**: the 5E3 layout gives only 1 MEG for all three. Fender's '57 Deluxe diagram marks all three `1M 10A`, read here as audio pots with 10% of the track behind the wiper half way round; the diagram does not spell the code out.
- **The driver's grid**: when it is driven past its cathode it takes current through whatever feeds it, which here is the network, from about 10k with everything up to 235k at low settings. One figure, 160k (the middle settings at 1 kHz), stands for all of them: how the second tube clips at the extremes is that much off.

**Checked against the whole circuit**, the lead in both channels, at 60, 100, 200, 400, 1k, 2k, 4k and 8k Hz in dB at the speaker for a volt in the sockets. First volume at 5, Tone at 5: 54.8, 54.1, 48.1, 47.5, 49.3, 51.0, 52.7, 55.1. Tone at 0: 55.4, 54.8, 48.1, 45.0, 40.7, 36.7, 32.6, 29.6. Tone at 10: 55.3, 56.8, 54.1, 56.4, 61.5, 64.3, 66.5, 69.6. First volume at 10: 64.9, 66.3, 62.7, 63.0, 64.8, 66.4, 68.2, 71.2. Second volume at 5 as well: 60.9, 59.9, 53.0, 51.6, 53.0, 54.5, 56.2, 58.7. A test holds eleven such settings within 1 dB, and the rest voltages above.

**Not checked**: no measurement of an original fifties amp was found, only Fender's figures for its reissue and one owner's reading of an original mains transformer (about 350 V loaded on 110 V mains). No figures were found for Fender's own transformers (the Triad parts) or a fifties speaker. How far the supply sags and the cathodes rise when it is played hard follows from the parts and was not compared with a real one. The diagram's output figure (10 V into 8 Ω, 12.5 W at 5% distortion) was not tested against. Nothing here was listened to.

## Little Ember in volts

Little Ember is worked out from Fender's schematic and layout of the Champ, model 5F1 ([thetubestore's copy](https://www.thetubestore.com/lib/thetubestore/schematics/Fender/Fender-Champ-5F1-Schematic.pdf)). The layout prints voltages, give or take 20%: +340 V at the rectifier, +295 V on the screen, +250 V on the triodes' resistors, +150 V (+160 V on one sheet) and +1.5 V on each triode, +18 V on the 6V6GT's cathode.

- **First triode**: half a 12AX7, 100k on its plate, 1.5k under its cathode with no capacitor, then 20 nF into the 1M volume.
- **Second triode**: the other half, 100k and 1.5k again with no capacitor, and 22k from the speaker to that cathode: 4.4 dB of feedback.
- **Power tube** (`dsp/SingleEnded`): 20 nF and 220k into one 6V6GT on 470 Ω with 25 µF, its screen fed through 10k with 8 µF. All of its current runs through the whole primary, so the transformer's inductance carries it and loses the lows; the tube runs out of current one way and of voltage the other, so it clips unevenly.
- **Supply**: +340 V as printed. On it the whole circuit has 299 V on the screen and 259 V on the triodes (printed 295 and 250), 168 V and 1.36 V on the first triode, 166 V and 1.30 V on the second, and 18.2 V on the 6V6GT's cathode with 36.5 mA through its plate: all inside the drawing's 20%. How far it falls under load is not printed: 1,200 V for each amp more, from a 5Y3GT (GE's sheet, as for Haystack) on Hammond's replacement mains transformer, the [290AX](https://www.hammfg.com/files/parts/pdf/290AX.pdf) (277 Ω in its high-voltage winding, 3.9 Ω in its primary). That transformer's own voltage would give 400 V, not the 340 V Fender prints, so only its resistance is used.
- **Transformer**: Hammond's for this amp, the [1750C](https://www.hammfg.com/files/parts/pdf/1750C.pdf): 5,000 Ω to 3.2 Ω, 14.25 H and 256 Ω in the primary, 0.295 Ω in the secondary. No figures were found for Fender's own.
- **Speaker**: Jensen's curve for today's P8R, 4 Ω, in free air ([its sheet](https://www.jensentone.com/specification-sheet/44)): 3.4 Ω at the bottom, 16 Ω at 129 Hz, 4.0 at 1 kHz, 14 at 20 kHz, fitted to 1.9% rms.
- **Pot**: 1 MEG on the drawing; taken as an audio pot with 10% behind the wiper half way round, which is **assumed**. What the second triode's grid is fed through moves with it; 90k (the volume at 5) stands for all settings.

**Checked against the whole circuit**, at 60, 100, 200, 400, 1k, 2k, 4k and 8k Hz in dB at the speaker for a volt in the socket. Volume at 5: 24.6, 27.9, 26.9, 26.1, 26.8, 27.7, 28.5, 29.5; at 10: 44.4, 47.7, 46.7, 45.9, 46.6, 47.5, 48.4, 49.4. A test holds Little Ember to these and to the rows at 3 and 7 within 1 dB. **Checked driven hard**: the back half was also stepped through time with nothing tabled (the tubes' law solved afresh each step). With a 1 kHz sine of 0.8 V on the second triode's grid that gives +4.19 and −5.11 V at a 3.2 Ω resistor, and with 2 V +5.17 and −6.50 V (4.99 V rms: 7.8 W of a clipped wave) with the cathode risen to 20.1 V; `dsp/SingleEnded` gives +4.20, −5.13 and +5.15, −6.50 with 20.1 V. A test holds eight such cases within 3%.

**Not checked**: no measurement of a real one driven hard, and no figure for its power, was found; Fender's drawing gives only the rest voltages. Nothing here was listened to.

## Hearthlight in volts

Hearthlight is worked out from Fender's schematic and layout of the Princeton, model 5F2-A ([thetubestore's copy](https://www.thetubestore.com/lib/thetubestore/schematics/Fender/Fender-Princeton-5F2A-Schematic.pdf)). It is Little Ember's circuit with two changes, and everything not named here is as there.

- **First triode**: its 1.5k has 25 µF across it.
- **Volume and Tone** (`dsp/TweedVolumes`): the first triode feeds the top of the 1M Volume through 20 nF, and the Tone pot's wiper is on that same point. One end of the Tone pot goes through 5 nF to ground and the other through 500 pF to the Volume's wiper, so the Tone turned up lets treble past the Volume, most of all with the Volume low. Solved as one network every sample, with the second triode's grid as 28 pF. The layout marks both pots **1 MEG. LIN.**, so both are linear.
- **Supply**: the 5F2-A's sheets print no voltages. Fender's schematic of the Harvard, model 6G10 ([el34world][e] `Fender/Fender_harvard_6g10.pdf`), is the same circuit part for part and prints them, give or take 20%: +360 V at the rectifier, +320 V on the screen, +280 V on the triodes' resistors, +190 V and +1.4 V on each triode, +350 V on the 6V6GT's plate, +20 V on its cathode. On 360 V the 5F2-A drawing solved as one circuit has 316.7, 274.2, 178.8 and 1.43, 176.5 and 1.37, 350.0 and 19.4 V there. The Harvard's transformers are other parts (125P1A and 125A2A against 66079 and 265), and no figures were found for any of them. The second 16 µF on the rectifier is in.
- **Transformer and speaker**: as Little Ember (the 1750C, and Jensen's P8R into its 3.2 Ω tap). The cabinet it is drawn in and plays through by default is a ten's, as before.
- What the second triode's grid is fed through runs from 36k with the Volume at 10 to 195k at 5; 195k stands for all settings.

**Checked against the whole circuit**, at 60, 100, 200, 400, 1k, 2k, 4k and 8k Hz in dB at the speaker for a volt in the socket. Volume 5, Tone 5: 43.0, 46.7, 46.4, 46.5, 48.0, 49.1, 49.9, 50.6. Tone 0: 42.6, 46.0, 45.3, 44.5, 43.3, 40.2, 35.7, 30.7. Tone 10: 43.6, 47.2, 46.6, 46.5, 49.3, 51.7, 53.2, 54.4. Volume 1, Tone 10: 29.6 at 60 Hz and 52.0 at 8 kHz. A test holds nine such settings within 1 dB, and the rest voltages above.

**Not checked**: no measurement of a real 5F2-A and no figure for its power was found; the voltages are Fender's for the Harvard. Nothing here was listened to.

## Tarpit in volts

Tarpit is worked out from Sunn's drawing of the Model T, D-1029 revision A of 25 September 1973 ([el34world][e] `Sunn/Sunn_model_t.pdf`). Every value was read at zoom and read again against Sunn's later drawing of the same amp (`Sunn/Sunn_model_t_super.pdf`, revision C), which is a cleaner scan; where the two differ the 1973 one is used and the difference is given.

- **Sockets and first tube**: 68k in each lead and 1M to ground. Both halves of a 12AX7 stand on one 680 Ω with 250 µF (the later drawing: 220 µF), 100k on each plate, on the 351 V supply. Each feeds its 1M volume through 22 nF.
- **The two volumes**: 470k mixing resistors, 470 pF across the Brite one. Solved as one network, so each loads the other.
- **Second tube**: 100k and 820 Ω with a capacitor across it printed "22" with its polarity marked (read as 22 µF; the later drawing's second stage is different and cannot confirm it), then the half that follows it on 100k.
- **Tone controls**: 270 pF, 56k, two 22 nF, Treble 250k, Bass 1M, Mid Range 25k; then the Master, a 1M pot, which loads them.
- **Phase inverter**: 22 nF in, 1M leaks, 470 Ω and 4.7k under the pair, 82k and 120k on the plates with **270 pF from one plate to the other**, on the 419 V supply. The feedback is 22k from the 16 Ω tap (twice the 4 Ω tap's voltage) onto 10k; Presence is a 25k pot in series with 22 nF across that 10k.
- **Power tubes**: four 6550, 0.25 µF couplings, 100k leaks, 1k on each grid, **47 Ω in each plate's lead** (the later drawing: 50 Ω) and **1.5k from each screen to a tap on the output transformer** (ultra-linear).
- **Pots**: the drawing's notes: both volumes, the Master, Bass, Mid Range and Treble linear; Presence reverse log, taken as CTS's audio curve turned round.
- **Voltages**: Sunn's own, printed on the drawing with no signal: 519 V on the output transformer's centre, 419 V and 351 V on the two supplies under it, and −53 V on the 6550s' grids (its note has the bias set to −55 V with the amp on standby, and the chart reads −55 V again at full output).
- **6550**: constants fitted here to [Tung-Sol's sheet](https://frank.pocnet.net/sheets/127/6/6550.pdf): 233 points of its plate charts at 250 and 300 V on the screen and of its transfer chart, 57 of screen current. On average 5.6% out on those points, 6.3% on the transfer chart, 11% on the sheet's triode chart and 14% on its ultra-linear chart, which were not fitted. The sheet's own charts disagree with each other near cut-off, and none is drawn with more than 300 V on the screen in pentode or past 450 V ultra-linear: **this amp rests at 519 V, beyond the sheet**. The fit rests each tube at 88 mA here, 48 W, which is over the sheet's 42 W limit; Sunn's chart has the plates 12 V and the screens 15 V under the supply, which a current that high through 47 Ω and the winding would more than account for, but the winding's resistance is not known, so **the rest current is not established**. The sheet gives no grid current: the 6L6GC's is used. Its screen current is drawn starting as softly as the plate's (`Tube::softScreen`), because the sheet has the screen still drawing at this amp's rest point and the plain form has none there.
- **Output transformer**: Sunn's part 28-1717. Mercury Magnetics lists its replacement (SUNN-MODEL-T-O, at mercurymagnetics.com) as 2.2k to 2, 4, 8 and 16 Ω, which is used; its sheet shows the two ultra-linear taps and no figures. Where the screen taps are and what the windings' resistance is were **not found** for Sunn's part or Mercury's. Both are taken from Hammond's [1650T](https://www.hammfg.com/files/parts/pdf/1650T.pdf), a 120 W ultra-linear transformer of 1.9k that is not a stated replacement: taps at 40% of the primary's voltage (the tap Tung-Sol's own ultra-linear chart is drawn for), 47.1 Ω end to end, 0.23 and 0.36 Ω in its two secondary windings (taken side by side for 4 Ω: 0.14 Ω).
- **Supply**: the drawing has 20 µF, two 1 H chokes side by side, and 20 µF at the output transformer's centre; the model has one reservoir of 40 µF. Sunn prints the supply at 481 V with 24.5 V across 4 Ω (150 W); 230 Ω for each amp drawn puts the model there. That figure is set to land on Sunn's number and depends on the rest current above. The two lower supplies are held at their no-signal voltages; Sunn has them 29 V and 21 V lower at full output.
- **Speaker**: a plain 4 Ω resistor, as Sunn's test has it.

**Checked against the whole circuit**, solved as one with the same parts and tube constants, the lead in both channels as Sunn's test has it, dB at the 4 Ω load for a volt at the sockets, at 60, 100, 200, 400, 1k, 2k, 4k and 8k Hz. Brite Volume at 5, tone knobs at 5, Master at 10, Presence at 0: 55.3, 54.6, 52.1, 48.9, 50.1, 54.6, 57.0, 56.5. Normal Volume at 5 alone: 55.3, 54.5, 51.7, 47.6, 45.0, 44.7, 41.8, 36.9. Everything at 10: 62.3, 61.2, 58.3, 56.9, 63.2, 72.1, 80.7, 87.3. Sixteen settings, among them each tone knob at both stops, the Master at 2 and 5 and Presence at 5 and 10, are held by a test to within 1 dB; Tarpit is within 0.7 dB at all of them.

**Checked against Sunn's chart** (no signal; Tarpit first): 225.7 V and 1.70 V on the first tube (227 and 1.71; Sunn has 232 V on the other half's plate, which the shared cathode cannot explain), 198.1 V and 1.25 V on the second (203 and 1.3), 198.7 V on the follower's cathode (205), 38.0 V under the inverter (38) with 274.5 and 252.2 V on its plates (271 and 251), 510.7 V on the 6550s' plates (507) and 509.1 V on their screens (504).

**Not checked, and not known**: how hard it can be played before it breaks up. Sunn gives 150 W and no distortion figure. With the transformer's tap, load and resistance and the three 6550 fits tried across their plausible ranges, the stage solved as a circuit reaches the edge of grid current at between 101 and 153 W; Tarpit as built here gives Sunn's 24.5 V at about 10% distortion. So its clean tone and controls rest on the drawing, and its breakup on a tube fitted beyond its sheet and a transformer whose taps and copper are another maker's. No capture or recording of a Model T was measured (real ones are listed on tone3000.com, whose licence doesn't allow passing them on). Nothing here was listened to.

## Power tubes that bias themselves

Where the power tubes' cathodes share a resistor, the bias is what their own current drops across it (`PowerParts::cathodeOhms`). The rest point is solved from the resistor and the tube's law. RCA's 6V6GTA sheet ([its class AB1 table](https://frank.pocnet.net/sheets/049/6/6V6.pdf), two tubes: 285 V on plates and screens, −19 V, 70 mA and 4 mA at rest, 14 W into 8,000 Ω) is the check: with 304 V of supply and the resistor that drops 19 V at 74 mA, the solve rests at 19.1 V and 74.3 mA, and with a fixed −19 V it gives 14.7 W. Driven as hard with the resistor and 25 µF, the cathodes rise to 22.1 V and it gives 11.1 W: the sheet has no figure for that, so it rests on the tube's law alone.

## Tubes, pots and rectifiers

- The GE sheets: [12AX7](https://frank.pocnet.net/sheets/093/1/12AX7.pdf), [12AT7](https://frank.pocnet.net/sheets/093/1/12AT7.pdf), [GL-6072, the 12AY7](https://frank.pocnet.net/sheets/093/6/6072.pdf), [6V6GT](https://frank.pocnet.net/sheets/093/6/6V6GT.pdf), [6L6GC](https://frank.pocnet.net/sheets/093/6/6L6GC.pdf).
- Pots: [CTS series 450G](https://www.planetz.com/guitar/450G_1-6-10.pdf), page 2. Its table gives each taper's share of the track half way round (A 10%, B 15%, J 30%) and its chart draws the whole curve: nothing until 14% of the turn, a straight line to the half-way figure, then a curve to a point all the tapers share at 92% of the turn. The chart is line art in the file, so the three curves in OpenRig were taken from its drawn coordinates every 5% of the turn, not read by eye: curve A passes 4.4, 10.2, 22, 37, 57 and 86% at 30, 50, 60, 70, 80 and 90% of the turn; curve J 13.3, 30, 41, 55, 71 and 90%. Fender's parts lists name the tapers ("30A J TAPER", "10A AUDIO"), which are CTS's letters; they don't name the maker, and CTS gives no tolerance for the curves.
- How others do this, read before building it: Mačák's thesis and DAFx-10 paper (stages as tables, the phase inverter solved as a pair, the power tubes with the supply's voltage as an input, and why stages solved apart miss the bias shift the next grid causes); Pakarinen and Yeh's review; Yeh's thesis; the Valve Wizard's pages on the long-tailed pair and the supply; Aiken on blocking. Whole-amp SPICE files by others exist for several of these amps and were read, not used.

## Levels

Inside a rig a full-scale sine is a signal of **12 dBu** at the guitar lead (`src/dsp/Level.h`). The player can give their interface's own figure in Preferences, and the input is then turned up or down by the difference. 12 is where the instrument inputs of the commonest interfaces sit at their lowest gain, so an interface nobody has described is taken to be that. A capture that says what level it was made at (`input_level_dbu`) is fed at that level.

The interfaces offered by name, and where each figure is from. All are the maker's own figure for the instrument input at its lowest gain. Three pages were read directly; the others were read through a search of the maker's site, because the page itself would not open, and are marked so.

| Interface | dBu at full scale | From |
|---|---|---|
| Audient iD4 MkII | 12 | [specifications](https://docs.audient.com/id4/technical-specifications/): "12 dBu = 0 dBFS" |
| MOTU M2, M4 | 16 | [user guide](https://cdn-data.motu.com/manuals/usb-c-audio/M_Series_User_Guide.pdf), appendix B |
| Behringer UMC22 | 2 | [product page](https://www.behringer.com/en/products/0805-AAJ). It doesn't say at what gain |
| Focusrite Scarlett Solo, 2i2, 4i4 (4th gen) | 12 | [specifications](https://userguides.focusrite.com/hc/en-gb/articles/19640392541202-Scarlett-2i2-4th-Gen-Specifications), by search |
| Focusrite Scarlett Solo, 2i2 (3rd gen) | 12.5 | [specifications](https://userguides.focusrite.com/hc/en-gb/articles/23031328747026-2i2-3rd-Gen-specifications), by search |
| Focusrite Scarlett 2i2 (2nd gen) | 13 | its user guide, by search |
| Focusrite Clarett+ 2Pre | 15 | [specifications](https://userguides.focusrite.com/hc/en-gb/articles/18577812159250-Clarett-2Pre-technical-specifications), by search |
| Universal Audio Volt 1, 2, 276 | 12.5 | [hardware manuals](https://help.uaudio.com/hc/en-us/articles/4409183769620-Volt-2-Hardware-Manual), by search. The second-generation Volt 2 is 13 and isn't listed |
| Universal Audio Apollo Twin X | 12.2 | [hardware manual](https://media.uaudio.com/support/manuals/hardware/Apollo%20Twin%20X%20Hardware%20Manual.pdf), by search. The second generation is 12.4 |
| Universal Audio Apollo Solo | 12.5 | its manual, by search |
| Audient EVO 4 | 10 | [specifications](https://docs.audient.com/evo4/specifications/), by search |
| Solid State Logic SSL 2, SSL 2+ (both versions) | 15 | [the maker's comparison](https://support.solidstatelogic.com/hc/en-gb/articles/21551651147677-SSL-2-2-MKII-Audio-Performance-Specifications-Compared-to-MKI), by search |
| Arturia MiniFuse 2 | 11.5 | [manual](https://dl.arturia.net/products/minifuse-2/manual/minifuse-2_Manual_1_5_0_EN.pdf), by search |
| Steinberg UR22C | 11.2 | [manual](https://download.steinberg.net/downloads_hardware/UR-C/Manuals/UR22C_Operation_Manual_English.pdf), by search: +9.0 dBV |
| Steinberg UR22mkII | 10.7 | its manual, by search: +8.5 dBV |
| Tascam US-2x2HR | 12.2 | [manual](https://tascam.com/us/product/us-2x2hr), by search: +10 dBV |
| Zoom UAC-232 | 11.5 | [manual](https://zoomcorp.com/manuals/uac-232-en/), by search |
| IK Multimedia AXE I/O | 14 | [specifications](https://www.ikmultimedia.com/products/axeio/index.php?p=specs), by search |
| IK Multimedia iRig HD X | 9 | [specifications](https://www.ikmultimedia.com/products/irighdx/index.php?p=specs), by search |

Left out because the maker's own pages disagree or don't say which input the figure is for: Audient iD14 MkII, PreSonus Studio 24c, Roland Rubix22, Antelope Zen Go, Behringer UMC202HD and UMC204HD, and the RME Babyface Pro FS, whose figure depends on a setting. No figure was found for the PreSonus AudioBox USB 96, M-Audio M-Track Solo and Duo, Native Instruments Komplete Audio 1 and 2, or Line 6 Helix.

## No figures found

These were made with a kind of gear in mind, but nothing published was found to check them against, so the app doesn't name a product: Flanger, Reel Echo, Oil Can Echo, Torn Fuzz, the stage, oversized and folded-horn cabinets, the open 4x10 and 1x15, and the Bright 120, Small Condenser, Vintage Ribbon and Tube Condenser parts.
