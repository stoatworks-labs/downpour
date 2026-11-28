# Downpour

> **AI-assisted project.** This codebase was created with [Claude](https://claude.com/claude-code)
> (Anthropic), directed and reviewed by a human author. The rain's checked
> numerically by an offline harness that drives the real plugin class in a headless
> GL context. It compares ~40,000 rendered cells against an independent C++
> implementation of the same maths, and separately renders a book, reads the
> characters back out of the pixels and puts the text back together (see
> [Status](#status)). It's been loaded into Resolume **only once**, to reproduce a bug
> ([#3](https://github.com/stoatworks-labs/downpour/issues/3)), and its OpenFX build has
> run only on Resolve's Fusion page, on a Mac; otherwise it's only been compiled,
> rendered and measured offline. Check it in your own rig before you trust it in a show.

Falling columns of characters (digital rain, and yes, it does the green katakana) for
[Resolume](https://resolume.com) Arena and Avenue, as a pair of FFGL plugins.

**Video:** [What it does, in 45 seconds](https://www.youtube.com/watch?v=Sdvmpz_GiTo)

The [project page](https://stoatworks-labs.com/software/downpour/) has the downloads, the [user guide](https://stoatworks-labs.com/software/downpour/guide/) and the video.

![Katakana rain on black](docs/hero.png)

<sub>The default: mirrored half-width katakana, green on black, sixty columns.
Rendered by `dptest`, the offline harness.</sub>

## Try it in your browser

**<https://downpour-demo.stoatworks-labs.com>**

It isn't the plugin. It's the GLSL from `source/Shaders.cpp`, copied across unedited and
run in WebGL2 over clips generated in the page, with the parameters this plugin's
constructor declares and the conversions its own code applies. There's nothing to
install, and nothing you load leaves your machine.

Both bundles are there, the source and the effect, compiled from one shader the same two
ways this repo builds them. The drawn face and the four public domain passages come
straight out of `source/GlyphData.cpp` and `texts/`.

It's a port, so it isn't evidence about the plugin: a browser isn't Resolume,
GLSL ES 3.00 isn't desktop GL 4.1 core, and nothing on that page measures
anything. The page says so itself, in a disclosure at the foot. The numbers worth
trusting are in [Status](#status) and come from the offline harness in this repo.

<!-- downloads:start -->

## Download

**[v1.0.12](https://github.com/stoatworks-labs/downpour/releases/tag/v1.0.12)** — prebuilt for macOS, Windows and Linux. Pick your platform:

<details>
<summary><b>macOS</b> — Universal (Apple Silicon + Intel)</summary>

| Build | Download | Size |
| --- | --- | --- |
| Universal (Apple Silicon + Intel) · .dmg disk image | [`downpour-1.0.12-macos-universal.dmg`](https://github.com/stoatworks-labs/downpour/releases/download/v1.0.12/downpour-1.0.12-macos-universal.dmg) | 808 KB |
| Universal (Apple Silicon + Intel) · .zip archive | [`downpour-macos-universal.zip`](https://github.com/stoatworks-labs/downpour/releases/latest/download/downpour-macos-universal.zip) | 721 KB |
| Universal (Apple Silicon + Intel) · .zip archive (OpenFX — Resolve, Vegas, Nuke) | [`downpour-ofx-macos-universal.zip`](https://github.com/stoatworks-labs/downpour/releases/latest/download/downpour-ofx-macos-universal.zip) | 386 KB |

</details>

<details>
<summary><b>Windows</b> — x64</summary>

| Build | Download | Size |
| --- | --- | --- |
| x64 · .exe installer | [`downpour-1.0.12-windows-x86_64-setup.exe`](https://github.com/stoatworks-labs/downpour/releases/download/v1.0.12/downpour-1.0.12-windows-x86_64-setup.exe) | 336 KB |
| x64 · .zip archive | [`downpour-windows-x86_64.zip`](https://github.com/stoatworks-labs/downpour/releases/latest/download/downpour-windows-x86_64.zip) | 423 KB |
| x64 · .zip archive (OpenFX — Resolve, Vegas, Nuke) | [`downpour-ofx-windows-x86_64.zip`](https://github.com/stoatworks-labs/downpour/releases/latest/download/downpour-ofx-windows-x86_64.zip) | 134 KB |

</details>

<details>
<summary><b>Linux</b> — x64</summary>

| Build | Download | Size |
| --- | --- | --- |
| x64 · .zip archive (OpenFX — Resolve, Vegas, Nuke) | [`downpour-ofx-linux-x86_64.zip`](https://github.com/stoatworks-labs/downpour/releases/latest/download/downpour-ofx-linux-x86_64.zip) | 838 KB |

</details>

All builds, checksums and release notes: [github.com/stoatworks-labs/downpour/releases](https://github.com/stoatworks-labs/downpour/releases).

macOS builds are signed and notarised and open normally. The Windows builds are unsigned, so SmartScreen warns once.

<!-- downloads:end -->

## OpenFX — Resolve, Vegas, Nuke, Natron

The same effect also builds as an OpenFX plugin, for DaVinci Resolve (Edit and
Color pages, and Fusion), Vegas Pro, Nuke and Natron, though it's only been run in
Resolve, as a Fusion tool on macOS; the other pages and hosts are untested (see
[Status](#status)). It's the identical
rain: the OpenFX build calls the same Rain.cpp the shader is measured against, and one
bundle has both plugins in it, the generator and Downpour Over.

**Resolve's Fusion page reports the frame rate on the effect but not on its clips.**
The first OpenFX builds read a clip's rate, which Fusion leaves out, and failed
every render there. Now Downpour asks the output clip, the source clip and then the
effect, so in Fusion the rain falls and mutates at the timeline's own rate (checked
at 24 and 25 fps). It only assumes 24 fps, Resolve's default timeline rate, where a
host reports no rate at all.

Grab the `downpour-ofx-*` zip for your platform from the release and copy
`Downpour.ofx.bundle` (both plugins are in the one bundle) into the standard OpenFX folder, then restart the host:

```
macOS    /Library/OFX/Plugins/
Windows  C:\Program Files\Common Files\OFX\Plugins\
```


Both plugins are in every download. Drop them into
`~/Documents/Resolume Arena/Extra Effects` (or the Avenue equivalent) and restart
Resolume. The macOS builds are Developer ID-signed and notarised, so they load
with no Gatekeeper step.

## Two plugins

| | |
| --- | --- |
| **Downpour** | A *source*. Draws rain over its own background, on its own layer. |
| **Downpour Over** | An *effect*. Draws the same rain over the incoming clip, so the controls live on the clip rather than a layer above it. |

Both are the same code with one flag different, which is what stops them drifting
apart.

## Presets in Resolume's own menu

Both plugins come with eight presets in Resolume's own preset menu, the dropdown at
the top of the panel: the seven factory looks from the plugin's Preset list (The
Film, Amber Dump, Binary Storm, Code Crawl, Plato's Cave, White Rabbit and Red
Pill), and one each that the list doesn't have:

| Preset | Plugin | What it is |
| --- | --- | --- |
| **Rain Only** | Downpour | The default rain with no background, falling over whatever is on the layers below. |
| **Rain Over Clip** | Downpour Over | The default rain straight over the clip, with no veil. |

There's nothing to install. The first time Arena or Avenue loads the plugin, it
writes them into `Documents/Resolume Arena/Presets/Sources/SW Downpour/` and
`Presets/Video Effects/SW Downpour Over/`, before Resolume reads those folders, so
they're there on the first launch. A preset leaves the Font, Seed, Mix, tempo sync
and audio routing as they are. Downpour only replaces a preset it wrote and you
haven't changed: edit one and yours stays, delete one and it stays gone. Delete the
whole folder to get them all back. Set `STOATWORKS_ARENA_PRESETS=off` to stop it
writing anything.

## It reads whatever you give it

The rain doesn't know the difference between an alphabet and a book. Both are a
list of characters, and the only question is whether it picks from them at random
or reads them in order. The Source control decides that for you, because the two
combinations it rules out are both traps: scattering a novel is an expensive way
to make noise, and sequencing a six-character alphabet is a marquee that repeats
every six cells.

| | |
| --- | --- |
| ![Generated code](docs/code.png) | ![Alice in Courier New](docs/text.png) |
| **Code** — a token grammar, not random characters. What makes text read as *code* at rain speed is its punctuation density: brackets, semicolons, arrows, hex literals and camelCase. Prose has almost none of them. | **A document, played out in order.** Consecutive characters down a column, consecutive columns across the frame, advancing by a screenful each time the drops recycle — so the text genuinely streams past rather than being sampled from. |

**Junk** draws from katakana, katakana with digits, hex, binary, ASCII, digits or
latin. **Four public domain works** are built in: *Alice in Wonderland*, Plato's
allegory of the cave, Hamlet's soliloquy, and Descartes on methodical doubt and
the cogito. Or type your own text, or point it at any `.txt` on disk.

## Any font, and it cannot leave you with a blank frame

Pick from the fonts installed on the machine, or point it at any `.ttf`, `.otf`
or `.ttc`. There's also a bitmap face drawn for this project, and it's the
floor rather than a placeholder: **fallback is per character, not per font.**
Choose a font with no katakana and you get your font for the latin and the
built-in face for the katakana, instead of a grid of empty rectangles.

That matters more than it sounds. A composition stores a font *path*, and the
next machine is a different rig in a different country. A plugin whose picture
depends on a path that might not resolve needs somewhere to land, and a blank frame
in front of an audience isn't a good place to land.

**Fonts travel by name, from the next release.** Each family in the Font dropdown
carries a number made from its name rather than its place in *this* machine's list,
and that number is what Arena saves, so a composition finds the same family on a rig
with a different set of fonts. On one without it you get the built-in face, and the
composition keeps the choice for the next machine that has it. **v1.0.11 and earlier
save a picked family as its place in the list**, which is a different font on the
next rig, and the name never went with it, whatever earlier versions of this page
said. Those releases have nowhere to type a name, so for a composition that's going
anywhere, point Font File at the font instead: it's saved as a path, and finds the
font wherever it sits at the same path. A composition saved by an older release
still opens as it did, its place read the way the old releases read it: names'
numbers start at 65,536, so a place can't be mistaken for one. Arena's list shows
nothing picked for it, as for any number none of its entries has; pick the font
again and save, and from then on it goes by name.

## Over your footage

![Rain over a clip](docs/over.png)

<sub>`Downpour Over` on a test gradient, with the plugin's own background at 35%
opacity veiling the clip beneath.</sub>

## Nothing about it drifts

A cell is a **closed-form function of its column, its row and the host's clock**.
There is no simulation state anywhere: no feedback texture, no ping-pong buffer,
no "previous frame".

It's the most useful thing about it. A state-based rain advances one frame at a
time, so its speed is whatever the frame rate happens to be, and Resolume's frame
rate drops when the show gets heavy. This one runs at
the speed you asked for whether the host is managing 60 fps or 20, looks
identical at 720p and at 4K, and can be scrubbed to any point without playing
what came before.

## Controls

**Rain:** Speed, Direction (down, up, right, left), Columns, Trail, Density,
Mutation, Fade, Seed. Mutation scales with Speed, so winding Speed down calms
the whole picture (glyph churn included) rather than leaving a shimmering
wall behind slower heads.

**Text:** Source, Characters, Custom Text, Text File, Mirror Glyphs.

**Font:** Font, Font File, Glyph Size.

**Colour:** Text colour and opacity, Head colour and boost, Background colour
and opacity, Glow.

**Output:** Mix (the effect variant: how the rain sits over the clip).

**Tempo:** Sync (Free, Beat, Bar). Free runs Speed in rows per second on the
host's clock. Beat and Bar lock the rain to Resolume's BPM: Speed becomes rows
per beat or per bar, and each interval's travel is eased in hard at the front,
so the rain visibly kicks on the grid rather than merely matching its average
speed to it.

**Audio:** Audio (an FFT input: pick an audio source on it in Resolume) and
Audio Level. Each column is gated by its own slice of the spectrum, low
frequencies at the left of the frame, so the bass end flares on the kick and
the treble end shimmers with the hats. This is per-column: Resolume's own
per-parameter audio link can pump one slider, but it can't give sixty columns
sixty different bands. FFGL only, since OFX hosts have no audio analysis.

The head colour is worth finding early. The bright leading character is most of
what reads as digital rain rather than as a screensaver.

## Status

**Tested in Resolume Arena** for v1.0.12: Arena 7.29 on macOS, where all sixteen
presets are listed and recall exactly and the source's transparency was measured off
the composition, and Arena 7.27.1 on Windows, on a VM with software rendering, through
the plugin-bench gate: 19 checks passed, none failed, 3 skipped (audio, which the VM
has no device for, and Mix, which the source never reads). There, too, the sixteen
presets were written on first launch and recall exactly. Mutation, Text File and Font
File moved the picture by less than the VM's frame-to-frame noise and were left
inconclusive rather than passed. The OpenFX build of v1.0.9 renders as a Fusion
tool in DaVinci Resolve Studio 21.1 on macOS, and its generator's rain moves there;
v1.0.8's failed every frame on that page. No other page of Resolve, and no other
OpenFX host, has been tried.

**v1.0.12 fixed the source's transparency.** Arena reads a source's output as straight
alpha and Downpour wrote it premultiplied, so with Background Alpha turned down the
rain over another layer came out at about a third of its brightness. On Arena 7.29, a
plain white background at 50% composited over black at 64 before and at 128 now. The
effect was already right: Arena reads an effect's output as premultiplied.

Also in v1.0.12, a font picked from the list is saved as a number made from its name,
not its place in the list (see [Any font](#any-font-and-it-cannot-leave-you-with-a-blank-frame)),
so it survives a move to a machine with other fonts, and a composition saved by v1.0.11
or earlier opens as it did. The fix is Knockout's, which came back as the same family
in Arena 7.28.1 on a Mac with a different set of fonts. Downpour's build of it is
checked by `dptest --font`; carrying a composition to another machine hasn't been tried.

`tools/verify.sh` runs:

| Check | What it proves |
| --- | --- |
| `--rain` | The shader's arithmetic against an independent C++ implementation, over ~40,000 cells: every direction, three resolutions, mutation on and off, and a drop that has wrapped. Worst disagreement ~3e-6. |
| `--readback` | A rendered frame of *Alice* read back character by character out of the pixels and reassembled — **100%**. Covers UTF-8 decode, atlas build, slot mapping, the stream texture and the glyph fetch. |
| `--overhang` | A lone T at Glyph Size 1.0 reaches past the top of its cell and is drawn whole: 1.6 times its size at 0.75 both ways, top bar and all. Fails against the shader from before #3 was fixed. |
| `--font` | The drawn face's own invariants, and where every glyph in the atlas came from. The Font list's values follow each family's name, not its place; a value saved on another machine finds its family or the built-in face, and an older composition's place still picks what it did. Fails with the old position values put back. |
| `--alpha` | The source writes straight alpha, the way Arena reads it: a white background at 50% comes out white at alpha 128, and the rain over a clear background, composited over black as Arena does it, matches the rain over an opaque black one to a level. Fails on v1.0.11's output, at 37% of the brightness. |
| Arena presets | `presets/arena.json` matches the factory table in `source/Presets.h`, and the preset XML matches what the Stoatworks preset kit builds from it (skipped where the kit isn't checked out). In Arena, `arena_presets.py check`: all 16 listed and recalled to the exact values asked for. |
| `sweep.py` | All 30 controls move the picture. This is the only thing that catches a GLSL uniform whose name does not match the C++, which is silent everywhere else. |
| `lipo` / `nm` | The macOS bundles are universal and export `plugMain`. |

None of it has been run on real footage or against a projector.

## Building

```bash
git clone --recursive https://github.com/stoatworks-labs/downpour
cd downpour
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build     # into ~/Documents/Resolume Arena/Extra Effects
```

`CLAUDE.md` is the command reference. `AGENTS.md` is the design rationale and the
list of traps; read it before changing the rain maths, the atlas or the font
handling.

<!-- attributions:start -->
This project is built on other people's work — see [ATTRIBUTIONS.md](ATTRIBUTIONS.md).
<!-- attributions:end -->

## Licence

MIT — see [LICENSE](LICENSE).

The glyphs in `source/GlyphData.cpp` are drawn for this project and are MIT along
with everything else. Downpour ships **no** recreation of the film's typeface, on
purpose: the well-known fan font is free for personal use only. Mirrored
half-width katakana is a technique rather than something anyone owns, so the
built-in face draws its own, unmirrored at their real code points and flipped at
sample time.

The four built-in passages are public domain in the United States, taken from
Project Gutenberg with the header, footer and trademark stripped (see
[texts/SOURCES.md](texts/SOURCES.md)).

Vendored: the [Resolume FFGL SDK](https://github.com/resolume/ffgl) and
[stb_truetype](https://github.com/nothings/stb) (public domain).

This project is not affiliated with, endorsed by, or connected to Warner Bros. or
the makers of *The Matrix*.
