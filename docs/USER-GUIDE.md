# Downpour user guide

Downpour draws **falling columns of characters (digital rain)** for
[Resolume](https://resolume.com) Arena and Avenue, as a pair of FFGL plugins, and again as an
OpenFX plugin for Resolve, Vegas, Nuke and Natron.

![Katakana rain on black](hero.png)

*The default: mirrored half-width katakana, green on black, sixty columns.*

> **Before you rely on this:** the rain is verified numerically against an independent
> implementation of the same maths over ~40,000 rendered cells (every direction, three
> resolutions, mutation on and off, and a drop that has wrapped), with a worst disagreement of
> ~3e-6. Separately, a rendered frame of *Alice* is read back **character by character out of the
> pixels** and reassembled at 100%, which covers the UTF-8 decode, the atlas build, the slot
> mapping, the stream texture and the glyph fetch in one go. All 30 controls demonstrably move the
> picture.
>
> **It's been tested in Resolume Arena:** v1.0.12 in Arena 7.29 on macOS, where all sixteen
> presets are listed and recall exactly and the source's transparency was measured off the
> composition, and in Arena 7.27.1 on Windows, on a VM with software rendering, where
> every control the plugin-bench gate could measure moved the picture and the presets appeared on
> first launch and recall exactly. It
> hasn't been run on a Windows graphics driver, on real footage or against a projector. Try it on a
> spare layer before you put it in a show.
>
> It's released at **v1.0.12**, which adds presets to Resolume's own menu, fixes the source's
> transparency (with Background Alpha turned down, v1.0.11 and earlier drew the rain over another
> layer at about a third of its brightness), and saves a font picked from the list by its name, so
> it survives a move to another machine. v1.0.11 let a glyph larger than its cell overlap its
> neighbours instead of being cropped ([issue #3](https://github.com/stoatworks-labs/downpour/issues/3)),
> v1.0.10 resolved a font family to its regular face, and v1.0.9's OpenFX build was the first to
> render on DaVinci Resolve's Fusion page, with the rain falling at the composition's frame rate;
> v1.0.8's failed every frame there. Only the Fusion page has been tried, not Resolve's Edit or
> Color page, Vegas, Nuke or Natron.
>
> This codebase was created with AI assistance, directed and reviewed by a human author.

---

## Installing

Both plugins are in every download. Drop them into `~/Documents/Resolume Arena/Extra Effects` (or
the Avenue equivalent) and restart Resolume.

The macOS builds are Developer ID-signed and notarised, so they load with no Gatekeeper step. The
Windows builds are unsigned, but plugin files aren't gated the way `.exe` files are, so only the
installer trips SmartScreen, once.

### OpenFX hosts

Copy `Downpour.ofx.bundle` from the `-ofx-` download into `/Library/OFX/Plugins` (macOS),
`C:\Program Files\Common Files\OFX\Plugins` (Windows) or `/usr/OFX/Plugins`
(Linux). **Both plugins are in the one bundle.** It's the identical rain: the OpenFX build calls
the same code the shader is measured against.

There's no Audio group there, because OFX hosts have no audio analysis.

## Two plugins

| | |
| --- | --- |
| **Downpour** | A *source*. Draws rain over its own background, on its own layer. |
| **Downpour Over** | An *effect*. The same rain over the incoming clip, so the controls live on the clip rather than a layer above it. |

Both are the same code with one flag different, which is what stops them drifting apart.

## Presets in Resolume's own menu

Both plugins come with eight presets in Resolume's preset menu, the dropdown at the top of the
panel. Seven are the factory looks from the plugin's own Preset list, and picking one sets that
list to match. The eighth is different for each plugin:

| Preset | What it sets |
| --- | --- |
| **The Film** | The default: mirrored half-width katakana and digits, green on near-black. |
| **Amber Dump** | Hex in amber on a brown-black background, like an old terminal's memory dump. |
| **Binary Storm** | Fine, dense binary in blue, falling fast. |
| **Code Crawl** | Generated source code crawling right to left in pale cyan. |
| **Plato's Cave** | The cave passage from the *Republic*, slower and readable, in green. |
| **White Rabbit** | *Alice* in white, rising instead of falling. |
| **Red Pill** | The Film's katakana and digits, in red. |
| **Rain Only** (Downpour) | The default rain with no background, so it falls over whatever is on the layers below. |
| **Rain Over Clip** (Downpour Over) | The default rain straight over the clip, with no veil. |

There's nothing to install. The first time Arena or Avenue loads the plugin, it writes them into
`Documents/Resolume Arena/Presets/Sources/SW Downpour/` and
`Presets/Video Effects/SW Downpour Over/`, before Resolume reads those folders, so they're there on
the first launch. They're ordinary Resolume presets. A preset leaves the Font, Seed, Mix, tempo
sync and audio routing as they are, because those belong to your rig, not the look.

Downpour only replaces a preset it wrote and you haven't changed: edit one and yours stays, delete
one and it stays gone. Delete the whole folder to get them all back. Set the environment variable
`STOATWORKS_ARENA_PRESETS=off` to stop it writing anything.

---

## It reads whatever you give it

The rain doesn't know the difference between an alphabet and a book. Both are a list of
characters, and the only question is whether it picks from them **at random** or reads them **in
order**. The **Source** control decides that.

It rules out the other two combinations on purpose, because both are traps: scattering a novel is
an expensive way to make noise, and sequencing a six-character alphabet is a marquee that repeats
every six cells.

| | |
| --- | --- |
| ![Generated code](code.png) | ![Alice in Courier New](text.png) |
| **Code** — a token grammar, not random characters. What makes text read as *code* at rain speed is its punctuation density: brackets, semicolons, arrows, hex literals and camelCase. Prose has almost none of them. | **A document, played out in order.** Consecutive characters down a column, consecutive columns across the frame, advancing by a screenful each time the drops recycle — so the text genuinely streams past rather than being sampled from. |

**Junk** draws from katakana, katakana with digits, hex, binary, ASCII, digits or latin. **Four
public domain works** are built in: *Alice in Wonderland*, Plato's allegory of the cave, Hamlet's
soliloquy, and Descartes on the cogito. Or type your own, or point it at any `.txt` on disk.

---

## Fonts, and why it cannot leave you with a blank frame

Pick from the fonts installed on the machine, or point it at any `.ttf`, `.otf` or `.ttc`. There
is also a bitmap face drawn for this project, and it's **the floor rather than a placeholder**:
fallback is **per character, not per font**. Choose a font with no katakana and you get your font
for the latin and the built-in face for the katakana, instead of a grid of empty rectangles.

That matters more than it sounds. A composition stores a font *path*, and the next machine is a
different rig in a different country.

**Fonts travel by name, from the next release.** The Font list is this machine's fonts, so a
family's *position* in it means a different font on another computer. Each family in the list
carries a number made from its name instead, and that number is what Arena saves, so the
composition finds the same family wherever it's installed. If the next machine hasn't got the
font, you get the built-in face, and the composition keeps the choice for a machine that has it.

**In v1.0.11 and earlier a picked font is saved as its position.** Nothing saves the family's name
alongside it, so a family picked from the list comes back on another computer as whatever sits at
that position there. Those releases have nowhere to type a name: for a composition that's going
anywhere, point Font File at the font instead, which is saved as a path and finds the font wherever
it sits at the same path. A composition saved by an older release opens in the next one just as it
did, the position read the old way, though Arena's list shows nothing picked for it. Pick the font
again and save, and from then on it travels by name.

The built-in face draws ASCII and half-width katakana only, 140 glyphs, so accented letters such
as Å, É, Î and Ö draw blank unless you choose a font that has them.

---

## Nothing about it drifts

A cell is a **closed-form function of its column, its row and the host's clock**. There is no
simulation state anywhere: no feedback texture, no ping-pong buffer, no "previous frame".

It's the most useful thing about it. A state-based rain advances one frame at a time, so its speed
is whatever the frame rate happens to be, and Resolume's frame rate drops when the show gets
heavy. This one runs at the speed you asked for whether the host is managing 60
fps or 20, looks identical at 720p and at 4K, and can be scrubbed to any point without playing
what came before.

---

## The controls

**Rain:** Speed, Direction (down, up, right, left), Columns, Trail, Density, Mutation, Fade,
Seed. **Mutation scales with Speed**, so winding Speed down calms the whole picture (glyph churn
included) rather than leaving a shimmering wall behind slower heads.

**Text:** Source, Characters, Custom Text, Text File, Mirror Glyphs.

**Font:** Font, Font File, Glyph Size. At 0.75, the default, a glyph exactly fills its cell.
Above 0.75 it grows past the cell, to 1.6 times that size at the top of the travel, and overlaps
the neighbouring columns and rows. Where two glyphs overlap, the brighter one shows.

**Colour:** Text colour and opacity, Head colour and boost, Background colour and opacity, Glow.

**Output:** Mix, on the effect variant.

**Tempo:** Sync: Free, Beat or Bar. Free runs Speed in rows per second. Beat and Bar lock to
Resolume's BPM: Speed becomes rows per beat or per bar, and each interval's travel is eased in
hard at the front, so the rain visibly **kicks** on the grid rather than merely matching its
average speed to it.

**Audio:** pick an audio source and raise Audio Level. Each column is gated by its own slice of
the spectrum, low frequencies at the left, so the bass end flares on the kick and the treble end
shimmers with the hats. This is per column: Resolume's own per-parameter audio link can pump one
slider, but it can't give sixty columns sixty different bands.

**Find the head colour early.** The bright leading character is most of what reads as digital rain
rather than as a screensaver.

---

## If it looks wrong

**It reads as a screensaver, not rain.** Head colour and Head boost. See above.

**A grid of empty rectangles.** That should be impossible, because fallback is per character. If
you see it, the *whole* atlas failed to build, which is a bug worth telling me about.

**The text is unreadable noise.** Source is set to scatter a document. Switch to sequential, or
pick a junk alphabet instead.

**The rain speeds up and slows down with the show.** It shouldn't, because there's no per-frame
state. Check you're not on Beat or Bar sync with a wandering BPM.

**Everything shimmers even at low speed.** Mutation is tied to Speed, so this shouldn't happen
either. If it does, Mutation is high and Speed isn't as low as it looks.

**The rain looks faint over another layer.** That was a bug in v1.0.11 and earlier: with
Background Alpha turned down, the source's rain came out at about a third of its brightness over
whatever was below it. Update to v1.0.12. Downpour Over was never affected.

**My font changed on another computer.** The font isn't installed there: you get the built-in
face, and the composition still holds your choice for a machine that has it. Install the font, or
choose another. In v1.0.11 and earlier a font picked from the list is saved as its place in the
list, which holds a different font over there: point Font File at the font and save the
composition again.

---

## Licensing note

Downpour ships **no** recreation of the film's typeface: the well-known fan font is free for
personal use only. Mirrored half-width katakana is a technique rather than something anyone owns,
so the built-in face draws its own, unmirrored at their real code points and flipped at sample
time. This project is not affiliated with, endorsed by, or connected to Warner Bros. or the makers
of *The Matrix*.
