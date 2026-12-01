<!-- © 2026 Danvion Michael Grant — all rights reserved -->
# Vocal Filter

A vocal multi-effect plugin for **FL Studio** (VST3 on Windows and macOS, plus AU on macOS) by Danvion Michael Grant.

All **490 effects** from your list are inside one plugin:

- **365 effect types** in **15 modules** (one module per processing category). Turn on any combination of modules; they run as one chain.
- **125 ready-made chains** (the genre, sci-fi, live, routing and broadcast lists) in the preset bar at the top.

| | |
|---|---|
| Plugin name | Vocal Filter |
| Type | Effect (Mixer insert slot) |
| Plugin code | `Vflt` (manufacturer `Dmgr`). Codes already used: `Carp` Custom Arp, `Ghat` Glitch Hats, `Vflt` Vocal Filter |
| Bundle ID | com.dmgrant.vocalfilter |
| Formats | VST3, Standalone, AU (macOS) |
| Window | 1000 x 640 |

## How to use it

1. Put **Vocal Filter** in a Mixer insert slot on your vocal track.
2. Click a **module** on the left (1 Pitch ... 15 Physical).
3. Choose an **EFFECT** from that module's list (or step with `<` `>`). Choosing one turns the module on and loads sensible knob settings.
4. Shape it with the knobs. Each module has its own **MIX** knob (dry/wet).
5. Turn on more modules to build a chain. The **SIGNAL CHAIN** strip shows what is running, in order.
6. Or click the **preset bar** at the top for a full chain (for example *Travis Scott / Trap Ad-Lib Wash*). Use **INIT** to switch everything off.

Global controls: **Input**, **Output**, **Mix**, **Key** and **Scale** (used by the tuners, harmonizers, choirs and the scale-locked spectral effects), **Order**, **Limiter** (safety, -1 dB) and **Seed**. The same seed always plays back the same random glitches and voice drift.

**Order: Standard** runs Restoration > EQ > Dynamics > Pitch > Synthesis > Doubling > Saturation > Enhance > Physical > Modulation > Spectral > Glitch > Delay > Reverb > Stereo.
**Order: Space First** moves Delay and Reverb before Dynamics, Saturation, Enhance and Physical, for chains such as reverb-into-distortion or reverb-into-compression.

## The 15 modules

| # | Module | Effects | Effect types |
|---|---|---|---|
| 1 | **Pitch** — Pitch, Harmony & Tuning FX | 15 | Octave Down Shift (Sub-Vocal), Fifth Interval Harmonizer, Third Interval Harmonizer, MIDI-Controlled Harmonizer, Intelligent Scale Harmonizer, Micro-Pitch Shifting, Pitch Glide / Portamento, Pitch Dive / Drop, Pitch Riser, Detuned Unison, Chromatic Quantizer, Microtonal / Quarter-Tone Tuning, Formant-Preserving Pitch Shift, Formant-Linked Pitch Shift (Varispeed), Auto-Key Detection Tracking |
| 2 | **EQ** — Equalization & Filtering FX | 25 | High-Pass Filter (HPF), Low-Pass Filter (LPF), Band-Pass Filter, Telephone Filter, Megaphone Filter, AM Radio Filter, Parametric EQ, Dynamic EQ, Linear-Phase EQ, Minimum-Phase EQ, Graphic EQ, Tilt EQ, Pultec-Style EQ (Boost/Cut Trick), Baxandall Shelf EQ, Air Shelf (10–20 kHz Boost), Proximity Cut, Mud Cut (200–400 Hz Dip), Presence Boost (3–5 kHz), Notch Filter, Peak & Sweep Resonance Cut, Formant / Vowel Filter, Comb Filter, All-Pass Filter, Auto-Wah / Envelope Filter, LFO-Modulated Filter Sweep |
| 3 | **Dynamics** — Dynamics & Compression FX | 25 | VCA Compressor, FET Compressor (1176-Style), Optical Compressor (LA-2A-Style), Tube / Vari-Mu Compressor, Diode-Bridge Compressor, Multiband Compressor, Parallel (New York) Compression, Serial Compression, Upward Compression, Downward Expansion, Upward Expansion, Noise Gate, Soft-Knee Gate, Brickwall Limiter, True-Peak Limiter, Vocal Maximizer, Soft Clipper, Hard Clipper, Transient Shaper (Attack Boost), Transient Shaper (Sustain Boost), Automatic Vocal Rider, Sidechain Ducking, Reverse Sidechain (Instrumental Ducking), All-Buttons-In (British Mode), RMS-Sensing Leveler |
| 4 | **Reverb** — Reverb & Spatial Ambience FX | 25 | Plate Reverb, Spring Reverb, Small Room Reverb, Vocal Booth / Studio Ambience, Acoustic Chamber Reverb, Concert Hall Reverb, Cathedral / Church Reverb, Arena / Stadium Reverb, Convolution (IR) Reverb, Algorithmic Reverb, Shimmer Reverb, Gated Reverb, Reverse Reverb, Non-Linear Reverb, Freeze Reverb, Pre-Delayed Reverb, Ducking Reverb, Abbey Road Reverb Trick, Dark / Lo-Fi Reverb, Modulated Reverb, Spring Tank Kick / Crash, Tiled Bathroom / Shower Reverb, Cave / Cavern Reverb, Stereo-to-Mono Vintage Reverb, Granular Reverb |
| 5 | **Delay** — Delay & Echo FX | 25 | Slapback Delay, Tape Echo (Space Echo-Style), Analog BBD (Bucket Brigade) Delay, Clean Digital Delay, Ping-Pong Delay, Quarter-Note Delay, Eighth-Note Delay, Dotted-Eighth Delay, Triplet Delay, Half-Note / Whole-Note Delay, Multi-Tap Delay, Throw Delay (Dub Throw), Ducking Delay, Reverse Delay, Modulated Delay, Pitch-Shifted Delay (Crystallizer), Filtered / Telephone Delay, Doubling Echo, Haas Micro-Delay, Diffusion Delay, Self-Oscillating Feedback Delay, Granular Delay, Post-Reverb Delay, Cross-Feedback Stereo Delay, Oil-Can Delay |
| 6 | **Modulation** — Modulation FX | 25 | Classic Chorus, Ensemble Chorus, Dimension-D Spatial Chorus, Tri-Chorus, Standard Flanger, Through-Zero Flanger, Negative-Feedback Flanger, Classic Phaser, 4-Stage Phaser, 12-Stage Phaser, Barber-Pole Phaser, Vibrato (Pitch LFO), Tremolo (Amplitude LFO), Harmonic Tremolo, Auto-Pan, Rotary Speaker (Leslie), Ring Modulation, Frequency Shifter, Amplitude Modulation (Audio-Rate), Uni-Vibe Emulation, BBD Analog Chorus, Stereo Detune Modulator, Envelope-Triggered Modulation, Random / Sample-and-Hold Mod, Cross-Modulation (FM Vocal) |
| 7 | **Saturation** — Saturation, Distortion & Lo-Fi FX | 25 | Triode Tube Saturation, Pentode Tube Saturation, Tape Saturation, Transformer Saturation, Console Preamp Drive, Overdrive, Hard Fuzz, Octave Fuzz, Diode Distortion, Wavefolding, Custom Waveshaping, Bitcrushing, Sample Rate Reduction (Downsampling), Vinyl Crackle & Pop, Cassette Tape Warble, VHS / Hi-Fi Tape Degradation, MP3 / Low-Bitrate Codec Artifacting, Multiband Distortion, Parallel Distortion, Asymmetric Clipping, Tape Hiss & Noise Floor Injection, PWM (Pulse Width) Distortion, Rectification (Half/Full Wave), Blown Speaker Emulation, Exciter Distortion |
| 8 | **Stereo** — Stereo Imaging & Spatialization FX | 25 | Mid/Side (M/S) Width Expansion, Mid/Side EQ, Stereo Widener (Phase-Based), Comb-Filter Stereoizer, Haas Stereo Panning, Mono Maker (Low-End Centering), LCR (Left-Center-Right) Hard Panning, Binaural 3D Panning (HRTF), Ambisonic Spatializer, Dolby Atmos / Object Panning, Doppler Effect, Distance / Air Absorption Modeling, Early-Reflection Positioning, Stereo Rotation, Channel Swapping, Polarity / Phase Inversion, Dynamic Stereo Widener, Frequency-Split Panning, Pseudo-Stereo Reverb Spread, Center Channel Extraction / Isolation, Phantom Center Focusing, Auto-Panning Micro-Drift, Binaural Beat Layering, Crossfeed Simulation, Front-to-Back Depth Panning |
| 9 | **Doubling** — Vocal Doubling, Layering & Choir FX | 25 | ADT (Artificial Double Tracking), 2-Voice Stereo Doubler, 4-Voice Quad Stacker, Natural Humanizer Doubler, Choir Generator (8–32 Voices), Gang Vocal Simulator, Stadium Crowd Chant FX, Whisper Track Layering, Octave-Up Falsetto Layer, Octave-Down Chest Layer, Bus Auto-Tune Choir, Formant-Spread Unison, Barbershop / Close-Harmony Stacker, Gospel Choir Voicing FX, Gregorian Chant Generator, Ad-Lib Auto-Panner Stack, Vocal Alignment / Time-Locking, Pitch-Locked Doubling, Call-and-Response Echo Stack, Duet Generator, Soprano-Alto-Tenor-Bass (SATB) Splitter, Unison Detune Wall, Micro-Shifted Ghost Double, Pitched-Up Chipmunk Backing, Breath & Consonant Syncing |
| 10 | **Synthesis** — Vocal Synthesis, Resynthesis & AI FX | 25 | Analog Band-Pass Vocoder, Digital / High-Band Vocoder (32–64 Bands), Phase Vocoder, Talk Box (Hardware/Emulated), Polyphonic Vocal Synthesizer, Linear Predictive Coding (LPC) Synth, Biovox / Vocal Tract Resynthesis, Compuvox (Computer Speech FX), Spectral Vocal Resynthesis, Granular Vocal Synth, Wavetable Vocal Extraction, AI Neural Voice Conversion (RVC), AI Age Transformation, AI Accent / Timbre Morphing, Neural Stem / Acapella Isolation, Voice-to-MIDI Triggering, Voice-to-Instrument Timbre Transfer, Glottal Pulse Modeling, Noise-Carrier Vocoder, Cross-Synthesis (Audio-to-Audio), Formant-Synced Oscillator, Choir Pad Resynthesizer, Robotic Monotone Lock, Cybernetic / Glitch Speech Engine, Singing Synthesis (Vocaloid/SynthV) |
| 11 | **Glitch** — Time, Rhythm, Glitch & Stutter FX | 25 | Beat Repeat, Stutter Edit, Tape Stop / Turntable Brake, Tape Start / Spin-Up, Vinyl Scratch FX, Trance Gate / Rhythmic Gate, Volume Shaper / Sidechain Pumper, Reverse Vocal Clip, Reverse Reverb Pre-Swell, Time-Stretching (Slow-Mo), Time-Compression (Speed-Up), Paulstretch (Extreme Ambient Stretch), Vocal Chopping / Auto-Slicer, Buffer Override / Granular Freeze, Random Glitch Repeater, CD Skip Emulation, Slip-Mode Scratching, Half-Time / Gross Beat FX, Double-Time / Speed-Warp, Swing / Groove Quantizer, Syllable Re-Ordering, Micro-Loop Pitch Ramp, Reverse-Slice Interleaving, Drop-Out / Mute Stutter, Elastic Timing Alignment |
| 12 | **Spectral** — Spectral & Frequency-Domain FX | 25 | Spectral Freeze, Spectral Blur / Smear, Spectral Gate, Spectral Resonator, Spectral Morphing, Spectral Panning, Spectral Pitch Shifter, Spectral Delay, Spectral Filter / Drawable EQ, Spectral Contrast / Sharpening, Spectral Compression (Soothe-Style), Spectral Tilt, Spectral Inverter, Spectral Arpeggiator, Spectral Shimmer, Harmonic / Percussive Separation, Spectral Ducker (Frequency-Specific Sidechain), Spectral Exciter, Spectral Repair / Inpainting, Spectral Chorus, Spectral Scrambler, Spectral Quantizer, Spectral Envelope Follower, Spectral Widener, Spectral Formant Warper |
| 13 | **Restoration** — Audio Restoration & Cleanup FX | 25 | Broadband De-Esser, Split-Band De-Esser, De-Plosive, Mouth De-Click, Broadband De-Click, De-Crackle, De-Breath, De-Reverb, Broadband De-Noise, Adaptive Voice De-Noise, De-Hum, De-Buzz, De-Clip, De-Wind, De-Rustle, De-Bleed, De-Essing Dynamic EQ, DC Offset Removal, Phase Rotation / Alignment, Azimuth Correction, Wow & Flutter Removal, Dialogue Isolate, Ambience Match, Sibilance De-Harsher, Consonant Recovery |
| 14 | **Enhance** — Psychoacoustic & Harmonic Enhancement FX | 25 | Aural Exciter (Aphex-Style), Sub-Harmonic Synthesizer, Psychoacoustic Bass Enhancer (MaxxBass), Air / Sheen Enhancer, Presence / Clarity Enhancer, Harmonic Balance Maximizer, Loudness Contour (Fletcher-Munson), Transient Articulator, Warmth / Body Enhancer, 3D Psychoacoustic Depth Processor, Masking Unmasker, Vowel Resonance Enhancer, Micro-Dynamics Expander, Perceptual Loudness Leveler, Shepard Tone Illusion FX, Harmonic Saturation Tilt, Stereo Harmonic Exciter, Focus / Center-Weight Enhancer, Breathiness Enhancer, Velvet / De-Edger, Binaural Presence Boost, Dynamic Harmonic Injection, Fundamental Reinforcement, Overtone Suppressor, Acoustic Intimacy Simulator |
| 15 | **Physical** — Acoustic, Cabinet, Mic & Physical Modeling FX | 25 | Large-Diaphragm Tube Mic Model, Large-Diaphragm FET Mic Model, Vintage Ribbon Mic Model, Broadcast Dynamic Mic Model, Lo-Fi Bullet Harmonica Mic Model, Guitar Combo Amp Simulator, Bass Amp Cabinet Simulator, Bullhorn / Megaphone Physical Model, Walkie-Talkie / Two-Way Radio, Intercom / Drive-Thru Speaker, 1920s Gramophone / Wax Cylinder, Old Television Speaker, Car Stereo / Dashboard Speaker, PA Horn / Train Station Tannoy, Cell Phone / VoIP Codec, Acoustic Guitar Body Convolver, Piano Soundboard Sympathetic Resonance, Metal Tube / Pipe Resonator, Cardboard Box / Closet Enclosure, Glass Jar / Bucket Enclosure, Underwater / Hydrophone Model, Next-Room / Through-the-Wall FX, Subway Tunnel / Concrete Vault, Forest / Outdoor Open-Air Model, Acoustic Feedback Simulator |

## The 125 chain presets
- **Character, Genre & Signature Vocal FX** (25): T-Pain / Cher Hard-Tune Chain, Travis Scott / Trap Ad-Lib Wash, Bon Iver / Messina (Prismizer), Daft Punk / French House Vocoder, Imogen Heap / Acapella Harmony Engine, Billie Eilish / ASMR Intimate Chain, 80s Synth-Pop Gated Vocal, 90s Grunge Slap-Fuzz Vocal, 60s Motown / Soul Chamber Vocal, 70s Disco Crisp Air Vocal, Dub Reggae Spring-and-Tape Throw, Chopped & Screwed Vocal, Nightcore / Sped-Up Pop Vocal, Vaporwave / Slowed + Reverb, Hyperpop / Glitchcore Chain, Phonk / Memphis Lo-Fi Vocal, Metalcore / Screamo Fry Chain, Shoestring / Shoegaze Buried Vocal, Neo-Soul Warm Pocket Vocal, UK Drill / Grime Dark Vocal, EDM Big-Room Festival Vocal, Psytrance Alien Mantras, Lo-Fi Hip-Hop Radio Vocal, Classic Rock Stadium Anthem, Opera / Classical Natural Hall
- **Experimental, Sound Design & Sci-Fi FX** (25): Demon / Monster Growl, Alien / Insectoid Chitter, Ghost / Apparition Whisper, Cyborg / Android Comm, Spacesuit / Astronaut Helmet, Chipmunk / Helium Voice, Giant / Titan Voice, Poltergeist / Possessed Multi-Voice, Time-Warp / Portal Vocal, Hologram Glitch Voice, Radio Static Dropout, Whisper-to-Scream Morph, Metallic Bell / Gong Convolver, Bowed-Glass / Ethereal Morph, Electric Arc / Taser Modulation, Underwater Bubble Modulator, Frozen Ice-Crystal Vocal, Swarm / Hive-Mind Voice, Broken Animatronic Voice, Telepathic / Inside-the-Head Voice, Laser / Sci-Fi Zapper Sweep, Reverse-Granular Cloud, Sub-Zero Time-Freeze, Static-Electricity Whisper, Dimensional Rift Echo
- **Live Performance & Hardware Vocal FX** (25): Real-Time Live Pitch Correction, Auto-Feedback Suppressor, Foot-Switched Harmony Trigger, Guitar-Tracked Live Harmonizer, Live Vocal Looper / Overdub, Push-to-Talk FX Throw, Beatbox Sub-Bass Enhancer, Live Stage Doubler, Stage Mic Impedance Switcher, Live Talkback / Stage Comm Mute, In-Ear Monitor (IEM) Ambience Blend, Adaptive Live Tone Control, Live Megaphone Stomp, Real-Time Tap-Tempo Delay, Live DJ-Style Vocal Stutter, Crowd-Mic Ducking, Live Opto-Style Stage Limiter, Live Vocoder Mic-to-Synth Rig, Live Talk Box Rig, Wireless RF Compander Emulation, Live Stereo Chorus Pedal, Vocal Beat-Slicer Pad, Live Formant / Robot Button, Stage Proximity Compensator, Zero-Latency Hardware Monitoring FX
- **Routing, Bus & Hybrid Chain FX** (25): Parallel Heavy Saturation Bus, Parallel Octave-Up Air Bus, Parallel Sub-Octave Weight Bus, Sidechained Reverb Bus, Sidechained Delay Bus, Reverb-Into-Distortion Chain, Distortion-Into-Reverb Chain, Delay-Into-Reverb Chain, Reverb-Into-Compression Chain, Pre-Fader Ghost Reverb Send, Post-Fader Automated Throw Bus, Multiband Reverb Send, Mid-Only Vocal Compression, Side-Only Vocal Widening, Vocal Bus Glue Compression, Background Vocal (BGV) Auto-Panned Bus, De-Esser Before Reverb Send, Feedback Loop Send-to-Send, Inverted-Polarity Cancellation Trick, Dynamic EQ Instrumental Carving, Parallel OTT (Over-The-Top) Bus, Dual-Mono Independent Processing, Transient-Split Processing, L/R Asymmetric Delay Bus, Master Vocal Chain Saturation
- **Broadcast, Dialogue, Podcast & Foley Vocal FX** (25): Broadcast Multiband Limiter, LUFS Loudness Normalizer, Voiceover Auto-Ducker, Podcast Voice Leveler, ADR Room-Tone Matcher, Worldizing (Acoustic Re-Recording), Off-Axis Microphone Emulation, Phone-Line Call-In Processor, Newsroom / Studio Desk Presence, Audiobook ACX Compliance Chain, Crowd Walla / Background Chatter FX, PA / Airport Announcement Chain, In-Car Dialogue Spatializer, Helmet / Visor Muffling, Mask / Cloth Muffling, Megaphone / Protest Crowd Bleed, TV / Radio Playing in Background, Interrogation Room / Concrete Echo, Voiceover Chest-Boost (FM Radio Voice), Automatic Dialogue Levelling (AGC), Whisper-to-Room Distance Fade, Lip-Sync / Time-Align Processor, Binaural Podcast Spatializer, Speech Intelligibility Maximizer, Archival Newsreel / Vintage Documentary FX

## Routing in FL Studio

- **Sidechain** (Sidechain Ducking, Reverse Sidechain, Vocoder carrier "Sidechain", Cross-Synthesis, Spectral Ducker, De-Bleed, Masking Unmasker):
  1. On the *other* mixer track (kick, beat...), right-click the routing arrow at the bottom of **this** vocal track and choose **Sidechain to this track**.
  2. Open Vocal Filter > the gear icon (wrapper settings) > **Processing** tab. Under the input connections, set the plugin's **Sidechain** input to that track. Menu names can differ slightly between FL versions.
  3. With no sidechain connected, Sidechain Ducking pumps on every beat of FL's tempo instead.
- **MIDI in** (MIDI-Controlled Harmonizer, vocoders, Talk Box, Polyphonic Vocal Synth, Singing Synthesis): set the plugin's **MIDI input port** (gear icon > MIDI > Input port, any number). Then give a MIDI Out channel in the Channel Rack the same port number and play your notes there. With no MIDI, these effects follow the sung pitch, key and scale.
- **MIDI out** (Voice-to-MIDI, Spectral Envelope Follower CC): gear icon > MIDI > **Output port**, then set a MIDI Out or instrument channel to the same port.
- **Footswitches and buttons** (Foot-Switched Harmony, Push-to-Talk Throw, Robot Button): right-click any module's power button or knob > *Link to controller* to map it to a pedal or pad.

## Honest notes

- Everything is real-time DSP. The "AI" effects (Neural Voice Conversion, Age, Accent Morph, Stem Isolation, Singing Synthesis) are **DSP approximations** built from formant/pitch shifting, mid/side spectral masking and LPC. No neural network ships inside the plugin.
- **Dolby Atmos / Ambisonic** placement is rendered as **binaural stereo** (for headphones). A stereo plugin cannot output Atmos beds or objects.
- **Spectral and phase-vocoder effects** add about 40 ms of delay to their wet signal (FFT size 2048). The **linear-phase EQ** adds about 3 ms.
- **Live Vocal Looper** is a one-bar capture-and-repeat. **Talkback / Stage Comm Mute** needs FL's mixer routing for the actual muting. **Vocal Alignment**, **Lip-Sync** and **Breath & Consonant Syncing** work on a single track: they tighten or clean the double the plugin generates, not a second recorded take.
- The first 10 effects of your Pitch section (items 1–10) were not in the list you pasted, which started at "Octave Down Shift". Send them and they can be added to module 1.
- **CPU:** a single effect uses up to about 9% of one core (the heaviest is Harmonic/Percussive Separation). Most chains of 2–4 modules are light. Turning on many FFT effects at once is heavy.

## Building

The build runs on GitHub Actions (`.github/workflows/build.yml`): Windows and macOS, about 5 minutes. JUCE 8.0.4 is downloaded automatically.

Local build: `cmake -B build -DCMAKE_BUILD_TYPE=Release` then `cmake --build build --config Release --target VocalFilter_VST3`.
Tests: add `-DBUILD_HOST_TEST=ON` and run `EngineTest` (all 365 effect types, every preset, timing, determinism, pitch accuracy) and `VocalFilterHostTest` (the real plugin with a fake FL playhead; `--snapshot out.png` renders the window).

## Changing the effects

`Tools/` holds the inputs that generate `Source/FxCatalog.h`:

- `fxlist.txt`: your effect list.
- `specs.txt`: knob names, units, ranges and defaults for every effect type.
- `presets.txt`: the 125 chains.

After editing them, run (Python 3, from the `Tools` folder):
`python3 parse.py fxlist.txt && python3 gen_catalog.py ../Source/FxCatalog.h`.
`make_bg.py` regenerates `Assets/background.jpg` (2000 x 1280, 2x the window size). To use your own picture instead, replace that file with any JPG of the same size.

## Licensing

Built with JUCE 8, which is licensed under AGPLv3 or a commercial licence (with a free tier for small developers). Check juce.com before selling the plugin. VST is a trademark of Steinberg Media Technologies GmbH.

© 2026 Danvion Michael Grant — all rights reserved
<!-- © 2026 Danvion Michael Grant — all rights reserved -->
