# twins

Dual granular sample player for [monome norns](https://monome.org/docs/norns/). Two voices, a big effects chain, 16 assignable LFOs, morphing, arp, MIDI and live input. Fully playable from the norns keys and encoders alone.

![twins](https://llllllll.co/uploads/default/original/3X/d/4/d4f2077ef24aeceebba416defd2e1cce5140f37a.png)

- two granular voices from files, live buffers or direct input
- pitch layers, grain glide, slices, ratcheting, five grain envelopes
- LFOs on every main control, straight from the keys
- randomize, evolve, symmetry, linked mode, undo and redo
- morphing between two complete states, including the LFOs
- clock sync, beat repeat, arp, MIDI notes, bend and mod wheel
- more than 20 effects, including five reverbs
- bounce to a voice or in place, preset browser

**Contents:** [install](#install) · [quick start](#quick-start) · [controls](#controls) · [screen](#screen) · [main parameters](#main-parameters) · [samples and live input](#samples-and-live-input) · [granular](#granular) · [LFOs](#lfos) · [randomize and evolve](#randomize-and-evolve) · [morphing](#morphing) · [playing modes](#playing-modes) · [clock sync](#clock-sync) · [arp](#arp) · [MIDI](#midi) · [bounce](#bounce) · [effects](#effects) · [presets](#presets) · [other](#other) · [structure](#structure)

## install

```
;install https://github.com/danielrigler/twins
```

Enter this in maiden, then restart norns. On first launch twins installs its engine plugin, which is included, so no download is needed: press `K3`, then `K3` again to restart. The same screen appears after an update that changes the plugin.

To update, use `PARAMS > OTHER > Check for Updates`. `Auto Update Check` looks for updates at every start.

Requires norns or norns shield. If you hear crackles, turn off some effects or lower `Grain Limit` under `PARAMS > OTHER`. Spectral, prism, remap, the cybercity reverb and tape sim need the most.

## quick start

1. In `PARAMS`, pick a file for `S1` and `S2`, or use `Random Tapes`.
2. Move through the rows with `K2` / `K3` and change them with `E2` (voice 1) and `E3` (voice 2).
3. Press `K1+K2` or `K1+K3` to randomize a voice, `K1+K2+K3` to undo.
4. Hold `K2` or `K3` and turn `E2` to put an LFO on the selected parameter.
5. Hold `K2+K3` and turn `E1` / `E2` / `E3` for reverb, delay and shimmer.

## controls

*Hold* means one second.

| | |
| --- | --- |
| `E1` | Master volume, up to +6 dB, starts at -20 dB |
| `E2` / `E3` | Selected parameter, voice 1 / 2 |
| `K2` / `K3` | Move up / down through the parameters |
| `K1+E1` | Crossfade between the voices (Morph while morph mode is on) |
| `K1+E2` / `E3` | Volume, voice 1 / 2 |
| `K2` / `K3` `+E1/E2/E3` | LFO rate / depth / offset of the selected parameter, voice 1 / 2 |
| `K1+K2` / `K3` `+E1/E2/E3` | Volume LFO, voice 1 / 2 |
| `K2+K3+E1/E2/E3` | Reverb / Delay / Shimmer |
| `K1+K2` / `K1+K3` | Randomize voice 1 / 2 |
| `K2+K3` | Lock the selected parameter |
| `K1+K2+K3` | Undo |
| `K1` hold | Morph mode |
| `K2` hold | Linked mode |
| `K3` hold | Symmetry |
| `K2+K3` hold | Add random LFOs (filter row: switch LPF / HPF) |
| `K1+K2` hold | Clock sync |
| `K1+K3` hold | Arp |
| `K1+K2+K3` hold | Randomize arp |

## screen

- The five upper rows are jitter, size, density, pitch and spread. The bottom row is seek, and turns into speed, pan, EQ or filter when you select those.
- Seek shows the waveform, the playhead and every grain as it plays.
- The bars at the left and right edges are volume and level of each voice, the marks at the top are the pan positions, with the grains around them.
- Small icons at the top show active effects and modes, brighter means more.
- A bar under a value means an LFO is moving it, a padlock means it is locked.

## main parameters

| | |
| --- | --- |
| Jitter | How far from the playhead grains may start |
| Size | Grain length |
| Density | Grains per second, or a note value with clock sync |
| Pitch | In semitones, snapped to the scale in `PARAMS > PITCH` |
| Spread | How wide grains are placed in stereo |
| Seek | Position of the playhead |
| Speed | How fast the playhead moves, also backwards. At 0 it stands still |
| Pan | Position of the voice |
| EQ | Tilt from the encoders, `Bass`, `Mid` and `Treble` in the menu |
| LPF / HPF | Filters per voice, `Q` in the menu |

`PARAMS > PITCH` sets the scale (`Pitch Quantize`) and a glide between pitches (`Pitch Lag`). `PARAMS > LIMITS` sets the range that randomize and LFOs use for each parameter.

## samples and live input

wav, aif and flac, mono or stereo, up to about 5:49 at 48 kHz. `Random Tapes` loads random files from anywhere in `dust/audio`, `Random Tape 1` / `2` under `OTHER` only one voice.

`PARAMS > LIVE!`

| | |
| --- | --- |
| `Live Buffer 1` / `2` | Records the input into a loop that the voice plays as grains |
| `Overdub` | 100 % replaces the loop on each pass, lower keeps more of the old sound |
| `Buffer Length` | 0.05 to 10 s |
| `Buffer1 to Tape` / `Buffer2 to Tape` | Saves the loop as a file |
| `Direct 1` / `2` | Sends the input straight into EQ, filter and effects, without grains |
| `Input Mode` | Stereo or mono |
| `Dry Mode` | Plays both voices as plain samples at normal speed, effects stay on |

The norns input monitor is off while twins is running.

## granular

`PARAMS > GRANULAR`, separate for each voice.

| | |
| --- | --- |
| `Mix` | Blends grains with the plain sample |
| `Subharmonics` / `Overtones` | Add grains one to three octaves below, one or two above |
| `Smooth Sub` | Longer grains for the subharmonics, for a steadier bass |
| `Pitch Variation` | Chance that a grain jumps in pitch, up (positive) or down (negative) |
| `Pitch Quantize` | The notes these jumps can land on |
| `Grain Glide` | Bends the pitch of every grain while it plays |
| `Slices` | Grains only start at 2 to 64 evenly spaced points, so jitter jumps between slices |
| `Size Variation` / `Amp Variation` | Random length and level |
| `Reverse` | Chance that a grain plays backwards |
| `Density Mod` | Lets the density wander upwards |
| `Ratcheting` | Chance of a second grain halfway to the next one |
| `Grain Envelope` | Sine, Tukey, Perc., ADSR or Random |
| `Trigger Probability` | Chance that a grain plays at all |
| `Pitch Mode` | `independent`, or `match speed` so pitch follows speed like tape |

## LFOs

There are 16 LFOs. Hold `K2` (voice 1) or `K3` (voice 2) and turn `E2` to create one on the selected parameter, turn it back to zero to remove it. Holding `K2+K3` puts random LFOs on the selected row for both voices.

`PARAMS > LFO` shows all of them with target, shape (sine, random, square, walk), depth, offset and frequency, and has:

- `Freq Scale` / `Depth Scale`: change all at once (depth leaves pan and volume alone)
- `Sine LFOs`: makes all of them sines
- `Pause`: holds everything where it is
- `Manual Edit`: what happens when you turn a control that has an LFO. Either the LFO stops, or you move its center
- `Assign to Selection`, `RaNd0m1ze!`, `Clear All`

## randomize and evolve

`K1+K2` / `K1+K3` gives one voice new values, new LFOs and new granular settings. It also changes the EQ of that voice and the character of some effects. You choose what takes part:

`PARAMS > RANDOMIZE`

| | |
| --- | --- |
| `RaNd0m1ze! 1` / `2` | Same as `K1+K2` / `K1+K3` |
| `UNDO` / `REDO` | Up to 8 steps |
| `Roll Amount` | How far each roll moves from the current state |
| `Roll Time` | How long the change takes: under a second, about 10 s or about 27 s |
| `tune` | Pitch, scale (`Pitch Quantize`) and pitch variation |
| `motion` | Speed and seek |
| `texture` | Jitter, size, density, spread |
| `granular` | The settings under `GRANULAR` |
| `LFOs` | New LFOs |
| `EQ` | Bass, mid and treble |
| `filter` | LPF, HPF and Q of the voice, half of the time wide open |
| `effects` | The character of wobble, delay, shimmer, halo and reverb, not their mix |
| `more effects` | The same for all other effects and the rest of the tape settings |
| `effect mix` | Which effects are on and how much, at most four at once |

All parts roll by default. Set a part to `hold` to keep it, or lock a single effect. 
Everything in this menu and all locks are remembered: they stay the way you set them after a restart, and neither presets nor undo change them. The ranges under `LIMITS` are remembered too, but a preset brings its own, because its LFOs depend on them.

- **One effect:** every effect group ends with `RaNd0m1ze!` and `Lock Parameters`. `RaNd0m1ze!` gives that effect new settings and leaves its `Mix` alone. Tape, stereo, chorus, octaver, multiband and maximizer have no single `Mix`, so they get new amounts too. The line says `(locked)` while the effect is locked, then the trigger does nothing. `Roll Amount` and `Roll Time` apply here too.
- **Locks:** `K2+K3` locks the selected parameter. `PARAMS > LOCKING` has them per voice. `Lock Parameters` keeps randomize and `Evolve!` away from an effect, and its icon blinks while it is locked. The one under `FILTER` switches the `LPF` and `HPF` locks of both voices. Nothing is locked by default.
- **ACTIONS:** `More+` and `Less-` raise or lower speed, jitter, size and density together.
- **Undo** covers randomizing, LFO changes from the menu or `K2+K3`, arp patterns, `More+`, `Less-` and `Clear All`.
- **EVOLVE:** `Evolve!` lets settings drift slowly around where they are. `Evolution Range` is how far, `Evolution Rate` how fast, and each group can be left out. Only effects that are on and not locked take part.

## morphing

Morph blends between two states, A and B, including the LFOs and effects.

1. Hold `K1` to turn morph mode on. You are at A.
2. Turn `K1+E1` all the way to B and change things, or randomize.
3. Turn `K1+E1` to move between them.

At either end you edit that end. `PARAMS > MORPHING` also has `Morph Target A`, `Morph Target B` (store the current sound there) and `Delete Morph Data`.

## playing modes

- **Linked mode** (`K2` hold): size, density and pitch move together, so the texture stays equally dense. Higher pitch means shorter and faster grains.
- **Symmetry** (`K3` hold): what you do to one voice happens to the other too. Pan is mirrored. `PARAMS > SYMMETRY` can also copy parameters or samples from one voice to the other.

## clock sync

Hold `K1+K2`, or use `PARAMS > MIDI/SYNC`. Density then moves in note values, LFOs follow `LFO Division 1` / `2` as sines, `Delay Division` and `Halo Division` set those times, and speed follows the tempo.

`Beat Repeat` sends both playheads back to their seek position every `Repeat Division`, with or without clock sync. `Transport` lets MIDI or clock start and stop control the voices.

## arp

Hold `K1+K3` to start it, hold all three keys for a new pattern. Each step has a pitch in the current scale, a level (or a rest) and a chance to double.

`Steps` (1 to 8), `Order` (up, down, up/down, random), `Octaves`, and `Overlap` for longer notes. `Twin` sets what voice 2 plays: the same, half a pattern later, or a mirrored melody. The speed comes from each voice's density, and `Ratcheting` makes steps double more often.

## MIDI

`PARAMS > MIDI/SYNC`

| | |
| --- | --- |
| `Drone Mode` | ON: voices always sound and notes change their pitch. OFF: notes open and close them with `Attack` and `Release` |
| `MIDI control` | `both` play the same note, `paraphonic` shares notes between the voices, `voice 1` / `voice 2` plays only that one, always with attack and release |
| `Velocity` | Notes set the level |
| `Mod Wheel to` | Morph, reverb or delay |
| `Bend Range` | Up to 24 semitones |
| `MIDI Device` / `MIDI Channel` | Which input to listen to |

Middle C (60) plays the pitch you have set. All parameters can also be mapped to MIDI controllers in the norns menu.

## bounce

`Bounce!` in `PARAMS > BOUNCE` records the voices or the whole mix and loads the result back as a sample. Files go to `dust/audio/tape/twins/`.

| | |
| --- | --- |
| `Bounce to` | `voice 1` records everything into one sample and empties voice 2, `in place` records each voice separately |
| `Source` | `dry` voices without effects, or the `final mix`. In place is always dry |
| `Volume` | Dry bounces before or after the volume controls |
| `Length` / `Crossfade` | Loop length, and how long the end fades into the start |
| `Reset After` | Sets voices back to plain playback. After a final mix, or with `both`, it also turns off all effects except reverb |
| `Delete Unused Files` | Deletes bounces that no voice and no preset uses |

## effects

Active effects move to the top of `PARAMS`, followed by `Clear All`. All effects are off at `Mix` 0 and then use no CPU.

**Order:** voices (with EQ and filters) > bitcrush > resonate > wavefold > ringmod > shaper drive > drive > fuzz > glitch > wavesets > tape > octaver > spectral > remap > shimmer > prism > chorus > multiband > haas > spiral > halo > delay > reverb > maximizer > rotation > width > mono bass > sub bass > limiter.

`FILTER > Position` and `EQ > Tilt Position` can move the filters and the tilt EQ after multiband. That is still before spiral, halo, delay and reverb, so tails ring out when you close the filter. Each voice keeps its own settings either way.

`TAPE > Position` can move the tape effects after the reverb, so they color the whole sound, tails included, like a mix recorded to tape. `Shaper Drive` stays with the distortions. The `system` reverb is part of norns, so it always comes last.

### space

- **R3VERB:** five types. `Decay` is the length of the tail, `Damping`, `Pre Delay`, `Mod Depth` and `Mod Rate` shape it where the type has them. `Delay > Reverb` sets how much of the delay, halo and spiral goes into the reverb, `Freeze` holds the tail forever.
  - `system`: the norns reverb, with `Pre-delay`, `LPF`, `Low Time`, `Mid Time` and `Damping`
  - `dattorro`: classic plate
  - `bib`: lush, with a built-in `Shimmer` that blooms an octave up (positive) or down (negative)
  - `cybercity`: big halls whose tail grows with louder input. `Position` goes from close and bright to the far seats with a big, late wash
  - `galactic`: huge and wide, for pads and drones. `Size` goes from a small room to a vast space, `Damping` darkens it, `Mod Depth` and `Mod Rate` set the slow stereo detune
- **DELAY:** up to 5 s, set by hand, with `TAP!` or by clock sync. `L/R Ratio` gives each side its own time, `Mod Depth` / `Mod Freq` add wobble, `Ping-Pong` moves the repeats across the stereo field, `Ducking` keeps them out of the way while something plays. `Feedback` above 100 % builds up.
- **HALO:** two warm, saturated echoes, at the set time and at three quarters of it. `Depth` and `Rate` move them, `Saturation`, `Tone` and `Low Cut` set the color.
- **SPIRAL:** an echo in time with the clock, where every repeat moves one step further up or down (`Rise`). At the edge of its range it folds back and keeps going, like an endless staircase. `Division` sets the time, `Span` how far it travels first, `Feedback` how many steps you hear, `Glide` bends the pitch along the way, `Tone` sets the brightness and `Spin` moves the repeats around you.

### pitch and highs

- **SHIMMER:** pitch-shifted echoes, two octaves down to two up (`Pitch Shift`). `HPF` sets what gets shifted, `LPF` how bright it is, `Variance` detunes at random, `Delay` and `Feedback` stretch it. `Mix Mod` lets the amount wander.
- **PRISM:** clean, in-tune highs one octave, an octave and a fifth, and two octaves above the sound. `Tone` sets how high it starts, `Color` goes from round to glassy, `Crisp` adds bite to attacks, `Motion` lets the layers drift, `Ring` is the tail. Bright sounds get less of it.
- **OCTAVER:** `Up` and `Down` add an exact octave, also to chords. `Detune` widens it.

### distortion

- **DRIVE:** two-stage tube-style overdrive that keeps chords and bass clear. `Drive` is the amount, `Style` goes from warm tube to hard crunch, `Tone` sets the top end. `Mix Mod` lets the amount wander.
- **FUZZ:** thick and sustained. `Gain` sets the sustain, `Bias` starves the circuit, so it gets nasal, then sputters and gates. `Sub Octave` and `Octave Up` add octaves, `Tone` goes from dark over scooped to bright.
- **BITCRUSH:** lowers sample `Rate` and `Bits`. `Mix Mod` lets the amount wander.
- **WAVEFOLD:** folds the wave back on itself. `Drive` adds folds, `Symmetry` makes them lopsided.
- **RINGMOD:** metallic to tremolo depending on `Freq`, `Sweep` keeps it moving.
- **SUB BASS:** adds a deep, clean sub to almost any sound. It listens for the lowest clear note, plays it one or more octaves lower as a pure tone and follows the loudness of your sound. Bass that is already there is reinforced, not cancelled. `Note` can also hold one fixed note, which suits drums and noise. `Range` is the octave the sub plays in, `Punch` drops the pitch on every attack like a kick drum, `Growl` adds overtones so you also hear it on small speakers, `Length` is how long it rings, `Glide` how smoothly it moves between notes. It listens before delay and reverb, so the bass stays tight.
- **MULTIBAND:** `Comp` is a three-band compressor that brings up quiet detail.
- **MAXIMIZER:** clarity and punch in the style of the BBE Sonic Maximizer. It delays the lows by about 2 ms and the mids by 0.5 ms, so attacks come through first. `Process` lifts the highs by up to 12 dB, a bit less when the sound is already bright, `Lo Contour` lifts the bass by up to 10 dB. It adds level, so turn down if it gets too loud.

### tape

- `Tape Sim`: Airwindows ToTape9. `Tape Input` is how hard you hit the tape, `Tape Output` the level after it, `Tape Tilt` and `Tape Shape` the tone, `Tape Flutter` and `Tape Flutter Speed` the movement, `Head Bump` and `Head Freq` the bass boost. `Tape Bias` above 57 % soaks up highs, below 50 % it gets grainy.
- `Saturation` and `Shaper Drive`: two simple, soft ways to add warmth.
- `Wobble`: wow and flutter. `Wow Depth`, `Wow Speed`, `Flutter Depth`, `Flutter Speed` and `Flutter Var` appear once it is on.
- `More Tape`: a worn cassette with hiss, dull highs and an unsteady motor.
- `Chew`: crumpled tape. `Chew Freq.` is how often it catches, `Chew Var.` how irregular that is. Both appear once it is on.
- `Loss / Degrade`: the dull, uneven sound of old, badly stored tape.
- `Position`: before the reverb, or after it to color the tails too.

### texture

- **WAVESETS:** cuts the sound where the wave crosses zero, then repeats and rearranges the pieces. `Size` goes from buzzing single waves to longer fragments, `Repeat` is the most repeats, `Shuffle`, `Flip`, `Pitch` and `Skip` are the chances for an earlier piece, a reversed one, a jump in pitch or silence. `Melt` blends the pieces, `Grit` roughens them. Attacks always come through.
- **SPECTRAL:** works on single partials. `Blur` turns them into long tails, `Thin` keeps only the strongest, `Scatter` delays each part of the spectrum differently, `Freeze` holds the sound. Adds about 0.1 s of latency.
- **REMAP:** moves the partials of the sound to new pitches. `Stretch` sets how: 100 % is normal, above that a string turns into a bell and then a gong, below that the partials squeeze together until everything is one note at 0 %, and -100 % is a mirror where high becomes low. `Center` is the note everything mirrors or stretches around. Attacks come through first, then slide to their new pitch. Best on pads, strings, piano and voices; low, dense chords can get muddy. Adds about 0.1 s of latency.
  - A mirror turns major into minor. To stay in key, set `Center` to the second note of a major key (D for C major), or halfway between the two thirds (`D#3/E3` for C major) to get C minor.
- **GLITCH:** catches short pieces and stutters them. `Glitch` is how often, `Min Length`, `Max Length` and `Max Stutters` set the pieces, `Reverse Prob`, `Pitch Prob`, `Gate` and `Decay` shape them.
- **RESONATE:** five tuned resonators. `Type` makes them pure `sines`, or `strings` with full overtones that ring along with the sound. `Root` and `Voicing` set the chord (`scale` follows `Pitch Quantize`), `Decay` how long it rings, `LPF` how bright it is.

### tone and stereo

- **FILTER:** `LPF`, `HPF` and `Q` per voice.
- **EQ:** `Bass`, `Mid`, `Treble` and `Tilt` per voice.
- **CHORUS:** `Dimension` is wide and subtle, `Stereo Chorus` classic, `Vibe` a slow, drifting detune. `Vibe Drift` sets its speed and appears once `Vibe` is on.
- **STEREO:** `Stereo Width`, `Haas Effect` (right side slightly late), `Binaural Pan` (natural panning for headphones), `Rotation` (turns the stereo field), `Mono Bass` (everything below 200 Hz in the middle, also with `Haas Effect` and `Rotation` on).

## presets

`Save Preset` in `PARAMS` stores everything under a random name: samples, settings, LFOs, morph targets, arp and tempo. The `RANDOMIZE` menu and the locks are not part of it. Recordings from a live buffer are only included if you saved and loaded them as a file.

`Preset Browser`

| | |
| --- | --- |
| `E2` | Choose |
| `E3` | What `K3` does: load, edit (rename) or save (overwrite) |
| `K3` / `K2` / `K1` | Do it / delete / exit |
| `E1` right, then `E2` | Move the preset in the list, `E1` left to finish |

When renaming, `E2` sets the number and `E3` picks a new random name. `K2` switches to typing: `E2` moves the cursor, `E3` changes the letter, `E1` deletes.

Presets are in `dust/data/twins/`.

## other

`PARAMS > OTHER`

| | |
| --- | --- |
| `Dry Mode` | Bypasses everything (grains, LFOs, effects, arp, sync) and brings it back when you turn it off |
| `Unload All Audio` | Empties both voices and the live buffers |
| `Normalize Load` | Evens out the level of loaded files |
| `Output Limiter` | Catches peaks at the very end, so loud sounds don't clip. ON by default, your choice is remembered and presets don't change it. Adds 4 ms of delay |
| `Grain Limit` | Fewer grains at once saves CPU |

Below these are volume, pan, speed, density, pitch, jitter, size, spread and seek for both voices, handy for MIDI mapping.

## structure

- `twins.lua`: startup, engine messages, volume
- `lib/params.lua`: all parameters
- `lib/control.lua`: keys, encoders, randomize
- `lib/ui.lua`: screen, redraws only what changed at 60 Hz
- `lib/lfo.lua`, `morph.lua`, `arp.lua`, `clocksync.lua`, `midi.lua`, `rand.lua`: modulation, MIDI, randomize and evolve
- `lib/fx.lua`, `dry.lua`: effect icons, menu order, dry modes
- `lib/tape.lua`, `presets.lua`, `undo.lua`: files, bounce, presets, undo
- `lib/installer.lua`: plugin install and updates
- `lib/engine_twins.sc`: loads samples and passes values to the plugin
- `lib/plugin/`: the DSP, two UGens in C++ (`voice.h` for grains, filters and live input, `effects.h` for the effects, `transform.h` for Wavesets and Spectral, `bass.h` for Sub Bass, `remap.h` for Remap, `tuned.h` for the octaver and strings, `dirt.h` for Drive and Fuzz, `spiral.h` for Spiral). The key lists in `engine_twins.sc` are the source of `keys.h`, so run `./build.sh` after changing them or any C++ file. It needs the SuperCollider plugin headers and the `aarch64` and `armhf` cross compilers.

## credits

- twins by @dddstudio
- inspired by Twine by @cfd90
- dattorro reverb adapted from [fx_dverb](https://github.com/sonocircuit/fx_dverb) by @sonocircuit, bib reverb adapted from [bib](https://plinkysynth.com/docs/bib-manual) by Alex Evans and Ray Yokell, cybercity and galactic reverbs adapted from [kCyberCity](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/kCyberCity) and [Galactic](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/Galactic) by Airwindows (MIT), tape sim adapted from [ToTape9](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/ToTape9) by Airwindows (MIT)
- chew, loss and degrade adapted from [AnalogTapeModel](https://github.com/jatinchowdhury18/AnalogTapeModel) by Jatin Chowdhury (GPL-3.0), via [PortedPlugins](https://github.com/schollz/portedplugins) by @infinitedigits
