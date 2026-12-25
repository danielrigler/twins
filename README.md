# twins

Dual granular sample player for [monome norns](https://monome.org/docs/norns/). Two voices, a big effects chain, assignable LFOs, morphing, arp, MIDI and live input. Fully playable from the norns keys and encoders alone.

![twins](https://llllllll.co/uploads/default/original/3X/d/4/d4f2077ef24aeceebba416defd2e1cce5140f37a.png)

## install

```
;install https://github.com/danielrigler/twins
```

Restart norns. On first launch twins installs its engine plugin, which is included, so no download is needed: press `K3`, then `K3` again to restart.

Requires norns or norns shield. If you hear crackles, turn off some effects or lower *Grain Limit* under `PARAMS > OTHER`.

## controls

| | |
| --- | --- |
| `E1` | Master Volume |
| `E2` / `E3` | Selected parameter, voice 1 / 2 |
| `K2` / `K3` | Navigate |
| `K1+E1` | Crossfade (Morph when morph mode is on) |
| `K1+E2` / `E3` | Volume, voice 1 / 2 |
| `K2` / `K3` `+E1/E2/E3` | LFO rate / depth / offset of selected parameter, voice 1 / 2 |
| `K1+K2` / `K3` `+E1/E2/E3` | Volume LFO, voice 1 / 2 |
| `K2+K3+E1/E2/E3` | Reverb / Delay / Shimmer |
| `K1+K2` / `K1+K3` | Randomize voice 1 / 2 |
| `K2+K3` | Lock selected parameter |
| `K1+K2+K3` | Undo |
| `K1` hold | Morph mode |
| `K2` hold | Linked mode |
| `K3` hold | Symmetry |
| `K2+K3` hold | Add random LFO (filter row: switch LPF / HPF) |
| `K1+K2` hold | Clock sync |
| `K1+K3` hold | Arp |
| `K1+K2+K3` hold | Randomize arp |

## notes

- Load samples at the top of `PARAMS`, live input under `LIVE!`, MIDI under `MIDI/SYNC`.
- *Dry Mode* turns off granular processing, so twins works as a plain sample player with effects.
- The LPF, HPF and tilt EQ can each sit before or after the sound-shaping effects (bitcrush to multiband, including shimmer): see `FILTER > Position` and `EQ > Tilt Position` (both default to before). After still means before spiral, halo, delay and reverb, so tails ring out when you close the filter. Each voice keeps its own settings either way. Bass, mid and treble always come before the effects.
- `Prism` adds clean, in-tune highs one octave, an octave and a fifth, and two octaves above the sound. `Tone` sets how high it starts, `Color` goes from round (octave) to glassy (two octaves), `Crisp` adds bite to the attacks, `Motion` lets the layers drift in level and stereo, and `Ring` is the tail (at the minimum there is none, which also saves CPU). Already bright sounds get less of it, so they don't turn harsh.
- `Drive` is a two-stage tube-style overdrive. Lows and highs are driven separately, so chords and bass stay clear. `Drive` goes from light warmth to full saturation at about the same loudness, `Style` from a warm tube (0) to a hard crunch (100), and `Tone` sets the top end.
- `Fuzz` is thick and sustained. `Gain` sets the sustain, `Bias` starves the circuit: higher values get nasal, then sputter and gate as notes fade. `Sub Octave` adds the octave below, `Octave Up` the octave above, and `Tone` goes from dark over scooped to bright.
- `Wavesets` cuts the sound into tiny pieces where the wave crosses zero, then repeats and rearranges them. New sound always plays first, without delay, and attacks always break through. `Size` goes from single waves (buzzing, robotic) to longer fragments, `Repeat` is the most times a piece can repeat, `Shuffle`, `Flip`, `Pitch` and `Skip` are the chances that the repeats come from an earlier piece, run backwards, jump in pitch or fall silent. `Melt` blends the pieces into each other, `Grit` goes from smooth loop points to rough ones.
- `Spectral` splits the sound into partials. `Blur` turns them into long tails, `Thin` keeps only the strongest until a ghostly melody is left, `Scatter` delays each part of the spectrum by a different time, and `Freeze` holds the sound. It has a latency of about 0.1 s.
- `Spiral` is a tempo-synced echo where every repeat moves one step further up or down (`Rise`). When it reaches the edge of its range it folds back and keeps going, like an endless staircase. `Span` sets how far it travels before folding, `Feedback` how many steps you hear (near 100 % it goes on for a long time), `Glide` bends the pitch further along the way for four divisions after each attack, `Tone` sets how bright the repeats stay, and `Spin` moves them around the stereo field.
- The *galactic* reverb is a huge, wide space for pads and drones. `Size` goes from a small room to a vast space, `Damping` darkens the sound right away without shortening the tail, and `Mod Depth` / `Mod Rate` set the slow stereo detune that makes it wide. While frozen it keeps its size.
- `Tape Sim` is Airwindows ToTape9. Turning it on shows its controls: `Tape Input` is how hard you hit the tape, `Tape Output` the level after it, `Tilt` and `Shape` set the tone, `Bias` above 57 % soaks up highs (near 100 % it swallows the sound) and below 50 % gets grainy, and `Head Bump` / `Head Freq` set the bass boost. The defaults are close to the fixed settings of earlier versions, 1 dB hotter. The wow and flutter settings of `Wobble` show up once `Wobble` is above 0.
- cybercity's `Position` moves you through the space: 100 % is the far seats with a big, late wash, lower values bring early echoes closer, brighter and stronger and push the tail back.
- The bib reverb's `Shimmer` works both ways: positive values bloom an octave up, negative values an octave down, and 0 is off.
- *Grain Glide* bends the pitch of every grain while it plays. *Slices* locks grain start points to an even grid of 2 to 64 slices, so *Jitter* jumps between slices. Both are under `GRANULAR`.
- Presets: *Save Preset* / *Preset Browser* in `PARAMS`.
- Bounces and saved live buffers go to `dust/audio/tape/twins/`.
- Updates: `PARAMS > OTHER > Check for Updates`.

## structure

- `twins.lua`: startup, engine messages, volume
- `lib/params.lua`: all parameters
- `lib/control.lua`: keys, encoders, randomize
- `lib/ui.lua`: screen, redraws only what changed at 60 Hz
- `lib/lfo.lua`, `morph.lua`, `arp.lua`, `clocksync.lua`, `midi.lua`, `rand.lua`: modulation
- `lib/fx.lua`: effect icons and menu order
- `lib/engine_twins.sc`: loads samples and passes values to the plugin
- `lib/plugin/`: the DSP, two UGens in C++ (`voice.h` for grains, filters and live input, `effects.h` for the effects, `transform.h` for Wavesets and Spectral, `dirt.h` for Drive and Fuzz, `spiral.h` for Spiral). The key lists in `engine_twins.sc` are the source of `keys.h`, so run `./build.sh` after changing them or any C++ file. It needs the SuperCollider plugin headers and the `aarch64` and `armhf` cross compilers.

## credits

- twins by @dddstudio
- inspired by Twine by @cfd90
- dattorro reverb adapted from [fx_dverb](https://github.com/sonocircuit/fx_dverb) by @sonocircuit, bib reverb adapted from [bib](https://plinkysynth.com/docs/bib-manual) by Alex Evans and Ray Yokell, cybercity and galactic reverbs adapted from [kCyberCity](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/kCyberCity) and [Galactic](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/Galactic) by Airwindows (MIT), tape sim adapted from [ToTape9](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/ToTape9) by Airwindows (MIT)
- chew, loss and degrade adapted from [AnalogTapeModel](https://github.com/jatinchowdhury18/AnalogTapeModel) by Jatin Chowdhury (GPL-3.0), via [PortedPlugins](https://github.com/schollz/portedplugins) by @infinitedigits
