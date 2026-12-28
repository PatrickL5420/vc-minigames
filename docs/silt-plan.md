# Silt: final plan

Status: approved. Stage 1 (matter in motion) is built; the rest follows in the order below.

Silt is a small living world in a window inside Discord, for something to do with your hands while you're in a call. You can pour it, stir it, throw it, grow it, harvest it and build with it. There is nothing to win and nothing to learn.

## The tenet

> **Every pixel is physically simulated, or can be the moment something disturbs it.**

What that means in practice:

1. **Every pixel is matter.** It has a material, mass, position, speed, temperature and dampness. None are decoration.
2. **At rest is not the same as fake.** Settled ground sleeps to save time. Touch it, wet it, heat it or undermine it, and it wakes as the same grains it was.
3. **No canned animations.** Nothing plays a prepared sequence. A tree sways because air pushes springy wood. Fire flickers because hot gas rises.
4. **No scripted outcomes.** Code describes how matter behaves, never "when X happens, show Y".
5. **Mass is conserved.** Nothing appears, vanishes or changes size by itself. Only **Pour** adds and only **Remove** takes away, and both do it visibly.
6. **Nothing changes in one frame.** Every change is a process you can watch.

**Where this has limits:**
- Time is sped up: grass takes seconds, rivers take minutes.
- Growth follows rules about light, water and space, not simulated cells.
- Chemistry is limited to what the materials list describes.
- Glow, shading and sound are not matter, but they are always worked out from the matter's real state.

## Physics

Everything runs in one compiled core (WebAssembly), written in C, with **Box2D 3** built in.

| Matter | How it's simulated |
|---|---|
| **Solids:** logs, planks, stone blocks, trunks, branches | **Box2D 3**: real shapes, mass, friction, joints that bend and break |
| **Liquids:** water, oil, lava | Particles with a shared pressure calculation (FLIP) |
| **Grains:** sand, dirt, gravel, ash, seeds | One grain per cell of the pixel grid, each with its own speed, weight and friction, moving cell by cell; asleep when settled |
| **Gases:** air, steam, smoke | A flowing grid that carries heat, vapour and smoke, and conserves them |
| **Heat** | Passes between everything that touches, and takes energy to melt or boil |

**They all push on each other.** Water lifts logs and logs displace water. Sand weighs a bridge down. Hot air rises off lava and carries steam. A gust moves leaves. Because it all shares the same memory, this costs little.

### Why Box2D 3

I timed the candidates on stacks of ten logs, on the cloud machine:

| Library | 300 logs, typical | Movement after 20 s | Added to the build |
|---|---|---|---|
| **Box2D 3, compiled with our own code** | **0.06 ms** | 0.05 | See below |
| Rapier (SIMD version) | 0.14 ms | 0.05 | 3.4 MB |
| planck | 0.68 ms | 0.14 | 215 KB |

Movement is in simulation units, where a log is 0.5 tall. A single stack of ten was still standing after a simulated minute, with no log more than 0.05 from where it started.

- **No existing library covers all of this.** Box2D handles solids only. Water, grains and gas are our own code around it.
- **Size:** my test core, with Box2D, water and air, packs down to **125 KB**. The finished one will be larger. For comparison, the Vencord build is 887 KB today.
- **Licence:** Box2D is MIT, so it can be included with its licence file.
- **Still no npm dependencies.** The new repo compiles the core and saves the result as one file in the plugin folder. VoiceCaptions' build just copies it and needs no new tools.

### Performance

Rough versions at 320 × 200, typical milliseconds per step:

| Part | Plain JavaScript | Compiled |
|---|---|---|
| Water, 12,000 drops | 3.3 | **2.2** |
| Water, 24,000 drops | 6.2 | **4.2** |
| Air, heat and steam | 3.5 | **2.0** |
| Moving grains, 4,800 | not tried | **4.0** |
| Moving grains, 12,000 | not tried | **10.0** |
| 300 logs | not tried | **0.06** |

- **A busy scene is about 8 ms:** 12,000 drops, 4,800 moving grains, air and logs. A 60 fps frame is 16.7 ms. Drawing, plants, the pushing between systems and slow processes come on top.
- **Moving grains are the expensive part.** Settled ones cost almost nothing. A very large landslide could dip below 60 fps, so stage 1 includes speeding this up.
- **It all runs in a background thread,** including drawing, so Discord's own thread only handles the window and toolbar.
- **Tested on Discord's live login page in Chromium:** the packed core loaded in a background thread in 10 ms, and water plus air took 3.8 ms a step. In an earlier test, a background thread drew its own WebGL canvas at 60 fps. Vesktop itself still needs checking.
- **On a slower PC** it lowers glow, then air detail, then runs at 30 steps a second. It never deletes matter to save time. Pour stops at a maximum instead.

## Controls

Left click or moving the mouse. Scrolling over the world changes the size, which also has three buttons.

| You do | What happens |
|---|---|
| **Move the mouse** | Your hand pushes air and water, and brushes plants aside |
| **Drag loose matter** | Scoops a handful; let go while moving to throw it |
| **Drag a solid piece** | Lifts it by the point you grabbed, so it swings and has weight |
| **Drag a tree** | It bends, strains and snaps |
| **Drag the window's title bar** | The contents slosh, gently |

The hand is part of the physics: something loose is carried as one rigid piece, at the angle you took it, and something fixed to the ground is only tugged. A handful of loose matter keeps its shape until you let go, and stops at what's solid.

**Toolbar:** Hand, Pour (with material swatches), Remove, a size slider, and World (pace, new world, settings). It fades while you play and uses Discord's own components. The game never listens to the keyboard, so typing and push-to-talk can't be affected.

## Matter and change

You pour from ten: **water, sand, dirt, stone, gravel, seeds, oil, lava, ice, salt.** Everything else has to be made or found.

| What you see | What is really happening |
|---|---|
| Dirt turning to mud | Water soaks between grains, which lowers their friction until they flow |
| Damp soil holding an edge | A little water makes grains stick together |
| Puddles drying | Water leaves for the air, faster when warm, dry or windy |
| Rain | Vapour rises, cools, forms droplets, and they get heavy enough to fall |
| Fire | Hot wood gives off gas that burns while there is air, heating more wood |
| Smothering a fire | The air around it runs out |
| Ash | What's left; the rest went into the air as smoke and vapour |
| Lava crusting over | The outside cools below its melting point first |
| Glass | Sand melted, then cooled |
| Cloudy water | Fast water lifts grains and drops them where it slows |

Smoke thins into the air, plants take that carbon back, and rot returns it to the soil.

## Trees and building

- **A tree is a real structure:** wooden segments joined by springy joints, thicker at the base. Swaying, drooping under rain and bending to your hand all come from that.
- **No two are alike.** A tree is generated from parameters (branching angles, how strongly it reaches for light, taper, stiffness, leafiness) and a seed, and then grows by rules from where it stands. New kinds are new parameters, not new code.
- **It grows** segment by segment from water in the soil and carbon in the air, towards light and space. Roots hold soil together.
- **Harvesting:** pull until the strain passes the joint's strength. Where it breaks depends on where you pull, how thick it is, and whether it's wet, dry or burnt.
- **Cut, burnt or undermined trees** fall because nothing holds them up.
- **Building:** logs stack, lean, roll, float and burn. Wood you put down sticks to what it lands on, whether ground or other wood, and becomes part of one object: a post, a roof, a box. Each join has a breaking point, and a post comes loose if the ground around it is dug or washed away.
- **Stone** breaks into blocks you can stack. **Mud** seals gaps and stiffens as it dries.

Dams, rafts, bridges, roofs and chutes aren't features. They're just what these rules allow.

## The slow world

Separate processes reshape the land over minutes. Each looks at what's happening nearby and requests small transfers of matter; none can create or destroy it.

| First set | Driven by |
|---|---|
| Water cycle | Warmth, humidity, wind |
| Erosion and settling | Real water speed over real grains |
| Weathering | Water, frost and heat cracking stone |
| Plant life | Light, water, crowding, soil |
| Volcanoes | Pressure in a chamber of rock that has actually melted |

Rock goes round: stone, gravel, sand, silt, pressed back into rock, melted, erupted. That stops the land from simply wearing flat.

**Pace** is a slider: off, slow (default), faster, time-lapse. It never speeds up the physics itself. Eruptions are rare, slow, and announced by warm ground and steam.

## Extendible by design

Everything new should be an added file, not an edit to existing code. Five places to plug in:

| To add | You write | Example later additions |
|---|---|---|
| **A material** | One entry of properties: density, friction, stickiness, thickness, strength, heat, what it melts or burns into | Clay, snow, metal, honey, acid |
| **A slow process** | A small file: what it reads, how often it runs, which transfers it requests | Seasons, tides, dunes, earthquakes, glaciers |
| **A tool** | A small file: what the hand does while pressed | Rope, fan, heat lamp, magnet |
| **A living thing** | A growth recipe built from the same joints and grains | Vines, mushrooms, fish, worms |
| **A look or sound** | A layer that reads the world's state | Heat haze, night, rain sounds |

And above Silt, **a new game** is a new folder that uses the shared shell.

What keeps that safe over time:
- **One gatekeeper for matter.** All changes to mass, water and heat go through one place that checks the totals. An addition can be dull, but it can't break the world.
- **Materials are data.** Behaviour comes from numbers, so a new material reacts sensibly with the existing ones straight away.
- **Spare properties per grain,** so later features don't need a redesign.
- **Physics systems are separate parts** behind a small common interface, so one can be replaced without touching the rest. For example, water could later move to the graphics card.
- **Saves have a version number** and are upgraded, so updates don't lose your world.
- **Same start, same result** on the same version, which makes bugs repeatable.
- **An automatic test every addition gets for free:** it's dropped into a busy world for ten simulated minutes, and mass, stability and speed must hold.
- **`EXTENDING.md`** with a worked example of each kind.

## Look, sound and calls

- **One pixel grid for everything.** Grains sit in whole cells, and water, wood and stone are drawn on the same grid, so moved matter looks exactly like what the world started with.
- **320 × 200 world,** 2 screen pixels each by default (about 640 × 400), resizing in whole steps.
- **Mood:** calm, dark and glowing. Light comes from hot things and glowing moss.
- **Starting worlds:** valley with a stream, volcanic island, cave, empty plot. Yours is saved on your PC.
- **Sound** is off by default, and made from what's happening: impacts, flow, cracks, hisses.
- **Reduced motion** turns off window sloshing and flicker. Physics carries on.
- **Pausing:** clicking elsewhere, minimising, switching apps or closing freezes everything. The first click back only wakes it. Closing stops the thread.

## Code layout

```
core/                      C source, compiled by the new repo's CI
  ledger  materials  grains  liquid  gas  heat  solids  plants  hand
  box2d/                   unmodified Box2D 3, plus a small platform file
plugin/minigames/          the only folder VoiceCaptions copies
  index.tsx  styles.css    plugin definition; CSS prefix mgames-
  shell/                   window, toolbar, pause, settings, saving
  games/silt/
    materials/  processes/  tools/  life/  layers/  worlds/
    render/                drawing, in the background thread
    generated/             packed core and thread code
    LICENSES/              Box2D
```

CI rebuilds `generated/` and fails if it doesn't match the source, so the compiled part can always be checked.

## Build order

Each stage ends with a mock-up page you can play with, screenshots and timings.

1. **Foundation.** Core, ledger, water, grains, Box2D, the hand, and all three pushing on each other. **Then a small test build in your Vesktop,** because everything rests on it.
2. **Soaking.** Damp soil, mud, seepage, cloudy water.
3. **Heat and air.** Wind, steam, rain, ice, fire, lava, glass.
4. **Life and building.** Trees, grass, harvesting, joining, breaking.
5. **Slow world.** Water cycle, erosion and settling, then weathering, plant life and volcanoes.
6. **Discord.** Window, toolbar, server-list button, settings, saving.
7. **Shipping.** Light, sound, starting worlds, `EXTENDING.md`, tests with VoiceCaptions on and off, and the exact change vc-captions needs.

**Stage 1 is finished when:**
- a dam break looks and feels right, with logs floating and rolling in it;
- sand poured on a plank bridge bends it, then breaks it;
- water finds its level through a U-shaped tunnel;
- a pile rests at a believable slope, sleeps, and wakes when dug into;
- no matter is gained or lost;
- a busy scene stays at 60 fps.

If grains as particles can't be made fast enough, I'll show you the options before changing the approach.

## Testing

**Automatic:** mass totals through everything, including saving; no jumps in mass, temperature or look in one step; floating depth, water levels and pile slopes; ice water staying cold; sealed fires going out; stacks standing and overloaded bridges breaking; an hour of time-lapse; calm, busy and worst-case speed; nothing left behind after `stop()`; type-check, build with both plugins, and live Discord lookups.

**Only in your Discord:** feel, background threads and compiled code in Vesktop, processor use in a real call with VoiceCaptions running, sloshing while dragging, and speed on your PC.

## Risks

| Risk | Plan |
|---|---|
| Moving grains cost too much | Tackled first, in stage 1 |
| Joining water, grains and solids causes leaks or jitter | The core of stage 1, with its own tests |
| Emergent worlds misbehave in odd ways | Mass checks, repeatable runs, long automatic tests |
| Strict realism is dull | Tune strengths and speeds for feel, never the mass rules |
| Uses too much processor in calls | Sleeping, lower detail, measured on your PC |
| It's a large project | Every stage is playable, so you can stop at any point |

## Settled decisions

Single player. No scores. No keyboard. No undo. Off by default. Own public repo, `vc-minigames`. Plugin `Minigames`. VoiceCaptions pins an exact commit, and its repo isn't touched until you approve that change separately.
