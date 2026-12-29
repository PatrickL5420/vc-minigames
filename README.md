# vc-minigames

A [Vencord](https://github.com/Vendicated/Vencord) user plugin: little physics toys to play with inside Discord while you're in voice. No scores, no goals, no accounts, no network. Everything works with the left mouse button or by just moving the mouse; scrolling changes the size of what you pick up or pour.

**Zen** is the first: a small, calm garden of soil, sand, water, wood and stone where every pixel is physically simulated. It's built in stages; [docs/zen-plan.md](docs/zen-plan.md) has the plan and what's done so far.

- **Things break.** Stone, wood and rock crack where they're weakest. Pull at rock and it resists, then a piece comes away.
- **Things grow.** Sow seeds in damp soil and grass spreads; wild flowers come up in fields; trees grow by a published model of how real ones do, drink, shed leaves, and can be pruned, harvested or felled. They're species grown as bonsai: Japanese maple, black pine, juniper, Chinese elm and cherry.
- **Ground holds water.** It soaks in, wicks, drains and seeps out. Damp soil holds an edge; soaked soil turns to mud that comes up in blobs, slumps and smears.

- **Hand:** drag to scoop up loose matter, or to pick up wood and stone. Moving the mouse stirs the water and leads a gentle breeze after it: leaves and petals blow about, grass and flowers sway, and each branch of a tree moves by itself.
- **Beam** and **Post** give you a piece of wood, level or upright; the size sets its length. Wood you put down sticks to the ground or wood it lands on, as one object. Pull hard enough and it breaks.
- Scroll while you carry something solid to turn it.
- **Prune:** click a branch to cut it; what will go lights up first. Drag to trim twigs. The white circles are suggestions, and the shears glide on to them. New shoots come from below each cut.
- **Rake:** drag along sand to draw lines in it.
- **Sand, Dirt, Gravel, Water, Stone:** hold to pour. **Grass seed**, **Flower seed** and **Tree seed** need damp soil and light. **Remove** takes matter away.
- It stops completely while hidden, closed or when Discord isn't the window in use.

## Use it

Copy `plugin/minigames` into Vencord's `src/userplugins/`, run `pnpm build`, and turn on **Minigames** in Vencord's plugin settings. It is off by default and needs nothing installed. It opens from the button above the server list, or from the Vencord toolbox.

## Work on it

| | |
|---|---|
| `plugin/minigames/` | The whole plugin: `shell/` is the window, `games/` has one folder per game |
| `plugin/minigames/games/zen/generated/` | The compiled core and the background thread's code. Made by `npm run pack`; CI checks that it matches the source |
| `core/` | Zen's physics in C, with [Box2D 3](https://box2d.org) |
| `mockup/` | The plugin's window in an ordinary web page |
| `web/` | The page Vercel publishes on every push, to try things in a browser. `?stats` shows timings |

```bash
npm install
```
```bash
npm run mockup
```
```bash
npm run web
```
```bash
npm test
```

After changing `core/`, or anything the thread uses, run `npm run pack`. That needs clang and lld with wasm support; on Ubuntu 24.04: `apt install clang lld wasi-libc libclang-rt-18-dev-wasm32`. Changes to materials or worlds only need `npm run pack -- --worker`, which needs no compiler.

## Where the numbers come from

- How branches move: Featherstone's articulated-body method, with springs. How stiff they are is worked out from the load they carry, with a margin chosen by eye.
- Trees: [Palubicki and others, 2009](https://www.algorithmicbotany.org/papers/selforg.sig2009.html). Pruning and the suggested cuts: [Bonsai Empire on pruning](https://www.bonsaiempire.com/basics/styling/pruning), and Bonsai4me on [developing branches](https://bonsai4me.com/?p=2960), [taper](https://bonsai4me.com/?p=2981), [design guidelines](https://bonsai4me.com/a-guide-to-bonsai-critique/) and [the crown](https://bonsai4me.com/bonsai-apex-crown-building/).
- Water in sand and loam: van Genuchten curves with Carsel and Parrish's 1988 averages. One second is four hours.
- Mud: how strength falls with water is fitted to [measurements of Chengdu clay](https://www.frontiersin.org/articles/10.3389/fphy.2022.849633/full).
- Gravel, litter, and all colours are estimates.

GPL-3.0-or-later. Box2D is MIT: see [LICENSES.md](plugin/minigames/games/zen/LICENSES.md).
