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
- `lib/plugin/`: the DSP, two UGens in C++ (`voice.h` for grains, filters and live input, `effects.h` for the effects). The key lists in `engine_twins.sc` are the source of `keys.h`, so run `./build.sh` after changing them or any C++ file. It needs the SuperCollider plugin headers and the `aarch64` and `armhf` cross compilers.

## credits

- twins by @dddstudio
- inspired by Twine by @cfd90
- dattorro reverb adapted from [fx_dverb](https://github.com/sonocircuit/fx_dverb) by @sonocircuit, bib reverb adapted from [bib](https://plinkysynth.com/docs/bib-manual) by Alex Evans and Ray Yokell, cybercity reverb adapted from [kCyberCity](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/kCyberCity) by Airwindows (MIT)
- chew, loss and degrade adapted from [AnalogTapeModel](https://github.com/jatinchowdhury18/AnalogTapeModel) by Jatin Chowdhury (GPL-3.0), via [PortedPlugins](https://github.com/schollz/portedplugins) by @infinitedigits
