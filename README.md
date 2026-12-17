# twins

Dual granular sample player for [monome norns](https://monome.org/docs/norns/). Two voices, a big effects chain, assignable LFOs, morphing, arp, MIDI and live input. Fully playable from the norns keys and encoders alone.

![twins](https://llllllll.co/uploads/default/original/3X/d/4/d4f2077ef24aeceebba416defd2e1cce5140f37a.png)

## install

```
;install https://github.com/danielrigler/twins
```

Restart norns. On first launch twins installs the SuperCollider libraries it needs: press `K3`, then `K3` again to restart.

Requires norns or norns shield, pi4 based recommended. If you hear crackles, turn off some effects or lower *Grain Limit* under `PARAMS > OTHER`.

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
- Presets: *Save Preset* / *Preset Browser* in `PARAMS`.
- Bounces and saved live buffers go to `dust/audio/tape/twins/`.
- Updates: `PARAMS > OTHER > Check for Updates`.

## credits

- twins by @dddstudio
- inspired by Twine by @cfd90
- dattorro reverb adapted from [fx_dverb](https://github.com/sonocircuit/fx_dverb) by @sonocircuit, bib reverb adapted from [bib](https://plinkysynth.com/docs/bib-manual) by Alex Evans and Ray Yokell, cybercity reverb adapted from [kCyberCity](https://github.com/airwindows/airwindows/tree/master/plugins/LinuxVST/src/kCyberCity) by Airwindows (MIT)
- tape libraries from [PortedPlugins](https://github.com/schollz/portedplugins) by @infinitedigits
