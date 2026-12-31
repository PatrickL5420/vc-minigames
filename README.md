# vc-minigames

A [Vencord](https://github.com/Vendicated/Vencord) user plugin: little physics toys to play with inside Discord while you're in voice. No scores, no goals, no accounts, no network. Everything works with the left mouse button or by just moving the mouse; scrolling changes the size of what you pick up or pour.

**Zen** is the first: a small, calm garden of soil, sand, water, wood and stone where every pixel is physically simulated. It's built in stages; [docs/zen-plan.md](docs/zen-plan.md) has the plan and what's done so far.

- **Water works.** In the dry garden a bamboo tube fills, tips and falls back on its stone; in the ravine a waterfall turns a wheel. Only the weight of the water moves them, so you can block it, turn it aside or take them apart.
- **Things break.** Stone, wood and rock crack where they're weakest. Pull at rock and it resists, then a piece comes away.
- **Trees keep their own year,** about nine minutes long. The cherry blossoms on bare twigs, turns green, fruits and drops its leaves; maple, elm, pine and juniper flower and fruit as they really do. Bees and the wind carry pollen (a cherry needs a second cherry to fruit well), birds come for cherries and berries and carry the seed, and seedlings take after both parents.
- **Plant trees close together and you get a wood.** They stand at three distances, grow tall and slim, drop their low branches and compete for light. Maples bear shade and pines don't; the ones that lose out die, fall, rot and feed the ground. A tree you've pruned is never lost this way.
- **Food goes round.** Plants take it from the soil, and it goes back where they rot, so the ground under trees turns dark and rich.
- **Things grow old.** Bark splits in each tree's own way, cuts close over, bare wood goes silver and cracks, stones darken and lose their corners, and lichen spreads. Break a stone and the new side is pale.
- **Things grow.** One kind of seed holds thirty wild plants, and what comes up is what suits the spot: thyme on sand, ferns in shade, iris at the water's edge, lilies on it. Seed also drifts in from outside, so bare ground never stays bare for long. Flowers live whole lives: bees and the wind carry their pollen, heads turn to seed, and the seed drops, blows, floats or is flung, and comes up taking after both parents. Trees grow by a published model of how real ones do, turn to the light, grow round each other, drink, shed leaves, and can be pruned, harvested or felled. They're species grown as bonsai: Japanese maple, black pine, juniper, Chinese elm and cherry.
- **Ground holds water.** It soaks in, wicks, drains and seeps out. Damp soil holds an edge; soaked soil turns to mud that comes up in blobs, slumps and smears, and stones settle into it.
- **Things rot.** Fallen twigs go first and thick wood becomes logs, where moss and mushrooms grow.

- **Hand:** drag to scoop up loose matter, or to pick up wood and stone. Moving the mouse stirs the water and leads a wind behind it: leaves and petals blow about, grass and flowers sway, and each branch of a tree moves by itself. Click right on a fruit and it comes off in your hand.
- **Wood** comes from trees: what you cut or pull off lies, leans, rolls and floats, and soaks up water. Pull hard enough and it breaks.
- Scroll while you carry something solid to turn it.
- **Prune:** click a branch to cut it; what will go lights up first. Drag to trim twigs. The white circles are suggestions, and the shears glide on to them. New shoots come from below each cut.
- **Wire:** drag a branch to bend it. The wire holds it until it has set. **Strip:** click a branch to leave it as bare, bleached deadwood. White circles mark good ones, by what growers write about [deadwood on bonsai](https://www.bonsaiempire.com/basics/styling/deadwood) and [its uses](https://en.wikipedia.org/wiki/Deadwood_bonsai_techniques).
- The arrows on the toolbar open lists: tree tools, ground, rock and plants. The button beside each keeps the one you used last.
- **Day and night** can be switched off: the sun then stays in the middle of the morning.
- **Weather** turns on clouds, humidity and rain. It's off to start with, as it adds about a fifth to the work of each step. The garden's own light breeze and the one behind your hand are always there (the garden's own stops if your system asks for reduced motion).
- **Sand, Dirt, Gravel, Water, Stone:** hold to pour. **Seeds** sow whatever suits the spot, and **Tree** a tree; both need damp soil and light. **Remove** takes matter away.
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
- Water in sand and loam: van Genuchten curves with Carsel and Parrish's 1988 averages. One second is sixteen hours.
- Mud: how strength falls with water is fitted to [measurements of Chengdu clay](https://www.frontiersin.org/articles/10.3389/fphy.2022.849633/full).
- Age: a stone's skin thickens [with the square root of time](https://pure.psu.edu/en/publications/rates-of-weathering-rind-formation-on-costa-rican-basalt/), one of two laws that fit real stones; wood goes grey [within months](https://bioresources.cnr.ncsu.edu/wp-content/uploads/2017/12/BioRes_13_1_2116_Review_-Cogulet_BL_Multifactorial_Aspect_Wood-Weathering_Coating_Degradat_12518.pdf); lichen spreads by [this growth model](https://perso.liris.cnrs.fr/egalin/Articles/2004-lichen.pdf), filled in where a pixel is nearly surrounded; pine bark breaks into [rough scaly plates](https://dendro.cnre.vt.edu/dendrology/syllabus/factsheet.cfm?ID=142) and [Chinese elm](https://ffgs.ifas.ufl.edu/tree-tour/chinese-elm) flakes. Narrow cuts [close sooner](https://auf.isa-arbor.com/content/5/6/135.full.pdf). Stone and lichen run very many times faster than life, or you'd never see them change. Those speeds, the way each bark splits and how often rot gets into a cut are estimates.
- Woods: trees in the thick of a wood are [slimmer, with lighter branches](https://www.canr.msu.edu/fccp/Engagement-ORL/FCWG-Learning-Exchange-Series-Files/2020-21-FCWG-Files/MacFarlane%20and%20Kane%202017.pdf); black pine [needs light](https://link.springer.com/article/10.1007/s00572-017-0795-7) and [maples related to this one](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC9597493/) bear shade. Pine needles rot more slowly than soft leaves. How much light each kind needs, how fast a crowded tree starves and how fast each leaf rots are estimates.
- How seeds leave: a wood sorrel was filmed throwing its seed at up to [4.7 m/s](https://www.nature.com/articles/s41598-020-65885-2); poppies are [shakers](https://www.life.illinois.edu/help/digitalflowers/Fruits/18.htm), emptied as the wind sways them, and [can't pollinate themselves](https://www.birmingham.ac.uk/news/latest/2009/06/1Jun-Poppy.aspx); most yellow iris seed [floats for months](https://pmc.ncbi.nlm.nih.gov/articles/PMC9544747). How fast plumed seed falls, how much seed survives and how long it waits are estimates.
- What mud carries: 5.14 times its strength for each pixel of width on its surface ([bearing capacity](https://en.wikipedia.org/wiki/Bearing_capacity)), rising to a customary 9 deep in it, plus buoyancy. Clay is weaker once it's been [churned up](https://en.wikipedia.org/wiki/Quick_clay); that it's half as strong here, and how hard mud brakes what falls in, are set by eye.
- The air's warmth, vapour and mist follow the steps in Harris, [Real-Time Cloud Simulation and Rendering](https://techreports.cs.unc.edu/papers/03-040.pdf). The sky is a miniature, 6.7 m to a pixel and 97 s to a second, so lift, cooling with height and the heat of condensing have their real strengths. How much water the air holds, how fast it's given off, and how damp the country's air is (a dew point of about 13 °C, which drifts) are set by eye.
- Clouds: how thick cloud lets light through follows [Kokhanovsky and others, 2005](https://www.iup.uni-bremen.de/eng/downloads/3josaa20052419.pdf), and the light the ground sends back up follows [Hillaire, 2016](https://media.contentapi.ea.com/content/dam/eacom/frostbite/files/s2016_pbs_frostbite_sky_clouds.pdf), section 5.5.1. How the weather changes, how slowly clouds move, and how strongly air rises under them are set by eye.
- Sheets and rows: both condense from a layer of damp air. How fast it cools (5 or 6 degrees an hour), how far waves lift it and how far apart they are (about 270 m) are within what's usual for such clouds, but chosen by eye. So is where the damp patches lie.
- Lenses, breaking waves and streaks: the waves behind a hill are about 1 km apart ([Stull, 17.7](https://geo.libretexts.org/Bookshelves/Meteorology_and_Climate_Science/Practical_Meteorology_(Stull)/17%3A_Regional_Winds/17.7%3A_Mountain_Waves)), and are pressed onto the air, as the garden's hills are too small to make them. Breaking waves form by themselves where one wind slides over another ([Smyth and Moum](https://tos.org/oceanography/assets/docs/25-2_smyth.pdf)). Crystals fall at half their [measured speed](https://arm.gov/research/highlights/683), to be calmer, and the garden's sky is warmer than one that has ice in it.
- Rain: how common each size of drop is follows [Marshall and Palmer, 1948](https://doi.org/10.1175/1520-0469(1948)005%3C0165:TDORWS%3E2.0.CO;2), and how fast each falls follows [Atlas and others, 1973](https://doi.org/10.1029/RG011i001p00001). How fast drops dry on the way down uses Pruppacher and Rasmussen's measurements, as given by [Loftus and Wordsworth, 2021](https://arxiv.org/abs/2102.09570). How much falls is set by eye.
- Wood gets weaker as it takes up water until its fibres are full, at about 30% ([Wood Handbook](https://issuu.com/nhla/docs/wood_handbook/104)). Keeping three fifths of its strength when wet is a round figure; it varies by species. That thin wood rots faster follows [Harmon and others, 2020](https://pmc.ncbi.nlm.nih.gov/articles/PMC7227111); how much faster, and how long it takes here, are estimates.
- Trees and light: directions and the sky's brightness follow [Pirk and others, 2012](https://cs.purdue.edu/homes/bbenes/papers/Pirk12ToG.pdf). Why shoots shorten with height and distance: [Ryan and others, 2006](https://research.fs.usda.gov/download/treesearch/61135.pdf). How much each kind turns to light, and how fast shoots shorten, were set by eye.
- **Sun:** its path is worked out for late spring at 35° north. Its strength and colour come from how much air its light passes through, and drying from the vapour pressure of water at each surface's warmth. A day takes eight minutes and a night just under two.
- Gravel, litter, and all colours are estimates.

GPL-3.0-or-later. Box2D is MIT: see [LICENSES.md](plugin/minigames/games/zen/LICENSES.md).
