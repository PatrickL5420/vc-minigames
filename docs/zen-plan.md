# Zen: the plan

This is the working plan. Items are ticked as they're finished, and new ones are added as they come up. **[Go to the checklist](#checklist)**.

Zen is a small garden in a window inside Discord, for something calm to do with your hands while you're in a call. You shape the ground, lead water through it, plant things, tend them and build with what grows. There is nothing to win, nothing to learn and nothing that hurries you.

## What makes it zen

- **Calm by default.** Left alone, everything settles: water stills, slopes come to rest, murk clears. Change is gradual, and nothing demands attention.
- **A garden, not a sandbox of hazards.** The heart of it is soil, water, stone, sand and plants. Fire and lava are possible later additions, not part of the main garden, and never appear by themselves.
- **Tending is the play.** Watering, raking, planting, pruning, placing a stone. Small actions with slow, visible results.
- **Refined.** Few tools, quiet colours, no clutter. Richer shading and textures come in a stage of their own, once the garden works.

## The tenet

> **Every pixel is physically simulated, or can be the moment something disturbs it.**

What that means in practice:

1. **Every pixel is matter.** It has a material, mass, position, speed, temperature and dampness. None are decoration.
2. **At rest is not the same as fake.** Settled ground sleeps to save time. Touch it, wet it, heat it or undermine it, and it wakes as the same grains it was.
3. **No canned animations.** Nothing plays a prepared sequence. A tree sways because air pushes springy wood. Mist drifts because the air carries it.
4. **No scripted outcomes.** Code describes how matter behaves, never "when X happens, show Y".
5. **Mass is conserved.** Nothing appears, vanishes or changes size by itself. Only **Pour** adds and only **Remove** takes away, and both do it visibly. The one other way in is from the country round about: seed on the wind, and a little damp air when the garden has next to no water. Both are counted.
6. **Nothing changes in one frame.** Every change is a process you can watch.

**Where this has limits:**
- Time is sped up: grass takes seconds, rivers take minutes.
- Growth follows rules about light, water and space, not simulated cells.
- Leaves and grass shade the ground and weigh something, but loose matter passes through them.
- What falls from a tree slips past its branches in small jumps, because the grid itself has no depth.
- Moss, and roots inside the ground, share their pixels with the soil: they drink, hold and spread, but aren't weighed. Roots in the open are real wood.
- The sky is a miniature: real rules and proportions, not real sizes.
- Chemistry is limited to what the materials list describes.
- Glow, shading and sound are not matter, but they are always worked out from the matter's real state.

## Physics

Everything runs in one compiled core (WebAssembly), written in C, with **Box2D 3** built in.

| Matter | How it's simulated |
|---|---|
| **Solids:** logs, planks, stone blocks, trunks, branches | **Box2D 3**: real shapes, mass, friction, joints that bend and break |
| **Liquids:** water, and others later | Particles with a shared pressure calculation (FLIP) |
| **Grains:** sand, dirt, gravel, ash, seeds | One grain per cell of the pixel grid, each with its own speed, weight and friction, moving cell by cell; asleep when settled |
| **Gases:** air, vapour, mist | A flowing grid that carries heat and moisture, and conserves them |
| **Heat** | Passes between everything that touches, and takes energy to melt or boil |

**They all push on each other.** Water lifts logs and logs displace water. Sand weighs a bridge down. Warm air rises off sunny ground and carries moisture. A breeze moves leaves. Because it all shares the same memory, this costs little.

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

These are from rough versions made before building. As built, at 640 × 400 on the cloud machine with no graphics card, a step takes about 5 ms at rest and 10 ms in a busy scene, and drawing 3 to 4 ms.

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
| **Move the mouse** | Your hand pushes air, trails gently through water, and brushes plants aside |
| **Drag loose matter** | Scoops a handful; let go while moving to throw it |
| **Drag a solid piece** | Lifts it as one rigid piece, at the angle you took it; heavy things follow more slowly |
| **Drag a tree** | It bends, strains and snaps |
| **Drag the window's title bar** | The contents slosh, gently |

The hand is part of the physics: something loose is carried as one rigid piece, at the angle you took it, and something fixed to the ground is only tugged. A handful of loose matter keeps its shape until you let go, and stops at what's solid.

**Toolbar:** Hand, tree tools (Prune, with Wire and Strip in its list), the materials in lists (ground, rock, water, plants), Remove, a Day and night switch, which is on to start with, and a Weather switch, which is off. Size and new worlds are in the title bar. It fades while you play and uses Discord's own components. The game never listens to the keyboard, so typing and push-to-talk can't be affected.

## Matter and change

You pour from a few: **water, sand, dirt, gravel, stone, wild seed and tree seed** now; **clay** later. Wild seed holds every plant but the trees, and what suits the spot comes up (see Life). Moss comes by itself where soil, wood and stone stay damp. Everything else grows, or is made by what you do.

| What you see | What is really happening |
|---|---|
| Damp soil holding an edge | A little water bridges the gaps and pulls grains together |
| Dirt turning to mud | Its pores are full, so nothing pulls the grains together and friction drops |
| Dark, damp ground around a pond | Water wicks up and sideways from pore to pore |
| A spring in a bank | Full pores drip out where the ground meets the open |
| Cloudy water | Fast water takes soil apart and carries it |
| Cloudy water clearing | The soil sinks where water is slow, and is ground again |
| Puddles drying, dew forming | Moisture moves between surfaces and the air until they balance |
| Rain and mist | Vapour rises, cools, forms droplets, and they get heavy enough to fall |
| A plant growing | Water from the soil and carbon from the air become wood and leaf, one pixel at a time |
| Grass turning to straw | Its roots can't draw any more water from the soil |
| Dead leaves and branches turning to soil | They rot, faster where it's damp: water goes back, some carbon too, and most of the rest stays as soil |
| Rock breaking into slabs and blocks | The crack takes the weakest way, along beds and joints |

## Trees and building

- **A tree is a real structure.** Standing still, it's fixed wood on the pixel grid, which costs nothing and can't flicker. Pull it, knock it or dig it out and it wakes into wooden segments joined by springy joints, thicker at the base. Bending, snapping and falling all come from that. If it settles back where it was, it's the same pixels again.
- **It holds its own weight.** It grew carrying it, so only what's extra strains a branch.
- **No two are alike.** A tree is generated from parameters (branching angles, how strongly it reaches for light, taper, stiffness, leafiness) and a seed, and then grows by rules from where it stands. New kinds are new parameters in `life/index.ts`, not new code.
- **It grows by a published model:** Pałubicki, Horel, Longay, Runions, Lane, Měch and Prusinkiewicz, [Self-organizing tree models for image synthesis](https://www.algorithmicbotany.org/papers/selforg.sig2009.html) (2009). Each season, light gathered by the leaves flows down the tree and is shared out among the buds. The leading shoot has the advantage when a tree is young and loses it with age. Branches that gather too little light for their size are shed. A branch is as thick as the twigs it feeds need. Nothing says what shape a tree should be.
- **It has depth.** It grows in three dimensions and you see it from the front. A pixel is still one piece of wood: where branches cross, it belongs to the nearest one and is weighed once. What falls from a crown passes in front of the other branches or behind them.
- **It grows** segment by segment from water in the soil and carbon in the air, towards light and space. Roots hold soil together.
- **Roots follow the ground.** Most run just under the surface and spread wide, and a few go down from them, as [most real roots do](https://en.wikipedia.org/wiki/Root). They thicken with the trunk and lift into a flare at its foot. Where one is thicker than the soil over it, or the soil is dug or washed away, it shows as bare wood.
- **Harvesting:** pull until the strain passes the joint's strength. Where it breaks depends on where you pull, how thick it is, and whether it's wet or dry.
- **Cut or undermined trees** fall because nothing holds them up.
- **Building:** logs stack, lean, roll and float. Nothing sticks to what it lands on: it stays up by balance and by what it rests on.
- **Dead wood** rots from its thinnest parts in: a fallen branch loses its twigs first, and what's left is a log that softens slowly, grows moss and mushrooms, and crumbles. Damp speeds it up, and lying under water slows it down. The logs a garden starts with stay sound.
- **Stone** breaks into blocks you can stack. **Mud** seals gaps and stiffens as it dries.

Dams, rafts, bridges, roofs and chutes aren't features. They're just what these rules allow.

## Sun, air and weather

One loop, with nothing scripted: the sun warms the ground, warm damp air rises and cools, cloud forms, rain falls, the ground dries, and round again. Trees follow the same light that casts the shadows.

### The sun

- **It's really there:** a disc that crosses the sky slowly, low and warm at the ends of the day, high and pale in the middle. Dusk and night are short and soft, never too dark to garden by.
- **It has its own pace.** Soil runs at sixteen hours a second, which would make a day flash past in a second and a half. For now the day takes eight minutes and the night just under two, to be tried and agreed.
- **It leans to one side,** as it does anywhere outside the tropics, so one side of the garden is a little sunnier. Damp, moss and growth follow from that.
- **Shadows are the light that didn't get through.** Ten times a second, light is swept across the whole grid along the sun's direction, one row handing on to the next. Stone, soil and wood stop it, leaves and cloud let part of it through, and water dims it with depth. That is one pass over the grid, not a ray for every pixel.
- **Light from the whole sky fills the shadows,** so they stay soft and nothing goes black. Under a cloud only that light is left.
- **One light for everything:** what you see, what plants live on, what dries the soil, and what warms the air.
- **Basic for now:** plain, soft-edged shade. Colour of light, glow and finer shadows belong to step 7.

### Trees and the sun

Trees gather light from seven directions, weighted by how much of the day's light comes from each.

- **Light at a bud:** the light from each part of the sky is added up, strongest around the sun, less whatever blocks it on the way. The same sum gives how much light there is and which way it mostly comes from. The method, including a sky that fades as cos² of the angle from its brightest point, is from Pirk and others, [Plastic Trees](https://cs.purdue.edu/homes/bbenes/papers/Pirk12ToG.pdf) (2012).
- **The day's average, not the moment's.** A shoot follows where light comes from over a whole day. Otherwise every tree would swing about after the sun.
- **Each new piece** points in a mix of three directions: the one its bud had, the way to the light, and up or down as its kind prefers. That is the model the trees [already use](https://www.algorithmicbotany.org/papers/selforg.sig2009.html). The three trees tested in Plastic Trees have pulls of 0.03 to 0.45 for light and 0.12 to 0.44 for gravity. Ours start in that range, one pair for each kind.
- **Obstacles need no rule of their own.** A rock, bank or roof blocks light and takes up room, so buds beside it get less, and growth goes round or out from under. Move the rock and later growth fills the gap.
- **Neighbours are the same:** each tree shades the other, so they grow apart, and branches left in the dark are shed.
- **Gaps between crowns:** why some trees keep them [isn't settled](https://en.wikipedia.org/wiki/Crown_shyness), but there is evidence for branches knocking together in the wind, and wider gaps where trees sway further. Ours already sway, so shoot tips that keep knocking against a neighbour stop growing.

**Getting old.** Trees don't stop at a set height. Water is pulled up from above, and both its weight and the length of its way, [in roots, stems and branches](https://research.fs.usda.gov/download/treesearch/61135.pdf), make it harder to bring to a shoot. How much this explains is still debated, but height growth does slow down as trees get taller, and it may be why [old crowns lose their leader and flatten](https://pmc.ncbi.nlm.nih.gov/articles/PMC8403963/). So here a shoot gets shorter the higher it is and the further its water has come. A branch that went a long way out stops lower than one in the middle, which rounds the crown. How strong each effect is was set by eye.

**Keeping each kind recognisable.** The outline of a crown can come largely from the [balance between light and gravity](https://arxiv.org/pdf/1801.00964), so that balance is a fixed part of each kind, and the surroundings only push it so far:
- Branching, spacing, leaves and height stay with the kind. Only direction and vigour answer to light.
- Only young, thin shoots turn. Old wood keeps its shape.
- A trunk leans only up to a limit set for its kind, and its upward pull grows as it leans.
- Checked with one picture: each kind in the open, by a wall, under a ledge and beside a neighbour. All four should be the same kind of tree at a glance.

### Air with warmth and water in it

The air that already moves gains three things carried along with it: warmth, vapour and cloud water. The method is Harris, [Real-Time Cloud Simulation and Rendering](https://techreports.cs.unc.edu/papers/03-040.pdf) (2003), whose flat version ran on a 128 × 128 grid. Each step:

1. The air carries its warmth, vapour, cloud and own movement along.
2. Warm air and vapour lift it. The weight of cloud water pulls it down.
3. Small curls that a coarse grid smooths away are put back (vorticity confinement), which keeps clouds puffy.
4. Vapour beyond what the air can hold becomes cloud. Where there's room, cloud turns back to vapour.
5. Condensing gives off heat, which pushes the cloud higher. Evaporating takes it back.
6. As much air flows out of every box as into it.

| Real values to start from | |
|---|---|
| Vapour the air can hold | 380.16 / p × exp(17.67 T / (T + 243.5)), T in °C, p in Pa |
| Heat from condensing | 2.5 million J per kg |
| Rising air cools | 9.8 °C per km until cloud forms, then more slowly |
| Still air cools with height | about 6.5 °C per km on average |
| Height of a cloud's base | 125 m for each °C between the air's temperature and its dew point |

**The sky is a miniature.** Fair-weather cloud sits 1 to 2 km up and the garden's sky is about 20 m at the garden's scale. So the sky gets its own scale: heights, cooling and speeds are shrunk together, and each pixel of cloud stands for more water than it would really hold. The rules and the proportions are real; the sizes aren't.

**Nothing appears or vanishes.** The air's water comes from the pond, soil and leaves, and rain gives it back. The sky goes on past both edges of the window and joins up out of sight, so a cloud that drifts off is still counted and can return. The same gatekeeper checks the total.

### Clouds

They should look like real ones because they form like real ones. No cloud pictures, and no noise shaped like clouds.

| You'd see | Because |
|---|---|
| **Flat bases, all at one level** | Air from the same ground reaches its dew point at the same height |
| **Bulging, cauliflower tops** | Condensing gives off heat, so the middle keeps rising and curls over |
| **Ragged, dissolving edges** | Dry air mixes in, and cloud there turns back to vapour |
| **Growing, leaning, fading** | Each lives on the warm air under it, and higher wind pushes its top along |
| **Small fair-weather clouds or towers** | How much warm damp air there is, and how high a lid of warmer air lies |
| **A flat grey layer** | Damp air spreading out under a low lid, with little sun on the ground |
| **Mist in hollows and over water at dawn** | Ground cools at night and the air next to it reaches its dew point |
| **High streaks (mares' tails)** | Ice crystals fall out of small heads of cloud into slower wind, and dry air takes them back on the way down |
| **Rows of small puffs** | A thin damp layer, cooled on top and warmed underneath, turns over in cells |
| **A smooth flat sheet** | A damp, stable layer with hardly any rising air |
| **Stacked lenses that stand still** | Stable air goes over a hill and bobs up and down behind it. Cloud forms at each crest and dries out after it |
| **A row of breaking waves** | One wind slides over another |

- **Shading:** sunlight is dimmed on its way through the cloud, so the side facing the sun is bright and the base a little greyer. Cloud drops send most light onwards, so thin edges in front of the sun glow. Harris's shortcut for that is the starting point.
- **On the pixel grid,** in a few soft tones, slow and quiet. The first try is boxes of air 2 pixels wide in the sky, against 4 for the wind now, as 4 may look blocky.
- **They cast shadows** that drift over the garden, cool the ground, and slow what feeds them.
- **Agreed with you before it's finished:** screenshots beside photographs of the real thing, for fair-weather cloud, grey layer, rain cloud and mist.

### Rain

Cloud becomes rain much as in Kessler's scheme ([written out here](https://erf-pkj.readthedocs.io/en/latest/theory/Microphysics.html)), but with real drops:

- **Starting:** droplets join into drops once there's more than about 100 g of cloud over a square metre. So thin cloud never rains.
- **Growing:** left out. In a sky this small a drop crosses the cloud before it could sweep up much, so drops start at full size, and most of their water comes from the country's air.
- **Falling:** big drops fall faster, up to about 10 m a second, and drag air down with them.
- **Drying:** in dry air below the cloud, rain shrinks and cools the air. Light rain may never land.
- **Landing:** it becomes the same water as in the pond. It wets leaves and drips from them, soaks in, runs off, pools, and rings the pond.
- **After:** the ground dries, vapour rises again, and mist can form where it's cool.
- Those rates are per real second in a full-sized sky, so they're sped up to fit the miniature one, all by the same amount.

Rain here is gentle and passes. Thunderstorms aren't planned, though a tall cloud in very damp air should still behave like one. Cold clouds and snow would follow the same rules with ice added, as in [Thunderscapes](https://arxiv.org/pdf/2412.00703) (2025).

### What it may cost

A step takes about 5 ms at rest and 10 ms in a busy scene, out of 16.7. Sun, air and cloud together get **2 ms**. Weather changes slowly, so cloud can be worked out on every third or fourth step and drawn smoothly between. If it's still too much, the sky gets coarser before anything in the garden does.

## Life

> **The tenet of life: whatever you do, life comes back.** Leave the garden alone, tend it, or wreck it. Once things settle, what suits the place grows there. No garden ends as bare ground.

It holds by four things, none of them a rescue that steps in:

1. **Seed keeps arriving.** Wind and birds bring it from outside, one real grain at a time. Where plants already stand it comes to nothing, so it's bare ground that fills.
2. **Something suits every kind of ground.** Stonecrop, thyme and wall-rue on bare rock and dry sand; poppies, daisies and grass on dug soil; sorrel and ivy in shade; reeds, lilies and waterweed as water gets deeper; water moss on drowned rock.
3. **Water goes round.** What plants and ponds give off settles again as dew, on the land as much as on the pond. Plants of dry places can live on dew alone.
4. **Buried seed keeps,** and wakes when you dig it up.

What it can't do yet: loose stones and dry beams stay bare until lichen comes in 6e, and places with no light at all, such as deep caves, stay empty.

The garden lives by itself: plants come up where they suit, flower, set seed, age, die and feed what comes next, and everything slowly looks older. Nothing here is a scene that plays. Each part below is a small rule about light, water, room and food, and the garden is what they add up to.

It stays calm. Changes take minutes, nothing dies in a way that spoils what you're tending, and plants keep to the small, refined sizes they have now.

### One seed for everything

What used to be Grass, Flowers, Fern and Water plant is one thing to sow: **Seeds**. Trees keep a seed of their own, because where a tree goes is a decision.

- **A pixel of seed is a pinch of mixed wild seed.** What comes up depends on where it lands. The rest stays in the soil and waits, as [real seed banks](https://pmc.ncbi.nlm.nih.gov/articles/PMC3555522) do.
- **Each spot is measured** by things the garden already works out: light over the day, how damp the soil is, how deep the water is, what the ground is made of, how rich it is, and how crowded.
- **Each kind has a best value and a tolerance for each of those.** This is how ecologists describe where plants live: [Ellenberg's indicator values](https://nora.nerc.ac.uk/id/eprint/6411/1/ECOFACT2a.pdf), published for 1,791 British plants. The better the match, the likelier it comes up and the better it grows. A poor match can live, but stays small and loses to its neighbours.
- **Edges come out soft,** because kinds overlap: meadow thins into rushes, rushes into reeds, reeds into lilies.

| Where it lands | What comes up |
|---|---|
| Dry sand, full sun | Thyme, stonecrop, lavender, small tufted fescue; thrift where it's damper |
| Bare or freshly dug soil | Poppy, daisy: quick, short-lived, first to arrive |
| Sunny meadow | Fine grasses, clover, buttercup, cow parsley, knapweed, oat grass, allium |
| Shade under trees | Ferns, bluebell, wood anemone, wood sorrel, ivy |
| Damp ground | Iris, marsh marigold, rushes, purple loosestrife |
| Pond's edge | Reeds, bulrush |
| Shallow water | Water lily, pondweed at the surface |
| Deeper water | Waterweed, and water moss on stone |
| Stone and cracks | Moss, stonecrop, wall-rue (a tiny fern), lichen |
| Dead wood | Moss, mushrooms, seedlings on old logs |

Some of the published values to start from. Light runs from 1 (deep shade) to 9 (full sun), damp from 1 (parched) to 12 (always under water), and richness from 1 (very poor) to 9 (very rich). Garden plants that aren't in the British table, such as lavender and allium, are placed by judgement, and so are the tolerances, because the table gives only best values.

| Plant | Light | Damp | Richness |
|---|---|---|---|
| Stonecrop | 8 | 2 | 1 |
| Thyme | 8 | 4 | 2 |
| Wall-rue | 7 | 3 | 2 |
| Daisy | 8 | 5 | 4 |
| Poppy | 7 | 5 | 6 |
| Buttercup | 7 | 6 | 4 |
| Cow parsley | 6 | 5 | 7 |
| Bluebell | 5 | 5 | 6 |
| Male fern | 5 | 6 | 5 |
| Ivy | 4 | 5 | 6 |
| Soft rush | 7 | 7 | 4 |
| Marsh marigold | 7 | 9 | 4 |
| Yellow iris | 7 | 9 | 6 |
| Reed | 7 | 10 | 6 |
| White water lily | 7 | 11 | 4 |
| Waterweed | 7 | 12 | 6 |

Water plants already sort themselves by depth. Real reeds and the like stop at about 1 m and floating leaves at [about 3 m](https://www.fao.org/4/ac858e/AC858E03.htm); how far waterweed goes depends on light, so murky water will hold it back.

### How they grow

Each plant is a small structure that builds itself, as the trees do, from far fewer pieces. The turf is still single blades.

- **Built from repeated parts:** a joint, a leaf, a bud. Habit comes from a few numbers: rosette, tuft, single stem, branching stem, creeping runner, climber, floating pad. Side shoots and flower heads follow one published rule for [how flower stems branch](https://algorithmicbotany.org/papers/evol.science2007.html), which gives spikes, sprays and flat heads by changing two numbers: how soon the tip of a shoot turns into a flower, and how soon a side one does.
- **It pays for what it builds.** Leaves catch light, roots bring water and food, and the plant spends that on leaves, roots or flowers. In shade it stretches; in poor soil it makes more root; with little of anything it stays small.
- **Each part grows on a curve,** slowly, then fast, then to a stop at its final size. The [beta growth function](https://pmc.ncbi.nlm.nih.gov/articles/PMC4244967) does this with three numbers that mean something: final size, when it gets there, and when it's fastest.
- **It feels the world:** stems lean to the light, nod under their heads, bow when wet or brushed, and stand up again. How they right themselves follows [Bastien and others](https://pmc.ncbi.nlm.nih.gov/articles/PMC3545775): a stem curves by how far it points from where it wants to, and straightens by feeling its own bend.
- **In water, it moves with the water.** Every stem and leaf is a chain of joints. The water at each joint drags it along, its own buoyancy lifts it and its stiffness straightens it, which is the balance that [decides how water plants bend](https://dspace.mit.edu/handle/1721.1/79075). What the water gives, it loses, so plants calm it. Lily leaves float on stems that reach the root: they drift, tilt with the waves and go under when a stem is taut. One that stays drowned [lengthens its stem](https://link.springer.com/article/10.1007/BF00124772) until the leaf floats again. How stiff each kind is, is an estimate.
- **What you'll see at this size:** most plants are 2 to 20 pixels tall, so kinds differ by outline, habit, colour and movement. A leaf is one to three pixels, too small to have a shape of its own.

### From seed to soil

| Stage | What decides it |
|---|---|
| **Waiting** | Damp, warmth, light, and whether it's under leaves. Light through leaves is short of red, which tells [small seeds](https://pmc.ncbi.nlm.nih.gov/articles/PMC3555522) that something is already growing there. So when a tree falls or you clear a patch, the ground wakes up |
| **Sprouting** | The seed's own store. Large seeds are few and [survive hardship better](https://pmc.ncbi.nlm.nih.gov/articles/PMC2802905); small ones are many and mostly fail |
| **Growing** | Light, water, food and room |
| **Flowering** | Size and stored food, never a timer alone. Kinds are staggered, so something is usually in bloom |
| **Pollination** | Below. No pollen, no seed, though some kinds can pollinate themselves |
| **Seeding** | Seeds are real grains made from the plant's own matter, and they travel by how they're built: they drop, blow, float or are flung |
| **Ageing** | Short-lived kinds put everything into seed and die. Long-lived ones die back and come again from the root. Clumps spread from the edge and thin in the middle |
| **Dying** | Leaves pale, stems dry and lean, and what's left falls as litter |

**Pollination**
- **By insects:** a few bees and hoverflies, one or two pixels each, by day. They fly in the garden's own air and are pushed by your hand's breeze. A bee goes to a near flower with something in it, mostly keeps to one kind, and works a patch before moving on: bees followed in a field moved [about 15 to 21 cm](https://pmc.ncbi.nlm.nih.gov/articles/PMC6391023) from one flower head to the next. Pollen rubs off a little at each flower; one model has it at [about 6%](https://pmc.ncbi.nlm.nih.gov/articles/PMC2701764).
- **By wind:** grasses, reeds and pines let pollen go into the air. Your hand's breeze carries it, so brushing over a meadow helps it seed.
- **Children take after both parents:** height, colour and habit are the two averaged, plus a little chance. A drift of poppies changes shade over generations, and nobody chose it.

**Seeds in the wind** go about as far as height × wind ÷ how fast they fall, the simple form that [better models](https://collaborate.princeton.edu/en/publications/mechanistic-analytical-models-for-long-distance-seed-dispersal-by/) build on. Here they're real grains in moving air, so this is a check on the result and not a rule.

### Living together

- **Light:** the taller shades the shorter. Crowded plants thin themselves out as they grow, big ones at the expense of small ones, as in Deussen and others, [Realistic modeling and rendering of plant ecosystems](https://algorithmicbotany.org/papers/ecosys.sig98.pdf). The known relation between size and number is a check. Its [exact slope is disputed](https://www.frontiersin.org/articles/10.3389/ffgc.2020.00062/full), so nothing is forced to fit it.
- **Water and food:** neighbours draw from the same soil. Deep roots and shallow ones get in each other's way less.
- **Help:** moss keeps ground damp for seeds, trees shelter ferns, clover feeds the grass around it, reeds calm the water for lilies.
- **Room for others:** seedlings do worse close to a parent of their own kind, because of what lives in the soil there. This was shown for [black cherry](https://www.doi.org/10.1038/35005072), a relative of the garden's own cherry. It keeps one kind from taking over.
- **Climbers** such as ivy take hold of trunks, posts and stone. They're slow and light, and you can pull them off.
- **Who comes first:** bare ground goes to quick, short-lived plants, then grasses and lasting flowers, then shade plants once there are trees. That order isn't written anywhere; it should follow from the rules. If it doesn't, a rule is wrong.
- **Left out:** trees feeding each other through fungi. The idea is popular, but [a 2023 review](https://www.ualberta.ca/en/news/news-releases-and-statements/news-releases/2023/02-february/do-forest-trees-really-talk-through-underground-fungi.html) found the evidence thin, and other researchers disagree with it. Fungi here rot wood and help roots reach further, and that's all.

### Trees in the round of life

Trees follow the same rules as everything else here: they flower, set seed, compete, feed the soil and die. How each one does it comes from its own species.

| Tree | Flowers | What carries the pollen | Fruit and seed | How the seed travels |
|---|---|---|---|---|
| **Cherry** (after the Japanese mountain cherry) | Pink-white, as the leaves open. A flower lasts [7 to 14 days](https://extension.umd.edu/resource/short-life-cherry-blossoms-beauty-bloom) | Insects. It [can't pollinate itself](https://www.jstage.jst.go.jp/article/hortj/89/3/89_UTD-158/_html/-char/en), so it needs a second cherry | Small dark cherries, ripe [50 to 66 days](https://link.springer.com/doi/10.1007/s11284-007-0399-3) after flowering | Birds, [mostly within 300 m](https://kaken.nii.ac.jp/en/file/KAKENHI-PROJECT-25241026/25241026seika.pdf), and bears |
| **Japanese maple** | [Small, red and cream](https://en.wikipedia.org/wiki/Acer_palmatum), in little clusters | [Nearly always bees and hoverflies](https://koreascience.kr/article/JAKO201219069091057.page). Some trees are male first and some female first, so two of different types do best; in male-first trees 52 to 64% of seeds were sound, in the others 30 to 40% | Pairs of winged keys | They spin down at [about 1 m/s](https://arxiv.org/pdf/2010.12553) (measured on Norway maple), so wind takes them |
| **Japanese black pine** | Pollen cones at the foot of new shoots, seed cones above | Wind | Cones that take [just under two years](https://en.wikipedia.org/wiki/Pinus_thunbergii) and open in late winter | Winged seeds on the wind; the empty cones fall later |
| **Chinese juniper** | Tiny | Wind. [Most trees are either male or female](https://en.wikipedia.org/wiki/Juniperus_chinensis), so only some have berries | Blue-black berries with a pale bloom, ripe in about 18 months | [Birds](https://en.wikipedia.org/wiki/Juniper), which pass the seeds whole |
| **Chinese elm** | Tiny, in [early autumn](https://en.wikipedia.org/wiki/Ulmus_parvifolia) where other elms flower in spring | Wind, and [partly bees](https://koreascience.kr/article/JAKO201227933000828.page?lang=ko) | Small round papery wings, ripe within weeks | Wind |

- **The cherry changes most.** It blossoms on bare twigs, lets its petals go, turns green, fruits, colours and drops its leaves. At the garden's pace true blossom would be over in 10 to 20 seconds, so it's stretched to about two minutes in each nine-minute round. That's a choice for beauty, not a measurement.
- **No seasons, still.** Each tree keeps its own time, so not every cherry blossoms at once.
- **A tree flowers when it can afford to.** It saves up, and past a certain store it spends on flowers, then much more on fruit for those that were pollinated. This [published model](https://pmc.ncbi.nlm.nih.gov/articles/PMC5574799) gives good years and lean ones with nothing written in to make them happen. Flowers grow on real buds, so pruning decides where they are.
- **Fruit is matter.** Cherries, cones, keys and berries are made from the tree's own store. They hang on real twigs, weigh them down a little, shake loose in the wind and can be picked by hand.
- **Birds.** One or two, a few pixels each, come only when there's ripe fruit. They perch, the twig dips, they eat, and they drop the seed under a later perch. They leave if you come close. Nothing about how they move is recorded: a bird is a weight that beats its wings when it would sink. How fast they fly and how long they sit are estimates.
- **Children take after both parents:** height, angles, vigour and colour, with a little chance.
- **At this size** a flower, a berry or a winged seed is one pixel and a cone one or two.

### Forests

Plant trees close together and you should get a wood, not a row of garden trees. Today you don't: 22 young trees set 29 px apart all grew to about the same height, with low branches. Each tree already shades its neighbours. What's missing is what follows from it.

- **Crowding shapes a tree.** Trees in the open grow [squat, with big crowns and branches; in a wood they're spindlier, with slender branches](https://www.canr.msu.edu/fccp/Engagement-ORL/FCWG-Learning-Exchange-Series-Files/2020-21-FCWG-Files/MacFarlane%20and%20Kane%202017.pdf). So a shaded tree spends more on height and less on girth, and drops the low branches that no longer pay. Crowns also [grow into the gaps](https://hal.archives-ouvertes.fr/hal-01001484), so they fit round each other while the trunks stand unevenly.
- **Each kind bears shade differently.** One number for each, used as in [Synthetic Silviculture](https://wp.faculty.wmi.amu.edu.pl/papers/Makowski.etal-2019-Synthetic-Silviculture.pdf): light counts as something between its true value and full light. In that paper this number and how far seed travels are enough to give clumped or scattered woods, one kind taking over from another, and gaps that fill.
  - Black pine [needs light](https://link.springer.com/article/10.1007/s10310-009-0140-x). Its seedlings did best in a stand that was [half thinned](https://pmc.ncbi.nlm.nih.gov/articles/PMC5645441).
  - Juniper is taken from its relative, eastern redcedar: [a pioneer that doesn't bear shade, though some live for decades beneath other trees](https://research.fs.usda.gov/silvics/eastern-redcedar).
  - Japanese maple [grows under other trees](https://en.wikipedia.org/wiki/Acer_palmatum) in the wild. Seedlings of three maples in Japan, one a close relative, [survived well under a closed canopy](https://bioone.org/journals/Journal-of-Vegetation-Science/volume-19/issue-1/2007-8-18342/Comparative-demography-of-three-coexisting-Acer-species-in-gaps-and/10.3170/2007-8-18342.full).
  - Cherry and elm sit in between. That's an estimate.
- **Seedlings wait.** Maples can stand small in the shade for a long time, then shoot up when a tree falls or you clear one. That's how a gap closes.
- **Small seeds need bare ground.** Litter holds back [small seeds more than large ones](https://www.mdpi.com/1999-4907/13/5/644). So pine starts on sand and dug earth, and cherry can come up through leaves.
- **Thinning.** Crowded trees that fall behind stop growing, die standing, drop their twigs, lean and come down. The log feeds what follows. Trees you've pruned, wired or stripped are never lost this way.
- **Roots share the ground.** Neighbours draw on the same water and food. In the ground the shares go [more by size, where for light the taller takes nearly all](https://jacksonlab.stanford.edu/sites/g/files/sbiybj20871/files/media/file/ares97.pdf).
- **Their own kind.** In one large study seedlings did [worse under their own kind for one group of trees and better for another](https://ars.usda.gov/ARSUserFiles/30300500/Publications/Uploaded1272012/2017%20Science%20355%20181-184.pdf), depending on which fungi live with the roots. Maple, cherry, elm and juniper belong to the first group and pine to the second. So pines gather and the rest mix. A comparison of [43 forests round the world](https://par.nsf.gov/servlets/purl/10484401) points the same way, but [another study](https://par.nsf.gov/servlets/purl/10352575) found the opposite, so the effect is kept mild.
- **A forest floor.** Shade, litter and damp bring ferns, bluebell, anemone, sorrel, ivy and moss by the rules that are already there. Pine needles lie longer than cherry leaves.
- **It won't swallow the garden.** Few seedlings make it: they need a gap, the right ground and time. Water, thin soil, dry sand and rock stay open, and a seedling comes up with one pull. If no trees are left at all, wind and birds bring a seed now and then.

**Making it look good**
- **Depth.** Trees stand at one of three distances, a few steps nearer or further. Trunks can pass in front of each other and crowns overlap, where now every trunk needs its own ground. Light and shade use the distance too.
- **Uneven on purpose.** Bonsai growers who plant forests use [different heights, different gaps, nothing in a line, and one leading tree](https://bonsailearningcenter.com/forest-bonsai-yose-ue-designing-a-living-woodland/), with smaller ones behind. Uneven light and age should give most of this by itself. World generation uses it to choose where the first trees go.
- **Room to see.** High crowns, clear trunks, light coming through and open floor between. If it reads as a wall of leaves, it's wrong.
- **Shown first:** one kind close together, a mixed wood, a wood with a gap, and a lone tree, side by side. All must be recognisable as the trees there are now.

**What it may cost.** Forests need about 40 trees counting saplings; there's room for 24 now, and trees stop seeding at 14. In a trial of 90 seconds, 22 young trees added 0.5 ms a step over one tree. Old trees have far more wood, so that is measured again with a grown forest before the limit goes up.

**Estimates, not measurements:** the size at which each tree first flowers, how much fruit it bears, shade numbers for cherry and elm, and how fast crowded trees die. Trees here also grow far faster than the garden's own clock. Some of these papers sit behind a paywall or turn automatic readers away, and have only been read as summaries: the ones on cherry fruit, litter, black pine, spindly trees, wild maples and saving up to flower.

### Back to the soil

- **Food goes round.** Soil gains one new value: how rich it is. Plants take it up, litter gives it back, and the total is kept like everything else. Ground under an old tree becomes dark and fertile, and plants there show it.
- **How fast things rot** depends on what they are as well as damp and warmth: soft, rich leaves go quickly, tough woody ones slowly. Real models go by [how much lignin there is for each part of nitrogen](https://www.fs.usda.gov/pnw/pubs/journals/pnw_2008_adair001.pdf). Litter stays the thin layer it is now.
- **Wood is slower.** Across many studies, wood lying on the ground loses [about 6% of what's left each year at 10 °C](https://andrewsforest.oregonstate.edu/sites/default/files/lter/pubs/pdf/pub5121.pdf), and about 2.5 times that for every 10 °C warmer. So a log is half gone in some twelve years, which is a little under two hours here. In most of the studies thick pieces rot more slowly than thin ones, and dead wood still standing in the dry mostly lasts longer than wood on the ground.
- **Rot is alive.** Fungus gets into dead wood and spreads through it. Mushrooms come up where it has enough to eat and it's damp, as the fruit of something already there.
- **Fallen logs become gardens.** In one rainforest, moss covered logs [within 11 to 19 years](https://andrewsforest.oregonstate.edu/sites/default/files/lter/pubs/pdf/pub959.pdf). Seedlings do [best among the first thin mosses](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC8293789/) and worst under deep, old moss.
- **Soil makes layers:** worms and roots draw the dark part down, so digging shows rich earth on top and pale below.
- **The pond too:** what sinks turns to soft dark mud that lilies and reeds like.

### Growing old

Everything keeps a memory of its age and of what has happened to it, and shows it.

- **Bark:** a trunk grows from inside and its bark doesn't, so old bark is stretched until it splits. That's the published account ([Federl and Prusinkiewicz](https://algorithmicbotany.org/papers/fracture.iccs2004.pdf), and [Kratt and others](https://cs.purdue.edu/homes/bbenes/papers/Kratt15CGF.pdf), who tie the cracks to how fast the trunk thickens), and it gives texture only where wood has really thickened: smooth twigs, creased limbs, deep plates at the foot. Each kind splits in its own way: pine in thick plates, elm in furrows, juniper in peeling strips, cherry in bands round the stem, maple late and shallow. *Corrected while building:* a Chinese elm's bark [isn't furrowed](https://mdc.mo.gov/discover-nature/field-guide/elms); it comes off in scales and shows orange beneath, so that's what it does.
- **Old trees:** heavier limbs, rounder crowns, dead tips, hollows where a limb was lost, and cuts that close over with a rolled edge.
- **Stone:** a skin that darkens and takes on warm and grey tones, from water going in and out carrying minerals ([Dorsey and others](https://graphics.stanford.edu/~henrik/papers/sig99/)). Stains run down from where water drips. Fresh breaks stay pale for a long time, so you can see what's new.
- **Rounded stone:** a corner is open to the weather on more sides than a face, so it wears first. A few grains come loose and become sand, by real transfer. This is wear on single stones. The land itself doesn't move.
- **Lichen:** round, slow patches on stone, bark and old wood, which meet and stop. Most kinds like bright shade and damp, and [strong direct sun holds them back](https://perso.liris.cnrs.fr/egalin/Articles/2004-lichen.pdf), so they favour the side away from the sun. They spread by a [published growth model](https://diglib.eg.org/items/732a1ca8-c220-497a-9a91-dbbdee3ea643/full) driven by light and damp. The real thing adds [about 0.7 mm a year or less](https://nora.nerc.ac.uk/id/eprint/10285/1/BRADWELL_2010_nora.pdf), far too slow to see here, so it's sped up.
- **Bare logs:** they go silver, crack along the grain and gather moss. They stay sound.

**Your trees are safe.** A tree you've pruned, wired or stripped doesn't die of age. It just gets better looking.

### Time

Soil already runs at sixteen hours a second, which makes a year about nine minutes. Short-lived flowers would live that long, lasting ones an hour or so, and trees far longer than one sitting. Ageing is therefore something you see across visits, and it needs saved gardens (step 8) to be worth it.

**Pace** has three settings: still, slow (the default) and faster. It changes life and ageing only, never how things fall or flow.

### World generation

A new garden comes from a seed, and is composed, not random.

- **It starts from seed.** Only the land is laid out: rock, soil, water, a few stones and a log. Seeds lie where they fell, and everything that grows does so while you watch. (For a while gardens opened already grown; that was dropped.)
- **Composed.** One tree is meant to lead, with stones at its foot, about a third of the way across and never in the middle. The land rises behind it to one side, something smaller answers it from the other, and there's open water, sand or meadow between. Stones come in groups of different sizes, unevenly spaced. The open part matters as much as what's in it: a [study of Ryoan-ji](https://www.nature.com/articles/419359a) found that its empty space is itself laid out, in line with where you view it from. (Read as a summary only. The proportions here are choices made by eye, not taken from it.)
- **Six gardens and an empty plot,** for now: pond and water meadow, forest ravine, limestone gorge, sandstone canyon, hot springs and the dry stone garden. Each can face either way. They're chosen from a list in the bar.
- **Springs are real water.** A stream rises from a cleft and drains away down another, as streams do on limestone, and only its weight moves it. Dam it and it backs up, and once its mouth is under water no more comes.
- **It makes places as well as shapes:** sun and shade, dry and damp, shallow and deep, stone and rich earth, so every kind of plant has somewhere to be.

### Biomes

Of the ten drafted, you chose **2, 5, 7, 9 and 10** to start with. Their land, rock, soil, water, trees and plants are built. The other five are still drafts. The aim: many more kinds of land, each with its own rock, soil, water and plants, using nearly the full height of the window. Ground that is only filler, now about 40% of the view, gets replaced by caves, seams, burrows, springs and layers worth looking at.

- **Caves are hollows, not holes.** Behind them the rock goes on, darker the further a spot is from open sky.
- **Trees need soil to start in,** so on sand each tree's seed lies in a shallow pocket of earth. Soil far above water starts at field capacity, the water it holds once it has drained (10 to 33 kPa of suction; 22 is used), instead of drier than real ground gets.

A biome is **data**: rock and soil layers, the shape of the land, water, how warm and damp it is, which seeds lie there, and which homes it has for animals. Every one starts from seed.

| Biome | High | Middle | Low | Water | Trees and plants |
|---|---|---|---|---|---|
| **1 Chalk downs** | Beech clump on a crest | Steep thin turf, chalk showing | Dry valley, deeper soil | A pond that comes and goes with the wet | Beech, hawthorn, juniper; orchids, horseshoe vetch, thyme |
| **2 Pond and water meadow** | Sandy bank | Spring line where sand meets clay | Pond, reeds, wet meadow | Springs, a slow rill, still water | Alder, birch; reedmace, water lily, marsh marigold |
| **3 Rock pools** | Cliff top with turf | Pools at every height | Kelp and shingle, a stack with an arch | Tide and small waves | Leaning pine; thrift, samphire, wracks, kelp, pink coralline |
| **4 Steppe** | Grass over deep black earth | Loess cliff with nest holes and old burrows | Shallow lake that shrinks in the sun | Rare; the cliff slumps if soaked | Dwarf almond, elm; feather grass, tulip, adonis, wormwood |
| **5 Forest ravine** | Tall wood on both rims | Ferny slopes, boulders, a fallen trunk across | Shady stream | A thin fall into the stream | Beech, hornbeam, larch, maple; ferns, bluebell, moss |
| **6 Moor and bog** | Granite tor | Heather slope | Bog of hummocks and pools | Brown water held by peat | Birch, rowan; bog moss, cotton grass, sundew, heather |
| **7 Limestone gorge** | Pavement split by deep shady cracks | Cave, cliffs | Blue pools | A pulsing spring; terraces that build themselves | Leaning elm, pine; hart's-tongue, herb robert, maidenhair |
| **8 Mountain** | Bare peak and scree | Tarn, dwarf pine, cushion plants | Meadow, then larch and spruce-like wood | Falls from the tarn, a stream down the slope | Mountain pine, larch; gentian, saxifrage, edelweiss |
| **9 Sandstone canyon** | Dry rim | Ledges | Shady floor with a pool | Water seeping out above a clay seam | Juniper, elm; hanging ferns, dry grasses |
| **10 Hot springs** | Dark column cliff | Steaming terraces | Black sand | Warm water that steams by itself | Black pine, maple; moss, ferns |

The dry stone garden stays, in the same style. There's a sheet of drawn sketches of all ten; they show layout, not how the game will look.

**Where it comes from**
- *Height sorts life.* On a shore, how long each level spends in air sets what lives there, in [clear bands](https://marinespecies.org/traits/wiki/Rocky_shore_habitat). Mountains do the same with cold ([belts by height](https://en.wikipedia.org/wiki/Altitudinal_zonation)). Both come from the light, damp and warmth each spot already has, plus a new one: time under water.
- *Steppe.* Loess is porous and stands in [remarkably stable vertical walls, yet falls apart when wet](https://www.fao.org/4/y1899e/y1899e11.htm). Black earth lies over it, with old burrows filled in as dark patches.
- *Bog.* At a [raised bog in Wales](https://pure.royalholloway.ac.uk/files/25883909/Baird_Milner_et_al_Journal_of_Ecology_Postprint.pdf), water moves through peat anywhere between as fast as through coarse sand and as slowly as through silt, changing more than tenfold within 1 to 5 m. Dry peat there weighed under 100 kg a cubic metre. Hummocks stand 5 to 60 cm above the hollows.
- *Limestone.* The floors of deep cracks have [light, damp and warmth close to a wood's](https://www.burrengeopark.ie/wp-content/uploads/2014/08/Some_MicroHabitats_of_the_Burren_Their_MicroEnviro.pdf), so woodland ferns live in open rock.
- *Terraces.* At Plitvice, tufa grows on mossy falls [about 5.6 to 13.5 mm a year](https://np-plitvicka-jezera.hr/en/natural-and-cultural-heritage/natural-heritage/tufa/) and dams its own lakes.
- *Scale.* Chinese landscape painting has [three distances](https://en.wikipedia.org/wiki/Guo_Xi): looking up at a peak, through layers, and out over a plain. Each biome leads with one. Small trees on high ledges make a cliff look taller (my own inference).

### New materials

Built: all but bog moss (so far only a plant) and salt water. The rocks break along their own beds and joints, and loose blocks of them can be poured. Of what the table says of peat, it doesn't swell yet, and the brown is a fixed colour of that garden's water. Granite doesn't round off yet.

| Material | What it does that's new | Numbers |
|---|---|---|
| **Clay** | Holds water up: pond beds, spring lines. Slippery wet, hard dry | Water passes at .2 cm an hour¹ |
| **Loess** | Stands in cliffs dry, slumps when soaked | Silt loam: .45 cm an hour¹ |
| **Black earth** | Rich; plants grow best in it | Loam: 1 cm an hour¹, estimate for the rest |
| **Peat** | Light and spongy, swells, browns the water | .36 to 360 cm an hour, under 100 kg/m³ dry² |
| **Pebbles** | Round, so they roll, clack and heap low | Estimate |
| **Chalk** | Soft, drinks water, marks what it rubs; flints inside | Estimate |
| **Limestone** | Breaks in blocks along its joints; cracks and caves | Estimate |
| **Sandstone** | Crumbles back to sand; water seeps through | Estimate |
| **Granite** | Hard, speckled, wears into round boulders | Estimate |
| **Slate** | Splits into thin plates that slide as scree | Estimate |
| **Basalt** | Columns; black sand from it | Estimate |
| **Tufa** | Grows where limy water splashes on moss | 5.6 to 13.5 mm a year, sped up |
| **Bog moss** | Living sponge that builds hummocks | Estimate |
| **Salt water** | Salt carried in water like silt; keeps most land plants away | Sea water is about 3.5% salt |

¹ [Table after Carsel and Parrish, 1988](https://vom.readthedocs.io/en/latest/soildata.html). ² The Welsh bog above. Estimates that couldn't be looked up are still judged.

Ink paintings looked at: [Sesson](https://www.metmuseum.org/art/collection/search/53230), [Xia Gui](https://www.metmuseum.org/art/collection/search/36005), [Ma Yuan](https://www.metmuseum.org/art/collection/search/44638), [Hongren](https://www.metmuseum.org/art/collection/search/40020), [Dragon Pine, after Hongren](https://www.metmuseum.org/art/collection/search/49127), [Qu Ding](https://www.metmuseum.org/art/collection/search/39915), [Ni Zan](https://www.metmuseum.org/art/collection/search/41154), [Fan Kuan](https://en.wikipedia.org/wiki/Fan_Kuan). How to paint such rock by computer: [Way and Shih](https://diglib.eg.org/handle/10.2312/8856). What the strokes are called: [JAANUS](https://projects.mcah.columbia.edu/jaanus/node/1085).

Light, damp and food for the plants of the last five biomes: [Hill and others, 1999](https://shipunov.depo.msu.ru/shipunov/school/books/hill1999_ellenberg.pdf) and [Karrer and others, 2024](https://statedv.boku.ac.at/zeigerwerte/Karrer-al-2024-Oekologische-Zeigerwerte-der-Gefaesspflanzen-Oesterreichs.pdf). How well their trees bear shade: [Niinemets and Valladares, 2006](https://esapubs.org/archive/mono/M076/020/appendix-A.htm). The pull of peat's pores: [Groundwater in peat](https://books.gw-project.org/groundwater-in-peat-and-peatlands/chapter/box-4/). Wracks: [MarLIN](https://www.marlin.ac.uk/assets/pdf/habitats/marlin_habitat_322_2019-03-12.pdf).

Clay, black earth, peat, pebbles, and blocks of each rock can also be picked up from the bar.

### New trees and plants

Built: alder, silver birch, beech, hornbeam and larch, and 18 wild plants.

| Tree | Shade it bears¹ | Seed falls at² | What sets it apart here |
|---|---|---|---|
| Beech | 4.56 | 15.4 m/s: it just drops | Smooth silver bark, dense crown, copper in autumn |
| Hornbeam | 3.97 | 1.23 m/s | Many rising branches, yellow in autumn |
| Alder | 2.71 | 2.77 m/s | Dark bark, purple catkins, woody little cones, leaves fall green |
| Silver birch | 2.03 | .40 m/s | White bark with dark cracks, hanging twigs, gold in autumn |
| Larch | 1.46 | 1.00 m/s | Level tiers; a conifer that turns gold and drops its needles |

¹ From 1 to 5, [Niinemets and Valladares, 2006](https://esapubs.org/archive/mono/M076/020/appendix-A.htm). ² [Heydel, 2016](https://publikationen.ub.uni-frankfurt.de/files/41620/Dissertation_Felix-Heydel.pdf). When they flower and ripen is from general descriptions; their growth, litter and bark numbers are judged by eye.

- **Winter rest.** Trees that lose their leaves stop growing until spring and live on what's stored in their wood, which is enough to put out the whole crown again. Before, they spent it on new wood and stayed bare.
- **Water from rock.** Cracked rock [holds up to 27% of a year's rain](https://pmc.ncbi.nlm.nih.gov/articles/PMC5856562) at one site in California, and trees live on it through droughts. Soil lying on rock, and roots that reach it, now draw on that, so woods on ledges keep growing with the weather off. How fast is judged.
- **Wild plants** use Ellenberg's values, as before: meadowsweet, ragged robin, water forget-me-not, great horsetail, pendulous sedge, foxglove, ramsons, primrose, columbine, hart's-tongue, maidenhair spleenwort, maidenhair fern, herb robert, rock-rose, harebell, field wormwood, crested hair-grass and blue moor grass.

The rest is a draft:

- **Trees**, all used for bonsai: beech, hornbeam, larch, silver birch, alder, mountain pine, hawthorn, rowan. Each needs its own growth values, leaf, flower, fruit and bark. They come with the biome that needs them.
- **Plants**, about 25: those named in the table. They join the one wild seed, so what comes up still depends on the spot.

### Moving water

- **Warm water** cools from its surface, mostly by drying, and warms the water round it. Vapour it gives off that the air can't hold turns to steam: real water, that rises, goes with the wind, creeps along cave roofs and dries again. How much vapour air holds is from the Magnus formula; how fast it cools is judged.
- **Tufa grows** where water splashes on it, at .15 to .36 px a game year, as at Plitvice. Still water leaves none.
- **Tipping bamboo** ([shishi-odoshi](https://en.wikipedia.org/wiki/Shishi-odoshi)) stands over a hollowed rock at the edge of the dry garden. A pipe fills it, it goes over all at once, empties, and falls back on its stone, every 9 or 10 seconds. Nothing times it. The whole weight of the water inside presses on the tube, its tail is the heavier end, and it hangs a little below its middle, which is what makes it go over at once. The flow (6 px a second) is judged, for a calm beat. So is how little bamboo soaks up: three tenths of what wood does.
- **A water wheel** stands under the first fall in the forest ravine and turns about 16 times a minute, only from what falls on its buckets.
- **Both can be played with.** A nudge tips or turns them, and a hard pull takes them off their posts, after which they're loose wood like any other. Pull out the bamboo pipe and its spring comes up through the ground. Moss grows on the wheel, and here and there on the bamboo.

The rest is a draft:

- **Springs and falls** at any height: threads, curtains, steps. The stream garden's spring already does this.
- **Tide** on the shore, about two a game day, filling pools at different heights, with small waves.
- **Seeps:** water sinks through sand or sandstone, meets clay and comes out along the cliff.
- **Terraces** that grow where water splashes, and so slowly move the falls.
- **A pulsing spring:** a hidden chamber fills, spills over a bend and empties. Real ones run [every 10 minutes to every 8 hours](https://doi.org/10.4311/2020ES0119), and only if water arrives neither too slowly nor too fast. *Tried:* the game's water flows over a bend but doesn't pull itself through, as it has no suction. The level stopped at the bend's lip, so this needs an addition to the water first.

### Animals (a draft of the system, not of the animals)

A [2025 count](https://montana.edu/alindsey/Harvey%20etal%202025%20PNAS.pdf) found 608 kinds of animal known to shape land and rivers. So animals here change the garden, by the same rules as everything else.

- **An animal is one data entry:** its body (speck, walker, burrower, swimmer, flyer, or one that stays put), what it senses, eats and needs, where it lives, and how it moves.
- **It acts only through a few shared actions,** all of which go through the gatekeeper for matter: take a pixel and put it down, eat part of a plant, carry a seed or pollen, push on air or water, put weight on something. No animal gets private rules.
- **It senses the real world:** light, damp, warmth, sound of splashes, and scent trails left on the grid.
- **Numbers follow food and homes.** Too few and more arrive from outside; too many and they go hungry. They can never strip a garden bare.
- **Land provides homes:** cliff holes, cracks, pools, hollow logs, soft soil. The world generator lists them.
- **Bees and birds move into it first,** which shows whether the system fits.

| Animal | What it changes | Biome |
|---|---|---|
| Worms | Mix soil and bury stones, [.21 to .96 cm a year](https://knowledge.lancashire.ac.uk/id/eprint/11790/1/Butt%20et%20al%20DARWIN%20FLINTS%20Revised%20Text%20for%20CLoK.pdf) in one field study | Any soil |
| Ants | Dig nests, carry seeds, follow [scent trails](https://arxiv.org/pdf/1508.06816.pdf) | Downs, steppe, forest |
| Butterflies, dragonflies | Pollinate; hunt over water | Meadow, downs, bog |
| Snails, limpets, crabs | Graze moss and weed, turn pebbles | Pools, gorge |
| Small fish, frogs | Ripples, eat weed and insects | Ponds, tarn |
| Moles, marmots | Burrows and mounds, new bare soil for seeds | Meadow, steppe |
| Sand martins, dipper | Nest in cliffs, fish the stream | Steppe, ravine |

### What it may cost

Life changes slowly, so each plant can take its turn every second or so, and the work is spread evenly over the steps. The target is **1 ms a step** for all of it, with room for about 600 plants besides grass. Plants that aren't moving cost nothing to hold up.

## Extendible by design

Everything new should be an added file, not an edit to existing code. Seven places to plug in:

| To add | You write | Example later additions |
|---|---|---|
| **A material** | One entry of properties: density, friction, stickiness, thickness, strength, heat, what it melts or burns into | Clay, snow, metal, honey, acid |
| **A slow process** | A small file: what it reads, how often it runs, which transfers it requests | Lichen, worms, seasons |
| **A tool** | A small file: what the hand does while pressed | Watering can, shears, wind chime |
| **A plant** | A growth recipe built from the same joints and grains | Vines, heather, kelp |
| **An animal** | One entry: body, senses, needs, home, and which shared actions it uses | Worms, ants, fish, crabs |
| **A biome** | One entry: layers, shape, water, climate, seeds, homes | Dunes, bamboo grove |
| **A look or sound** | A layer that reads the world's state | Heat haze, night, rain sounds |

And beside Zen, **a new game** is a new folder that uses the shared shell.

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
- **640 × 400 world,** 1 screen pixel each by default in Discord, and as large as fits on the web page, resizing in whole steps.
- **Mood:** quiet and refined. Soft light, muted natural colours, gentle contrast.
- **Starting gardens:** a valley with a pond, a dry sand-and-stone garden, a stream, an empty plot. Yours is saved on your PC.
- **Sound** is off by default, and made from what's happening: trickles, drips, pouring sand, leaves.
- **Reduced motion** turns off window sloshing, flicker and the garden's own wind. Physics carries on.
- **Pausing:** clicking elsewhere, minimising, switching apps or closing freezes everything. The first click back only wakes it. Closing stops the thread.

## Code layout

```
core/                      C source, compiled by the new repo's CI
  ledger  grains  liquid  soak  damp  solids  crack  plants  hand  air  sun  stream  age
  box2d/                   unmodified Box2D 3, plus a small platform file
plugin/minigames/          the only folder VoiceCaptions copies
  index.tsx  styles.css    plugin definition; CSS prefix mgames-
  shell/                   window, toolbar, pause, settings, saving
  games/zen/
    materials/  processes/  tools/  life/  layers/  worlds/
    render/                drawing, in the background thread
    generated/             packed core and thread code
    LICENSES/              Box2D
```

CI rebuilds `generated/` and fails if it doesn't match the source, so the compiled part can always be checked.

## Checklist

Each stage ends with the web page updated, a test build for Vesktop, screenshots and timings.

### 1. Matter in motion
- [x] Core, books that count every pixel, water, grains, Box2D solids, and all of them pushing on each other
- [x] Hand, pouring, removing
- [x] A click lands exactly where you press, also when a frame runs late. It could land short of it after a quick move
- [x] Beam and Post taken out of the toolbar again: they weren't useful. Wood comes from trees
- [x] Nothing sticks where it lands any more: fallen and pruned wood lies, leans and rolls
- [x] A world four times the size, with pixels half as wide, and faster water, soil and drawing to pay for it
- [x] Everything on one pixel grid
- [x] Scroll to change the size; what you carry keeps its shape
- [x] Grains land and pile by collision, friction and cohesion
- [x] Water and floating things come to rest without flickering
- [x] Web page that updates with every push
- [x] Tried in Vesktop itself: good enough for now, and the game comes first
  - [x] Test build made (29 December 2026: this plugin at `c476f96`, Vencord 1.15.23)
  - [x] Starts in Vesktop 1.7.3 on Linux, on the login page with software drawing: the background thread and compiled core run, water pours, Discord's own thread stays at 60 fps, and closing leaves nothing behind

### 2. Soaking
- [x] Ground holds water in its pores; it drains, wicks and finds a water table
- [x] Wet ground weighs more
- [x] Damp ground stands steeper, and soaked soil turns to soft mud
- [x] Seepage through banks, dripping out of the other side
- [x] Fast water clouds with soil, and clears as it settles
- [x] Moisture passes between surfaces and the air until they balance
- [x] Water moves through ground by Richards' equation with measured numbers for sand and loam: a dark wet edge you can watch sink, slow in dirt and quick in sand
- [x] Mud holds together: it comes up in blobs, flies in one piece, splats, slumps by its measured strength, drips and leaves smears
- [x] Mud, second pass:
  - [x] A handful is soft: it flows round what's in the way, takes its shape again, and never jams the hand
  - [x] Mud sticks to the side of things only while it can carry its own weight; the rest comes away
  - [x] Holes in the ground close up: only a small ledge can hang, and soil no longer bridges a gap
  - [x] Solids settle into mud until its strength and their buoyancy carry them, push up a rim, and lift out again
  - [x] Churned mud creeps down to a low mound; ground that hasn't been disturbed is stronger
  - [x] What falls on a branch goes past it, not only leaves and water
  - [x] Nothing stays in the air: a clump takes loose grains in its way along, slides down what it hits at the side, and soil wakes when a branch or root under it goes
- [x] Dragging, second pass: what you hold keeps to the pointer's path in a straight line and hardly lags; ground in the way passes round it and closes in behind, for handfuls, stones and logs alike; dug ground is loose and slumps evenly
- [x] ~~Mud cracks as it dries~~: made, then taken out, as it wasn't satisfying. Mud dries back to plain soil
- [x] Water soaks in about four times faster: a second here is sixteen hours
- [x] Damp air gives moisture back to open water, so wet ground can dry out
- [x] Wood soaks up water, gets heavier and floats lower, and dries out again

### 2b. Things that break
- [x] Stone, wood and bedrock are real pixels held together by bonds, instead of blocks with a picture on
- [x] Knocks crack them: the energy of the blow is spent along the weakest way through, and damage adds up
- [x] Things have insides: tilted beds and joints in bedrock, veins and crystals in stone, fibres in wood, layers and clods in soil. Cracks follow them, and they're the same layers you see
- [x] Pieces and chips that come off are real matter with their own weight; nothing is lost
- [x] Wood splits along its grain more easily than across, and snaps with a ragged end
- [x] Fixed rock can be dragged: it resists, cracks open, then a piece comes away
- [x] Heavy things are slower to drag
- [x] Stone follows the size setting; Remove wears things away a few pixels at a time
- [x] Damp or rotten wood is weaker; stone and rock slowly weather along cracks that stay wet

### 3. Growing and tending
- [x] Seeds that need damp soil and light to sprout
- [x] Grass and moss that spread where it's damp, drink from the soil and wilt without it
- [x] A close, full layer of turf and moss over the soil, with only a few taller blades
- [x] Fields of wild flowers that seed themselves: daisy, poppy, lavender, cow parsley, bluebell, buttercup and allium so far
- [x] Trees generated from parameters, growing segment by segment, no two alike: species really grown as bonsai, so far Japanese maple, Japanese black pine, juniper, Chinese elm and cherry blossom
- [x] Trees that grow as real ones do: every bud competes for light, shaded branches are shed, and shoots, leaves and trunk all start small and thicken
- [x] Small, refined trees and flowers, in the proportions of bonsai
- [x] Shears: click to cut, drag to trim. Pruning works as it does for bonsai: a cut wakes the buds behind it, growth goes to what's left, new wood starts thin, repeated trimming gives finer twigs and smaller leaves, and more than a third off sets a tree back. Pines and junipers don't bud on bare wood
- [x] Suggested cuts that the shears snap to, worked out from the usual bonsai guidelines
- [x] Suggested cuts are see-through white circles on the pixel grid, and the shears glide on to them and hold; the one they catch on turns solid white
- [x] What falls on a tree goes past its branches to the ground: water, leaves, petals and cuttings no longer lodge in the crown
- [x] ~~Roots show only as a soft tint in the soil~~: replaced by the woody roots below
- [x] Wiring: drag a branch to bend it; copper wire holds it while it sets, and it grows on in its new shape. Thin wood bends further than thick
- [x] Deadwood: strip a branch, and it stays as bare, silver wood (jin)
- [x] Suggested branches to strip, as the shears have for cutting: the thin top of a tall tree or one of two leaders, low branches, and the weaker of two at one height. Up to three on pines and junipers, whose deadwood lasts; one on other trees
- [x] Trees about 75% taller and thicker, with around three times the wood and leaves. Leaves and bark are shaded by the light that reaches them, so pads of foliage, gaps and limbs can be told apart
- [x] Thirsty trees grow more and deeper roots, in threads; what they breathe out comes back as dew
- [x] A big limb that's cut falls on its own, and the tree goes on standing
- [x] Depth: trees grow in three dimensions, with branches towards you and away from you
- [x] Roots that drink and hold soil together
- [x] Woody roots: a flare at the foot of the trunk instead of a flat base, bare roots that follow the slope and dip in and out of it, and faint ones fanning out underground
- [x] Digging or washing soil away bares the roots, and the tree goes on standing on them while enough hold
- [x] A bare stump goes on trying to sprout until it gets light
- [x] Harvesting by click and drag; pruning, after which a tree buds again
- [x] Trees bend, snap and fall, and spring back to exactly where they were if nothing broke
- [x] The rake was taken out again: it wasn't needed
- [x] Gravel as a material to pour
- [x] Turning a piece in your hand: scroll while you carry it, 15 degrees a notch
- [x] Everything dead turns back into soil in the end: leaves, straw, petals, twigs and fallen branches, with the total mass unchanged. Beams and posts stay sound
- [x] Fallen leaves stay a thin layer on the grass: thick litter packs down and rots faster the deeper it is, and most of it returns to the air, so it doesn't raise mounds
- [x] Small branches rot quickly and thick ones become logs; moss and little mushrooms grow on them
- [x] Trees make their own seeds, which fall and come up as the same kind where there's room
- [x] Ferns and water plants: reeds at the edge, lilies whose pads ride on the surface, and waterweed in the deep
- [x] A tree that can't get back to where it stood keeps growing in its new shape

### 4. Air and weather
- [x] Weather (clouds, humidity and rain) is off to start with, and has a switch on the toolbar. It adds little for what it costs
  - [x] Without it, all the sky's water is one amount. What dries off the garden goes there, and what's too much runs back into the pond
  - [x] Switching it off lets the clouds fade over several seconds; switching it on lets new ones form. No water is lost either way
  - [x] The hand's breeze works either way
- [x] Mist is drawn on nights without clouds too
- [x] Moving air, stirred by the hand: it flows round the ground, water and solids, is slowed by leaves, and dies away. It sways trees, grass and flowers and ripples water
- [x] Leaves and petals fly along with that wind: shaken loose, carried as they fall, and swept from the ground by gusts
- [x] The hand's wind follows close behind the cursor: a breeze from a slow hand, a gust from a fast one. It rustles what it passes and is gone a moment later, and it hardly stirs the air itself, so clouds and mist are left in peace
- [x] Every branch moves by itself: jointed pieces with weight, stiffness from the load they grew to carry, the wind where they are, and knocks from falling water. Wood thickens as it's loaded, so growing branches don't droop; take weight off and they spring up
- [x] Wind of its own: soft breezes and gusts that come and go, die down and turn round. Branches, grass, reeds, ripples, petals, bees and pollen all feel it
  - A [light breeze](https://en.wikipedia.org/wiki/Beaufort_scale) at most, 1.6 to 3.3 m/s, where leaves rustle and small wavelets form
  - Slower near the ground by the [logarithmic profile](https://en.wikipedia.org/wiki/Log_wind_profile), for 2 cm of roughness over grass and 0.2 mm over water, so it runs faster just above the pond
  - It follows the hills, speeds up over their tops, and is weaker behind trees and banks and under ledges. Gusts travel with the wind, so you see them cross
  - It's laid over the garden, not solved for, so it costs next to nothing. How long breezes last, how gusts are spaced and how much shelter trees give are estimates
  - Off for anyone whose system asks for reduced motion
- [ ] Air pushed by falling and moving solids
- [ ] Falling things slowed by the air

**The sun**
- [x] A switch for day and night. Off, the sun glides to the middle of the morning and stays
- [x] A sun that crosses the sky as it does in late spring at 35° north, with soft dawn, dusk and night
- [ ] To agree: how long a day and a night take (now eight minutes, and just under two), and the sky's colours
- [x] Shadows from everything: ground, stone, wood, leaves, floating things, and dimming under water
- [x] Light from the whole sky, so shade is soft
- [x] Sunlight warms and dries what it falls on, and shade stays damp
- [x] Thirsty trees let fine roots die back in dry soil and grow new ones where it's wetter
- [ ] To decide: drag the sun with the hand to where you want it

**Trees and the sun**
- [x] Light with a direction, averaged over a day, blocked by ground, stone, wood and other trees
- [x] New shoots turn towards it, by an amount set for each kind; old wood doesn't
- [x] Growing round obstacles and away from neighbours, and into gaps when they open
- [x] Shoot tips that knock against a neighbour stop growing
- [x] Limits that keep each kind recognisable, checked with one picture of all kinds in four places
- [x] Prune and Strip suggestions still make sense on leaning trees
- [x] Grass, moss and flowers use the same light
- [x] Leaves make almost as much of half the light as of all of it, and nothing at night
- [x] Crowns that round off with age instead of stopping flat at one height
- [ ] To agree: how strongly each kind leans to the light, and how rounded old crowns get

**Air and water cycle**
- [x] Warmth and vapour carried by the air, instead of one shared amount for the whole world
- [x] Vapour from open water, soil and leaves; dew and mist where air is cooled
- [x] Rising warm air, cooling with height, with a lid of warmer air above
- [x] The total of water in ground, pond, plants and sky checked in the tests that already run
- [x] A light drift of air through the garden. Out of sight, what's damper than the country's air rains out, and comes back into the pond
- [x] A pond that hardly notices day and night, and ground that cools under an open sky
- [ ] To agree: how misty the nights are, and how the mist is drawn (a placeholder for now)

**Clouds**
- [x] Cloud that forms, rises, mixes and fades by the steps above, in the garden's own air and from the garden's own water
- [x] Sky that goes on past the window's edges, and joins up out of sight
- [x] Flat bases, bulging tops and ragged edges, with fair-weather cloud and mist from the same rules
- [x] Shaded by the sun, and casting soft shadows on the garden, which cool the ground and slow its drying
- [x] Clouds on their own first, away from the garden: fair-weather cloud, grey layer, rain cloud and mist, all from the same rules (`mockup/clouds`)
- [ ] Screenshots beside photographs, for you to approve (fourth set shown: lit by the garden's sun at any hour, with brighter undersides)
- [x] Shapes other than heaps, in the study: high streaks, rows, flat sheet, lenses and breaking waves, each from its own cause
  - Streaks: crystals form in the head and trail behind it ([Heymsfield and others](https://uhra.herts.ac.uk/id/eprint/5929/2/amsmonographs_d_16_0010_2E1.pdf)). They fall at about 0.75 m/s, as [newer measurements are about twice the old ones](https://arm.gov/research/highlights/683)
  - Lenses: waves are 2π × wind ÷ bobbing rate apart ([Stull, 17.7](https://geo.libretexts.org/Bookshelves/Meteorology_and_Climate_Science/Practical_Meteorology_(Stull)/17%3A_Regional_Winds/17.7%3A_Mountain_Waves)). In the first test that gave 121 px, and the study's came out about 120 px apart
  - Breaking waves are usually 6 to 11 times as long as the layer between the winds is thick ([Smyth and Moum](https://tos.org/oceanography/assets/docs/25-2_smyth.pdf))
  - High air is colder than this small sky makes it, so it holds little water: condensing there gives off little heat. Without that, everything high up turns into mushrooms
  - Side by side with photographs: streaks, lenses and breaking waves are close. Rows are the weakest, as people know them from below and the garden is seen from the side
  - In the garden, which kinds appear should follow from the day's layers of air: how damp, how stable and how windy each is
  - The study draws up to 700,000 crystals. The garden needs a far cheaper way, such as a few hundred strands
- [x] Weather that drifts slowly: how damp the air is, how high the lid lies, how strongly air rises, and the wind up there. Clear spells and small clouds, some a little taller, follow from it, and nights clear up and bring mist by the ground
- [x] The country's sky keeps its own count of water. What the garden's clouds take comes from there, and too much runs back into the pond
- [x] Drawn by the graphics card, a new picture of the sky 20 times a second, a third of the work in each frame
- [x] Made much smaller, with mostly clear sky between them. Clouds are there for flavour and movement: the garden comes first, and this isn't a cloud simulator
- [x] No more clouds cut off along a straight line: undersides now fade by how much cloud is there, instead of being trimmed at a height
- [ ] To agree: how many clouds there are, and how dark their shadows are
- [x] Calmer: the sky runs on its own slow time, so clouds keep their shape as they drift, and grow and fade gently
- [x] Flat sheets and rows of small clouds, higher up than the puffy ones. Only damp air drifts in, never cloud. The layer loses heat to the clear sky, which condenses it into a thin sheet; waves passing along it lift and lower the air, so cloud forms on each crest and clears in each trough
- [x] Streaks, lenses and breaking waves, small and high up, from the same damp layer. Steady air like this makes few puffy clouds, so the sky stays uncluttered
  - Streaks: crystals grow in small heads of cloud and fall into slower wind, and dry air takes them back. The water leaves the head and returns to the air. 90 strands follow the crystals, not each crystal
  - Lenses: the wind bobs up and down behind the garden's highest hill. The lenses stand still while the air streams through them
  - Breaking waves: a faster wind slides over a slower one, and the air rolls up by itself. Nothing sets their shape
- [x] The damp layer rides the wind there really is, so high clouds no longer slip off their own damp air
- [ ] To agree: how often each high shape comes, and whether they should also come by night
- [x] The study's clouds in the garden's air. They still look right on 4 px boxes, which cost about a sixth of 2 px ones
  - Small random eddies stir the air inside a cloud. They stand in for tumbling towards and away from you, which a flat sky can't have, and without them clouds become smoke rings and mushrooms
  - Clouds start at one level and build upwards. That takes a broad, gentle rise of damp air under them ([how wide that is matters most](https://www.pnnl.gov/publications/role-subcloud-mesoscale-convergence-sculpting-convective-updraft-width-and-depth)), damp air just above the base, and drier air higher up that wears away the tops and sides
  - The sky's dampness is set by how much air at that height can hold. Set any other way, the high air is cloud already and everything hangs from a ceiling
  - Air from in front and behind, which a flat sky hasn't got, mixes into whatever isn't rising, so old cloud wears away
  - Softness: a cloud has no surface, so it's drawn as a volume that light passes through, never as a lit shell (Harris, section 1.1.3). Ragged puffs drift with the air at different depths, so edges are feathered and thin parts are see-through. The puffs are for drawing only; where there's cloud is always worked out by the air
  - Light inside: sunlight fades on its way in. Light scattered many times still gets deep, by [Wrenninge's method](https://blog.selfshadow.com/publications/s2020-shading-course/hillaire/s2020_pbs_hillaire_slides.pdf), and spreads sideways into the shade
  - Undersides: through a thick cloud, light falls off as 1 / (1.07 + 0.11 × thickness), far more slowly than ordinary fading ([Kokhanovsky and others](https://www.iup.uni-bremen.de/eng/downloads/3josaa20052419.pdf)). They also get light back from the ground ([Frostbite's clouds](https://media.contentapi.ea.com/content/dam/eacom/frostbite/files/s2016_pbs_frostbite_sky_clouds.pdf), section 5.5.1). In the photographs, undersides are 0.86 to 0.95 as bright as tops; ours were 0.74 to 0.80 and are now 0.91 to 0.94
  - The sun: clouds use the garden's own sun, its place and its colour. Each is brightest on the side facing the disc, so a low sun lights them from below. High up they catch the light a little before sunrise and after sunset

**Rain**
- [x] Showers from clouds that have grown a little bigger and greyer. Drops have the sizes ([Marshall and Palmer, 1948](https://doi.org/10.1175/1520-0469(1948)005%3C0165:TDORWS%3E2.0.CO;2)) and speeds ([Atlas and others, 1973](https://doi.org/10.1029/RG011i001p00001)) of real ones, on the sky's scale
- [x] It lands as ordinary water: it wets the soil, runs off, and ripples the pond. Good drops throw up a splash of their own water
- [x] Leaves catch drops, sag a little under them, and let them drip
- [x] Rain starts by itself in any cloud with more than about 100 g of water over a square metre, and in no thinner one. A very thick fair-weather cloud can spit a few drops
- [x] Rain dries on its way down, the smallest drops fastest, so light rain may never land. That cools and dampens the air, and the rain's weight drags it down
- [ ] To agree: how often it rains, and how hard (now a light shower of about two minutes, four times an hour on average, by day only)
- [ ] Later, if you want winter: snow, and lying snow that weighs branches down
- [x] Speed check: sun, air and cloud within 2 ms a step (now about 1.3 ms, waving or not. Before there were clouds, sun and air alone took 1.5 and 3.4)
- [ ] Speed check of the drawing on a real graphics card

### 5. Major water pass
- [x] Colour: depth, clarity, reflected light, taken from what's really in the water
  - [x] Each colour is lost at its measured rate (Pope and Fry 1997), on the way down and on the way to your eye; the bank shows through the shallows
  - [x] The surface mirrors the sky, clouds and what stands or floats on it; shadows soften with depth
- [x] Murky against clear: how soil spreads in plumes, layers and settles
  - [x] Silt and clay come out of soil that moves through water; the coarse part sinks in seconds, the finest hangs on, and it clears from the top down
  - [x] It settles as a thin skin on the bed, which fast water stirs up again
  - [x] Murky water lets less light through to the plants below
- [x] Texture: ripples, currents and surface patterns from the real flow
  - [x] Ripples too fine for the flow's own grid, as waves that travel by real deep-water theory (Tessendorf, [Interactive Water Surfaces](https://jtessen.people.clemson.edu/reports/papers_files/Interactive_Water_Surfaces.pdf)). They start from drops and rain landing, things moving in the water, your hand, and wind. They bounce off banks and floating things, and are gone in about four seconds
  - [x] Their light: glints where the surface tilts to the sun, and soft moving light on the bed and in the water, from rays bent at each wave
  - They tilt and light the surface, but don't move pixels of water: anything bigger is the flow itself
- [x] Water in the air is a clear lens: you see through it, bent more towards its edge, with a thin rim and glints of sun and no shading
- [x] Water carries its colour with it: lifted out of a pool it clears over about a second, and poured into one it takes the colour on as it mixes in
- [x] Froth and bubbles made by churning, that drift, gather and pop
- [x] Froth with nothing under it falls, and froth on falling water goes down with it
  - [x] Falling water drags air down with it; every bubble holds a skin of real water, so froth takes up three to five times the room of its water, or more as it drains
  - [x] Bubbles rise, swirl with the current, draw each other in, heap up, join and burst; soil makes them last
  - [x] White from light scattered inside it, further through big, dry bubbles than small, wet ones (Vera, Saint-Jalmes and Durian 2001)
- [x] Edges: wet shorelines, thin films, drips and droplets that cling
  - [x] A lone drop hangs on stone or wood while it's small, and runs when it's heavy enough; the film it leaves dries over about twenty seconds
  - [ ] To judge with step 7: droplets on stone are faint, as they're drawn as clear as the rest
- [x] Behaviour: smoother surface at rest, better streams and small waterfalls
  - [x] A still pond keeps its volume: loose water closes up under its own weight, crowded water spreads gently
  - [x] Falling water holds together (surface tension), leaves an edge as a sheet and breaks up lower down
- [x] No bright line or gap under floating things
  - [x] Water is pressed up against whatever floats, also after it has been disturbed
- [x] Pick a look from three samples: the garden pond, soft green-blue
  - [x] Clear to start with: you see the garden through it, and only stirred soil clouds it
- [x] Speed check with a full pond, on the test machine, for one step and one picture together:

  | Water | Before | Now |
  |---|---|---|
  | The usual garden, 7,300 drops | 8.0 ms | 5.5 ms |
  | A big pond, 20,000 drops | 15.3 ms | 9.1 ms |
  | Most of the valley under water, 51,000 drops | 34.8 ms | 16.2 ms |

  - [x] Drops lie in memory in the order they lie in the world, and are compared four at a time
  - [x] The pressure is worked out four cells at a time, like the squares of a chessboard (red-black over-relaxation), about eight times faster
  - [x] A deep pond no longer gets squashed by its own weight, and lies level to about a pixel
  - Libraries: Box2D stays for solids. Tried, with no gain in speed: Binaryen's optimiser, the compiler's faster maths and relaxed SIMD. Judged on paper, not tried: LiquidFun, whose water is springy particles without this shared pressure calculation, and running the flow on the graphics card, since the rest of the garden needs the answer back within the same step
  - [ ] Drawing speed on a real graphics card

### 6. Life

**First, agree**
- [x] The first set of plants. Trees keep a seed of their own
- [x] Bees and hoverflies you can see
- [x] No seasons: each plant keeps its own time, so there's always something green and something in bloom
- [x] Stones lose a few real grains as they round off

**The tenet of life**
- [x] Seed that arrives from outside as real grains, and comes up where the ground is bare
- [x] Something that suits each kind of ground: rock, sand, gravel, soil, shade, wet ground, shallow and deep water
- [x] Dew that falls on the land too. Before, everything plants gave off went back to the pond, so an untouched garden dried out and lost most of its grass in three minutes
- [x] A stray tree seed now and then, once every tree is gone
- [x] Looked at from bare rock, dry sand, gravel, soil, a drained valley, a flooded one, one left alone for nearly nine minutes and one wrecked. One quick test keeps watch
- [ ] Life on loose stones and dry beams (with lichen, in 6e)

**Before building**
- [x] The sources read for real values: Ellenberg's table, wood decay, lichen growth, pond depths
- [ ] From Makowski and others, [Synthetic silviculture](https://wp.faculty.wmi.amu.edu.pl/papers/Makowski.etal-2019-Synthetic-Silviculture.pdf): build plants from a few shared parts, each adapted to its place, so that hundreds stay cheap

**6a. One seed, many plants**
- [x] Light, damp, depth, ground and crowding measured for each spot, from what the garden already works out. Richness goes by the kind of ground until 6d
- [x] Each kind described by what it likes and how much it puts up with, from Ellenberg's values
- [x] One Seeds entry in place of Grass, Flowers, Fern and Water plant; what suits the spot comes up
- [x] Seeds that don't suit wait where they lie, and wake when things change. On the surface they last some minutes; buried, they keep
- [x] Thirty kinds with the turf, in drifts that wander over the hours
- [ ] Shown to you side by side, and changed as you like

**6b. Growing**
- [x] Small plants that build themselves from stems, leaves, creeping stems, pads and heads. Each part lengthens slowly, then fast, then stops
- [x] Flower stems that branch by one rule
- [x] Light and water earned and spent, so the same kind is smaller where it's a poor fit, stretches in shade, and flowers only once it has enough put by. Food from the soil joins in 6d
- [x] Leaves and spent stems that wither in their turn, with new ones in their place. What you cut grows back from the foot
- [x] Fern fronds that uncoil
- [x] Stems that right themselves, lean to the light, sag under their heads, go limp when thirsty, and nod when drops hit them
- [x] Ivy that climbs trunks, posts and stone, and comes off where you pull it or what it held on to moves
- [x] In a drought, plants close their pores and hold on
- [x] Seed that ants and mice carry in under ledges and beams, where none can fall. You don't see them, only what they leave
- [x] Ivy that rides along as the trunk under it sways and thickens
- [x] Water plants that bend, stream and float with the water around each part of them, and slow it down
- [ ] Watch how fast it all grows with you: about a minute from seed to flower now

**6c. Generations**
- [x] The whole life of a plant, from waiting seed to litter. Poppies and cow parsley seed once and die; the rest die back and flower again; reeds, bulrushes, irises, rushes, anemones, lilies and pondweed also spread by the root
- [x] Pollination by bees, which mostly keep to one kind and carry real pollen, and by wind and your hand's breeze for grasses, rushes, reeds and pondweed. A flower without pollen only fades
- [x] Seeds that drop, blow, float, are shaken out by the wind or are flung, as real grains the plant pays for
- [x] Children that take after both parents in height and shade of flower, with a little chance
- [ ] Thrift seen seeding on damp sand by the water: it hasn't been checked, since it dried out in the test bed
- [x] Most seed comes to nothing; the rest waits for a spot that suits its own kind, then rots
- [ ] Real fall speeds and floating times for more kinds. Only wood sorrel's launch (up to 4.7 m/s) is a measured figure so far; reed, bulrush, thrift and oat grass are estimates
- [ ] Seeds of flowers beyond what bees can reach: ants that carry anemone and bluebell seed, where you'd only see where it ends up
- [x] Trees that save up, then flower on their own twigs, each as its species does: cherry blossom that comes and goes, maple flowers, elm flowers, pollen and seed cones, male and female junipers
- [x] Tree pollination by bees or wind, with a second tree where the species needs one. A few bees arrive already carrying pollen from beyond the hills, so a lone cherry has a little fruit
- [x] Cherries, maple keys, elm wings, pine cones and juniper berries, as real matter on real twigs. You can pick them, and what falls rots or, now and then, comes up
- [x] Winged seed that comes down at about 1 m/s and goes with the wind (measured on maple keys; the same speed is used for elm and pine, which is an estimate)
- [x] Keys that visibly turn as they fall, slower than real ones, which spin too fast to see
- [x] Birds that come for ripe fruit, weigh down the twig, carry the seed and leave when you come close
- [x] Tree seedlings that take after both parents in height, vigour, angles, crookedness and lean
- [x] Checked: sound tree seed comes up as young trees of its own kind. Still to be seen happening unprompted in a long run
- [x] Colour that's inherited, for the small flowers
- [ ] The same for trees, once there's room to give each its own shade
- [ ] Shown to you: each tree in flower, in fruit and in leaf, for you to approve

**6d. Living together, and back to the soil**
- [x] Shading, thinning, shared water and food. Clover makes its own food and leaves some in poor ground
- [ ] More ways plants help each other: moss that keeps the ground damp, reeds that calm the water
- [x] Seedlings that do worse beside a grown tree of their own kind, and pines that do better
- [x] Trees shaped by crowding: taller, slimmer, bare below, with crowns that fit together
- [x] Shade borne differently by each kind
- [x] Small tree seeds held back by litter and turf, big ones less
- [x] Crowded trees that starve, stand dead, drop their twigs, fall and feed the ground. In a wood about 1.7% a year also die of other things; old woods lose [0.7 to 2.5%](https://www.ncbi.nlm.nih.gov/pmc/articles/PMC8668780/). Never one you've pruned, wired or stripped
- [x] Trees at three distances, so trunks and crowns overlap. Where one passes behind another, the hidden part isn't there as matter
- [x] Room for 40 trees. Timed with 30 crowded ones: 3 to 4 ms a step more while they shoot up, 1 to 2 ms more once grown. An ordinary garden costs the same as before
- [ ] Shown to you, for you to approve: one kind close together, a mixed wood, a wood with a gap, and a lone tree
- [x] Roots under the ground stay faint, even where litter has buried bare ones
- [x] Seen in a 15-minute run: starved trees die, self-sown saplings come up at the edges, and the clearing stays meadow
- [ ] A world flooded from edge to edge takes 15 ms a step, nearly a whole frame, and did before this step too. Make it cheaper
- [ ] Seen over an hour or more: a wood left alone thins, opens and fills again, and leaves meadow, pond and rock open
- [x] Richness that goes from soil to plant to litter to soil, with its total checked in the tests that already run. What's dead shares one store of food, given back wherever something rots
- [x] Rot by what a thing is made of; fungus that spreads through wood pixel by pixel, with mushrooms as its fruit
- [ ] Seedlings on mossy logs. Moss and mushrooms grow on them already
- [x] Dark topsoil that builds up as worms and roots work food down
- [ ] Soft dark mud in the pond
- [ ] Check: bare ground fills in the order real ground does, without being told to

**6e. Growing old**
- [x] Bark that splits as the trunk thickens, in each kind's own way: plates on pine, strips on juniper, bands round cherry, scales that come off elm, and hardly at all on maple
- [x] Cuts that show pale, go grey and close over from the edges with a rolled lip. Now and then rot gets in first on a thick stem and leaves a small hollow. The hollow is dark, rotten wood, not an empty hole
- [x] Old trees that lose a twig at the top now and then. It stays silver on pines and junipers, and snaps off the rest
- [ ] Hollows that are really empty, for things to live in
- [ ] Seen in a long run: a dead tip on an old tree
- [x] Stone that darkens from its skin inwards, stains where it's wet and loses its corners as real grains; fresh breaks that stay pale
- [x] Lichen: three kinds, on stone, old bark and beams, in patches that meet and stop, and die back in the middle
- [x] Beams that silver and crack along the grain, and stay sound
- [x] Trees you've tended never die of age. Others may, once they're past twenty years, which is three hours
- [x] No more bare whips on old crowns: a shoot whose side branches have been shed waits for new ones
- [ ] Shown to you, for you to approve: bark, cuts, stones, lichen and beams, new and old
- [ ] How fast it all goes, agreed with you: about ten minutes for a beam to go silver, twenty for lichen to show

**6f. World generation**
- [x] Same seed, same world; a new one each time you ask
- [x] Composed, not just random: a clear focal point, open space, balanced sides
- [x] A variety of features: hills, ponds, streams, overhangs, hollows, boulders, sand beds, layers of soil over rock
- [x] A home for every kind of plant: all 29 suited somewhere in 12 valleys
- [x] It starts as bare land and real seeds, and grows and ages while you watch
- [x] A stream with a spring and an outlet, which backs up if it's dammed
- [ ] Deeper caves to look into, with their own damp and shade plants

**6g. Biomes** *(draft: you choose which come first)*
- [x] Research, and sketches of ten biomes
- [x] First five chosen by you: 2, 5, 7, 9 and 10
- [x] Many soils, rocks and springs allowed, where the code assumed one of each
- [x] The land of the first five, using the full height of the window
- [x] The materials they need: nine new ones, each rock breaking in its own way
- [x] Caves drawn as hollows, and a list of gardens in the bar
- [x] Seeps over clay, and pools that spill from terrace to terrace
- [x] Their trees: alder, silver birch, beech, hornbeam, larch, each with its own bark
- [x] Their plants: 18 new kinds
- [x] Trees rest in winter and leaf out from their reserves; roots drink from cracked rock
- [x] Warm water that cools, and steam with the weather off
- [x] Tufa that grows where water splashes
- [x] Tipping bamboo in the dry garden and a small water wheel in the ravine. Ran ten minutes in three gardens of each without stopping, leaking or breaking
  - [ ] The knock it makes as it falls back (step 7, with the other sounds)
- [x] Tide: the sea goes up and down 30 px about twice a day, with small waves, and fills the pools as it reaches them. What floats out to sea is gone. How far and how often it goes is judged; salt isn't simulated, only where it reaches
- [x] The five good enough for now (textures and lighting are reworked in step 7)
- [x] The land redrawn like a painting: layered strokes, one before the other, with the rock's grain following each. No cracks, small caves, spikes or ledges that hang without support (you didn't like them)
  - [x] Cliffs are straight and jagged, in steps that stand on the ground. Where bands of tone meet is also where the rock breaks
  - [x] Ravine: slabs of slate step down both sides, with water falling from step to step
  - [x] Gorge: the great arch over the pools, a smaller one beside it, and a closed cave with a lake under the terraces
  - [x] Canyon: red steps on one side and a leaning arch with fallen blocks under it on the other. Water comes out of the face along a bed of clay
  - [x] Hot springs: basalt columns broken off at every height, a solid cliff over the first pool, and a closed lava tube with warm water
  - [x] Meadow: one long sweep from hill to pond, and slabs of slate leaning on the far bank
  - [x] Shade plants grow under arches, by the light of the sky behind them. How much light that is, is judged
  - [x] Less plain rock: 7 to 30% of each garden is rock more than 20 px from anything else. Solid cliffs have more of it than thin ledges did (ravine 30%, canyon 20%)
- [x] Smoother running: the cave shading froze the picture about five times a second, and no longer does. The soil's water is worked out half at a time, and each step lasts the same number of screen refreshes (so the world may run up to a quarter faster or slower on some screens)
- [ ] Things to find in the rock: crystal hollows, ore veins, fossils, buried river beds
- [ ] Suction in the water, then the pulsing spring
- [x] The other five: 1 chalk downs, 3 rock pools, 4 steppe, 6 moor and bog, 8 mountain. At first all five were arches
  - [x] Four of them redrawn after Chinese and Japanese ink landscapes, as you asked: upright slabs hewn into flat faces, slanting tops, dark contours where slab meets slab, brush marks for texture, and a lot of empty space. The marks are the shade of the rock itself, so they stay on a piece that breaks off
  - [x] Downs: tapering slabs that lean on each other, with a pale ridge sweeping up across them, after *Dragon Pine on Mount Huang*
  - [x] Drawn again, since the slabs were too upright: rocks now stand, lie flat and lean, in curved outlines with corners, fold in front of fold
  - [x] Composed as the painters do: a large "host" mass, a smaller "guest" that answers it, a low near ground, and empty space between. How each garden does it is my reading of the paintings
  - [x] Brush marks follow [Way and Shih (2001)](https://diglib.eg.org/handle/10.2312/8856), the paper you sent: outline first, then folds, then strokes that bend with the form, close together in shade and sparse in light. Lines thicken where the brush turns, and ink darkens where it crosses. How long and dark each stroke is, is judged by eye
  - [x] Hewn, not moulded: outlines are straight cuts that meet at corners, with small steps between them, the light tops have broken edges, and a dark line of ink runs round each rock without the light on its edge washing it out
  - [x] Two layers of land far behind every garden but the empty one, built from the garden's own rock with the same beds, joints and brush marks, then darker and in mist. As in Ma Yuan's and Xia Gui's paintings they're clear along the top and lost at the foot, and they stand beside the middle, so it stays open: spires by the moor's crown, peak behind peak between the mountain's host and guest, level banks behind the steppe, one great cone behind the hot springs
  - [x] The sky and the sun colour the distance, the sun and the clouds pass behind it, and still water mirrors it. You can't reach it, and nothing in the garden can
  - [x] The distance is alive, in a simpler way and worked out less often (`core/src/far.c`). It starts as bare earth and seeds, as the garden does:
    - [x] Trees of the garden's own kinds grow, shade each other, lean to the light, seed on the wind, die, stand dead for a while and feed the ground. Growth and death follow forest gap models: what a tree makes [goes with its leaf area, less what its size costs](https://research.fs.usda.gov/download/treesearch/40748.pdf), [one in a hundred lives to its greatest age, and one that hardly grows has one chance in a hundred to last ten years](https://research.fs.usda.gov/download/treesearch/61124.pdf). A year of growth takes 5 seconds; that, the growth rate and the size of each kind are estimates
    - [x] They leaf out, flower, turn and drop their leaves with a round of the seasons, and bow in the garden's breeze but not in your hand's
    - [x] Turf spreads where there's water, which rain brings, the sun takes and slopes pass on. Mist gathers in the low places, thins in the sun and drifts, on a grid of 8 by 8 pixels
    - [x] Some seed always comes from further off, so it never stays bare. All of it costs under 0.01 ms a step, and 0.2 ms each time it's drawn, 20 times a second
    - [ ] Falls and streams in the distance
  - [x] Some rocks are made of flat sheets, near and far. Real granite comes apart like that: in one on Dartmoor, [near-level sheets are about half a metre thick, and upright joints a metre or two apart](https://geoguide.scottishgeologytrust.org/page/1057). That's the middle of the sizes used. Each ends where it broke, so the sides are steps and the tops are level; some lie tilted, as the moor's leaning block does. The rest have short broken ledges. Sheets of chalk, limestone and loess rock use the same sizes by eye, as Ni Zan paints them, and real loess stands in upright walls instead
  - [x] A sheet reaches at most three pixels past what holds it up, and nothing thin is left standing on top
  - [x] The slate ravine and the sandstone canyon are rebuilt this way too, with their distances: slate splits into sheets, and sandstone breaks in level ledges. In the ravine a tall slab leans over a lower side; the canyon keeps its great leap of rock, now broken into faces
  - [x] The others keep their own shapes, since it wouldn't suit them: the limestone gorge's sweeping arch, columns of basalt, granite worn round by the sea, the soft bank of the meadow, and the dry garden
  - [x] Rock pools: an arch into the sea, three pools at different heights, and a stack
  - [x] Steppe: long, low folded banks round a shallow lake with no way out, in level strokes, after Ni Zan
  - [x] Moor: all the weight in one corner over a wide, empty bog: a crown of uprights, a shoulder sliding down from it, a block tilted against that and a flat platform beneath, in axe-cut strokes, after Xia Gui
  - [x] Mountain: a host peak that comes forward fold by fold, a guest peak bowing to it, a fall between them and flat rocks in front, in raindrop strokes, after Qu Ding's *Summer Mountains* and Fan Kuan's *Travelers Among Mountains and Streams*
  - [x] Chalk with lines of flint, granite, loess and peat. Soaked loess falls apart into dust and slides
  - [x] Peat is sour: only plants of moor and bog root in it, and trees
  - [x] On a shore, the share of its time a place spends under water decides what lives there
  - [x] Mountain pine, hawthorn, rowan and dwarf almond, and 25 new small plants
  - [x] Plants of the downs, steppe and mountain are only rare strays in other gardens
- [ ] Bog moss that builds its own hummocks, and a pond on the downs that comes and goes with the wet

**6h. Animals** *(draft)*
- [ ] The shared system, with bees and birds moved into it
- [ ] Homes marked out by the world generator
- [ ] Worms first, then two or three for each biome

**Throughout**
- [ ] Pace: still, slow, faster
- [ ] Speed check: life within 1 ms a step

Dropped: erosion of the land, volcanoes and frost.

### 7. Look and sound

**Everything gets reworked here:** all the textures and all the lighting, for every material, plant and garden. What's in the game now is good enough to build on, not the final look.

**First, agree the look.** Nothing here is applied to the game until you've seen it and said yes.
- [ ] Two or three different directions, each shown as a real screenshot of the same garden, for you to choose from or mix
- [ ] A one-page guide from your choice: palette, light, contrast, how much texture, what to avoid
- [ ] Each material shown on its own swatch sheet (dry, wet, lit, in shade, moved), for you to approve or send back

**Rules every material follows**
- [ ] Still one pixel grid, with no smooth picture laid over it
- [ ] Texture belongs to the matter: it stays with each pixel when it's moved, turned or broken off
- [ ] Every change of look comes from something real, like wetness, age, light or wear, and is gradual
- [ ] Few, muted colours that sit well together; variety from tone and grain rather than from extra hues

**Organic materials: the most care goes here.** These are starting ideas to react to, not decisions.
- [ ] **Bark:** colour and shading for the texture that grows with age in step 6
- [ ] **Cut wood:** grain along its length, end rings where it's sawn, pale splinters where it snaps, and a colour for the silvering from step 6
- [ ] **Leaves:** soft clumps rather than noise, light through the edges of the crown and depth inside it, each kind with its own shape and greens, slow turns to gold and brown
- [ ] **Grass:** blades with darker roots and lighter tips, uneven heights, patches of tone, straw when dry
- [ ] **Moss:** velvety, thicker in cracks and hollows, bright when damp and dull when dry
- [ ] **Soil:** crumbs, small stones and humus, darker and richer where leaves have rotted, layers you can see when you dig
- [ ] **Roots, seeds and fallen leaves:** easy to pick out from soil without standing out

**Mineral materials**
- [ ] **Sand:** fine, warm and quiet, so its slopes read clearly through light and shadow; darker when damp
- [ ] **Gravel:** separate small stones in a few related greys
- [ ] **Stone:** faces, veins and speckle that run through the whole piece, so a break shows the inside
- [ ] **Bedrock:** broad layers, calm enough to sit behind everything else
- [ ] **Water:** joined up with the water pass above, so it belongs to the same palette

**Light and sound**
- [ ] Richer light and shadow, building on the basic sun from step 4: colour through the day, glow, finer shadows and clouds
- [ ] Quiet sounds made from what's happening, off by default

### 8. Discord
- [ ] Settings, saving your garden, and Discord's own components and colours throughout
- [ ] Reduced motion checked everywhere

### 9. Shipping
- [ ] Starting gardens
- [ ] `EXTENDING.md` with a worked example of each kind of addition
- [ ] Tests with VoiceCaptions on and off
- [ ] Vesktop in detail, put off from stage 1: smoothness on a real PC, sound and processor use in a real voice call, the button above the servers
- [ ] The exact change vc-captions needs, for separate approval

## Testing

**Automatic:** a handful of quick checks that take seconds: nothing lost or out of place under random use, the same seed gives the same world, soaking, mud, pruning, one browser run, and a build with both plugins. The time goes into the garden instead.

**Only in your Discord:** feel, background threads and compiled code in Vesktop, processor use in a real call with VoiceCaptions running, sloshing while dragging, and speed on your PC.

## Risks

| Risk | Plan |
|---|---|
| Moving grains cost too much | Done in stage 1: they're cheap on the grid |
| Joining water, grains and solids causes leaks or jitter | The core of stage 1, with its own tests |
| Emergent worlds misbehave in odd ways | Mass checks, repeatable runs, and playing it |
| Clouds look like boxes or smoke, or cost too much | Try the cloud on its own first, beside photographs, before joining it to the garden |
| Leaning towards light spoils the trees | Limits for each kind, and one comparison picture |
| Strict realism is dull | Tune strengths and speeds for feel, never the mass rules |
| Uses too much processor in calls | Sleeping, lower detail, measured on your PC |
| It's a large project | Every stage is playable, so you can stop at any point |

## Settled decisions

Single player. No scores. No keyboard. No undo. Off by default. Own public repo, `vc-minigames`. Plugin `Minigames`. VoiceCaptions pins an exact commit, and its repo isn't touched until you approve that change separately.
