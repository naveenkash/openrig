# Where the gear's numbers come from

This page lists the published circuits and data behind OpenRig's gear, and says which numbers are estimates. The product names are trademarks of their owners; see [TRADEMARKS.md](TRADEMARKS.md).

**How to read it.** A model here follows a circuit. It isn't a copy of one unit, and none of it has been compared with the real thing on a bench or by ear. Schematics were read by eye, some from poor scans, and several are redraws, clones or one version out of many. Speaker and microphone curves were read off data sheets.

**What is estimated everywhere:** how much signal arrives at each stage, the range of the Gain and Drive knobs, the output level, how the power supply sags, the exact shape of each clipping curve, and what the presence, depth and bright controls do. Amps with no Middle, Depth or Presence knob still have ours. A stage that hardly amplifies lows (a small cathode capacitor) and a bright capacitor across a resistor are both drawn as a simple step below a frequency.

## Amps

From the drawings: the tone circuit and where it sits, how many stages follow the volume knob, which one is biased cold, and the capacitors between them.

| Model | Follows | Drawing |
|---|---|---|
| Silverbell | Fender Twin Reverb AB763 | [el34world][e] `Fender/Fender_twin_reverb_ab763_schem.pdf` |
| Porchlight | Fender Deluxe Reverb AB763 | [robrobinette.com](https://robrobinette.com/images/Guitar/Deluxe_Models/AB763_Deluxe_Reverb_Annotated_Schematic.jpg) |
| Hearthlight | Fender Princeton 5F2-A | [el34world][e] `Fender/Fender_princeton_5f2a_schem.pdf` |
| Little Ember | Fender Champ 5F1 | [el34world][e] `Fender/Fender_champ_5f1_schem.pdf` |
| Haystack | Fender Deluxe 5E3 | [el34world][e] `Fender/Fender_deluxe_5e3.pdf`, [ampbooks](https://ampbooks.com/mobile/classic-circuits/fender-deluxe-5e3/) |
| Bramble | Fender Bassman 5F6-A | [el34world][e] `Fender/Fender_bassman_5f6a_schem.gif` |
| Glasswing | Roland JC-120 | [el34world][e] `Roland/Roland_jazz_chorus.pdf` |
| Highmoor | Hiwatt DR103, serial 903 | [hiwatt.org](https://hiwatt.org/Schematics/DR103sn903pre.gif) (serial 1489 differs) |
| Amberline | Marshall JTM45 | [el34world][e] `Marshall/Marshall_jtm45_readable.pdf` |
| Foxglove | Marshall 1959 Super Lead, 1988 | [el34world][e] `Marshall/Marshall_jcm800_superlead_100w_1959.pdf` |
| Larkspur | Marshall 18 Watt | [drtube.com](https://www.drtube.com/schematics/marshall/18w.gif) |
| Nightjar | Marshall JCM800 2203 | [el34world][e] `Marshall/Marshall_jcm800_lead_mstvol_100w_2203.pdf` |
| Redline | Marshall Silver Jubilee 2555 | [el34world][e] `Marshall/Marshall_25aniv_silverjubilee_50_100w_2555.pdf`. Its tone circuit isn't a standard one: ours is the nearest fit |
| Chimewood | Vox AC30 Top Boost | [el34world][e] `Vox/Vox_ac30hwschematic.pdf` (a reissue) |
| Rustwater | Orange OR120 | [el34world][e] `Orange/Orange_graphic_mkii_or120.pdf` |
| Quickthorn | Trainwreck Express | [ampgarage.com](https://ampgarage.com/forum/files/wreckxpr.pdf) (redraws, which disagree) |
| Dustbowl | Supro 1624T and S6420 | [el34world][e] `Supro/` |
| Tarpit | Sunn Model T, 1973 | [el34world][e] `Sunn/Sunn_model_t.pdf` |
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

## No figures found

These were made with a kind of gear in mind, but nothing published was found to check them against, so the app doesn't name a product: Flanger, Reel Echo, Oil Can Echo, Torn Fuzz, the stage, oversized and folded-horn cabinets, the open 4x10 and 1x15, and the Bright 120, Small Condenser, Vintage Ribbon and Tube Condenser parts.
