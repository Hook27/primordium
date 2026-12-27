# Primordia

**A cabinet of emergence** — nine self-contained toys where a handful of tiny rules become something that looks alive.

🌐 **Live:** [primordium.nondumsc.io](https://primordium.nondumsc.io/)

Each world is a single HTML file: no libraries, no build step, no network, no assets. Open one in any modern browser and it just runs. Together they are a small museum of the ways order makes itself — out of **forces**, out of **scent-trails**, and out of **alignment**.

## The nine worlds

| World | Subtitle | Mechanism | What emerges |
|-------|----------|-----------|--------------|
| [Primordium](primordium.html) | particle life | **Forces** | Species pull and push through a secret matrix; cells, chasers and pulsing membranes appear. |
| [Primordium II](primordium2.html) | gpu particle life | **Forces** | The same law on the GPU: a hundred thousand particles surf species density fields, forming storms, membranes and living tissue. |
| [Lenia](lenia.html) | continuous life | **Growth** | No particles: a smooth field under one bell-curve rule breeds gliding Orbium organisms, coral reefs and breathing rings. |
| [Mycelia](mycelia.html) | slime intelligence | **Stigmergy** | Blind crawlers follow a glowing scent and weave living networks of veins. |
| [Formica](formica.html) | ant colony | **Stigmergy** | A leaderless colony finds the shortest road on two evaporating pheromones. |
| [Sturnus](sturnus.html) | murmuration | **Alignment** | A flock where each bird watches its seven nearest neighbours and turns as one. |
| [Vivarium](vivarium.html) | xenobiology | **Forces · game** | Primordium as a hunt: the simulation is measured, classified into twelve archetypes and collected. |
| [Navis](navis.html) | particle life voyage | **Forces · voyage** | Primordium without edges: follow a creature, tow it, feed it, take it to other worlds, and rewind the last minute exactly. |
| [Abyssus](abyssus.html) | particle life in depth | **Forces · depth** | Primordium with a third dimension: lit spheres become balls, skins around cores and hollow shells. Follow one through a deep that travels with the camera, tow it, feed it, take it to other worlds, read its life story and rewind the last minute exactly. |

## Four kinds of emergence

- **Forces** — particles act on each other directly through an asymmetric attraction/repulsion matrix. Structure is a balance of pulls. *(Primordium, Primordium II, Navis, Abyssus)*
- **Growth** — no agents at all: a continuous field rises and falls under a local growth rule (a ring-shaped neighbourhood fed through a bell curve). Creatures are standing waves that keep themselves alive. *(Lenia)*
- **Stigmergy** — agents never sense each other; they only read and write an environmental field that diffuses and evaporates. The trail is the memory. *(Mycelia, Formica)*
- **Alignment** — agents copy their neighbours' heading from moment to moment, with no field and no memory. Collective motion is the whole point. *(Sturnus)*

## Vivarium: the measured world

Vivarium is the odd one out — a game rather than a toy, and the only world with a **measurement
module**. It runs Primordium's exact force law in a fixed 640×440 tank of 570 particles, lets the
swarm settle, and then measures what emerged: how many separate bodies there are, how tightly they
hold together, how elongated they are, how much angular momentum they carry, how far matter actually
travels and how straight, how strongly the species segregate, and how *n*-fold symmetric the largest
body is. Those numbers decide the archetype.

The rarity of each archetype is not invented. A headless copy of the same simulation was run over
**4200 random seeds**, and the thresholds sit on percentiles of that population — so when the game
calls a Rotor *rare*, it means roughly four seeds in a hundred.

Because particle life is chaotic, per-seed reproducibility demands bit-identical arithmetic: the tank
never stretches to fit the window (it is letterboxed instead), and the damping constant uses `sqrt`
rather than `pow`, since IEEE754 specifies the former exactly. A seed therefore yields the same
creature on every machine.

Two modes: **safari** (scan seed space, classify, catch into a bestiary held in `localStorage`) and
the **breeding lab**: work toward a breeding goal you can see, such as a Rotor or five-fold symmetry,
that only 1 to 8% of seeds reach by themselves. Every generation shows the parent and five mutated
offspring, measured exactly as in the safari; pick the next parent, for at most eight generations.

## Navis: the travelling world

Navis takes Primordium's force law, sliders and matrix out of the box. The world is a torus a little
larger than the widest view, always **centred on the camera**: whatever drifts past its far edge comes
back on the opposite side, out of sight, as fresh primordial soup. The particle count never grows, yet
there is always new soup ahead.

- **Follow** — click a form and the camera keeps it in view. The form is re-identified four times a
  second as the cluster with the strongest bond to it. Every particle carries a bond: 1 for the form
  you picked, 0.01 for a newcomer that grows to 1 over about 8 s of staying, fading slowly while apart.
  So a form that brushes past a bigger one and parts again stays itself, and only a lasting merger
  slowly becomes the form; swallowed by a larger mass, it is tracked by its own particles inside it.
- **Life story** — while you follow a form, a card tells its life: age, size over time in the colours
  of its species, how much of it is still the form you picked, and the events, recognised as they
  happen — brushing past other forms (gathered when several follow in a row), merging, splitting,
  being swallowed by a larger mass, dissolving. Snapshots remember how far the story had come, so it
  winds back when you rewind, and an untouched replay writes the same story again.
- **Portrait** — the camera on the life card (or `o`) saves the life as one PNG of 3200×2000, drawn afresh rather than
  taken from the screen: the form large among its dimmed surroundings, a growth strip of moments from its
  life at one shared scale (its shape is kept every 5 s), and its story with the chart and the events.
  Rewound, it portrays the life as it stood then; once the form is gone, it shows its last shape.
- **Its voice** — with Audio on, the followed form takes over the melody: its size sets the register
  (small high, large low), its speed the tempo, and its species the timbre (each species an overtone,
  as strong as its share). Merging, splitting, being swallowed, taking in food and dissolving each have
  a cue, all on the same pentatonic scale.
- **Travel** — take the followed form to a new world: new rules from a new seed, fresh soup around a
  clear zone. Among its own particles the form keeps the rules of its old world (and its colours; the
  locals get colours in between). How guests and locals treat each other, the *meeting*, is rolled from
  the world's own generator, and *Meeting* rolls another. The soup is the locals', so the guests are never
  renewed: the form survives only by holding together or taking in locals. Travel on and every species it
  then holds goes along (up to 8 guest species next to up to 8 local ones).
- **Its own laws of nature** — with *New laws on a voyage* on, the new world also gets another radius,
  force, glide, core and speed (each from the habitable middle of its slider). The form keeps the laws
  it left with, switch on or off, and from then on the sliders change the world only. The laws go per
  species, and every particle feels all others by the laws of its own: a guest with a wide radius reacts
  to locals that do not notice it yet, and a guest from a slower world lives in slow motion among them.
  No real physics allows that. On its own the form stays exactly what it was.
- **Feed** — drop a portion around the followed form, or strew food with the mouse in Feed mode, of one
  species or a mix. Food is never created: particles far out of sight are fetched and set down at rest,
  so the count stays fixed. The life story records each meal and, five seconds on, how much of it the
  form took in.
- **Tow** — drag a form and every particle in it gets the same velocity change, so its shape and its own
  motion stay intact. In Push / Pull mode, dragging stirs the swarm as in Primordium.
- **Rewind** — the last 60 seconds are kept as exact snapshots (positions, velocities, species, the
  random generator, the camera and the rules). Scrub back, press play, and an untouched world replays
  bit for bit; touch anything and history takes another course. Even *Evolve* draws its mutations from
  the world's own generator, so it replays too.
- **What-if ghosts** — touch the past and the discarded future plays on as hollow rings, drawn only
  where a particle now is somewhere else (each particle is the same particle in both futures), plus a
  dashed bracket where the followed form would have been. Full strength for 4 s, gone after 15 s:
  measured, a light nudge leaves 10% of the view different after 5 s and 96% after 15 s.
- **A calm camera** — it glides instead of copying every jolt: a calm zone in the middle, the form's
  velocity averaged over 0.4 s, speed changes eased and ever firmer near the limit. Tuned on recorded
  flights of the fastest forms, it cuts camera jerk 10–50× for ordinary fast forms and 3–13× for the
  wildest ones, against tight following.
- **On a television** — [navis-tv.html](navis-tv.html) is Navis for the old browser of a television: the same
  step, seeds, way of following and looks in JavaScript that Chrome 47 (in Samsung sets of 2017) still
  understands, drawn with WebGL 1. What you see is as high as a laptop's window, so that the dots can be seen
  from a couch. The camera sails on by itself and goes along with a form now and then, and the rules change
  every four minutes. *OK* on the remote control gives full screen, and after that another world. A
  television that opens [navis.html](navis.html) is sent there by itself.

## Abyssus: the deep world

Abyssus runs Primordium's force law unchanged, but in three dimensions: distances are measured through
space, the grid looks at 27 neighbouring cells instead of 9, and a seed gives the same matrix as in
Primordium and Navis. With room to turn, the flat cells become balls, skins wrapped around a core of
another species, hollow shells, coiling chains and tumbling spirals. Like Navis, it is a voyage.

- **A deep that travels with you** — the world is a cube that wraps on all six faces (a 3-torus),
  holding 4600 particles (2600 on touch screens, in a smaller cube), and always centred on the camera.
  Whatever drifts past its far side comes back on the opposite side as fresh primordial soup: a new
  species, at rest. What is drawn is a ball around the centre that fades out before the seam, so the
  renewal is never in sight and there is always new water ahead. The particle count never changes.
- **Follow** — click a form (or press `f` for the largest near the centre) and the camera keeps it at
  the centre of its orbit, with the lens focused on it. A form is a group of particles each within 0.42
  interaction radii of the next. It is recognised again four times a second as Navis does it: every
  particle carries a bond that grows while it stays and fades while it is away, and the form is the
  cluster with the strongest bond. So a form that brushes past another and parts again stays itself, and
  only a lasting merger slowly becomes the form.
- **A calm camera** — Navis' camera in three dimensions: a tight tracker irons out the jumps of a
  changing membership, and the centre glides after it with a calm zone in the middle, the form's velocity
  averaged over 0.4 s and speed changes eased. Close in, the view leans toward a form that runs ahead.
- **Tow** — drag a form and every particle in it gets the same push across the view, so its shape and its
  own motion stay intact, and it keeps its own depth. Towing to the edge of the screen carries the view
  along; once released, the camera follows it. Shift + arrows tow the form you follow.
- **Feed** — `g` drops two dozen particles of food in a spherical shell around the followed form; in
  *Feed* mode the mouse strews it at the depth of the centre. Food is one species or a mix, and it is
  never made: particles far out of sight are fetched and set down at rest.
- **Travel** — `t` takes the followed form to a new world: new rules from a new seed, and fresh soup all
  around a clear zone. Among its own particles the form keeps the rules of its old world and its colours
  (the locals get colours in between). How guests and locals treat each other, the *meeting*, is rolled
  from the world's own generator, and *Meeting* rolls another. The soup is the locals', so the guests are
  never renewed. Travel on and every species the form then holds goes along: up to 8 guest species next
  to up to 8 local ones, in one matrix of up to 16×16.
- **Rewind** — the last minute is kept. Pause and drag the timeline back to look at the past (orbit, zoom
  and drift while you look); press play and time flows on from that moment. An untouched world replays
  bit for bit, Evolve included; touch anything in the past (follow, tow, feed, stir, drift, change a rule)
  and history takes another course from there.
- **Life story** — while you follow a form, a card tells its life: its age, its size over time in the
  colours of its species, how much of it is still the form you picked, and the events, recognised as they
  happen: brushing past other forms, merging, splitting, being swallowed by a larger mass, meals (and, five
  seconds on, how much of a meal it took in), voyages, being let go and dissolving. Rewind, and the story
  winds back with you; replay, and the same story is written again.
- **Orbit, dive and drift** — drag empty space to circle the centre (with a little inertia), scroll or
  pinch to dive in; the camera turns slowly by itself when left alone. Drift by hand with shift- or
  right-drag, two fingers or the arrow keys (that lets go of the form). In *Push* / *Pull* mode, dragging
  stirs the swarm in a sphere under the cursor, at the depth of the centre.
- **How the depth is drawn** — lit spheres (each particle is a square that its shader paints as a ball
  with a diffuse light, a glint and a rim), sorted far to near; fog that dims and cools what is far;
  depth of field focused on the followed form (or the centre), where out-of-focus particles open into
  dimmer discs with a brighter edge, like lens bokeh; HDR bloom; short streaks along each particle's motion
  (the flat worlds' fading trails would smear as the camera turns); and *marine snow*, motes outside the
  physics that only give parallax in empty water.
- **The lens** — *fog*, *depth of field* and *glow* have their own sliders, next to Primordium's eight.
- **Auto quality** — on slower graphics chips the deep is drawn with fewer pixels, and with more again
  once frames come easily; a switch in the panel turns it off.
- **On a television** — [abyssus-tv.html](abyssus-tv.html) is Abyssus for the browser of a television, which
  is often years old and slow: the same law, seeds and looks in a smaller cube of 1800 particles, computed in
  a thread of its own and drawn with WebGL 1, in JavaScript that Chrome 47 (in Samsung sets of 2017) still
  understands. The camera finds its own way and the rules change every four minutes. *OK* on the remote
  control gives full screen, and after that another world. A set that cannot keep up gets a coarser picture,
  or the same world in slow motion. A television that opens [abyssus.html](abyssus.html) is sent there by
  itself.

## Shared features

Every world except Vivarium carries the same kit:

- **Sliders** for live tuning, with sensible **presets**
- A 32-bit **seed** to save, share and reproduce a creature / map / flock. Where the rules also depend on
  the number of species, that comes along: `1f8bzg0-4` sets four species first. A seed without it keeps
  the number you have.
- Five **colour palettes**
- **Generative audio** — the simulation conducts an ambient pentatonic piece, driven by its own activity
- **Save PNG** of the artwork
- **Mouse interaction** (stir, feed, or send in a hawk) and an **about** panel
- Keyboard shortcuts: `space` pause · `r` randomize · `p` palette · `a` sound · `h` hide panel · `i` about

## Tech notes

- **Sharpness** — Primordium, Formica, Sturnus and Navis are drawn at the display's own resolution, up to two
  pixels per CSS pixel, as Vivarium and Abyssus were. If frames then come too slowly they try one pixel per
  CSS pixel, and keep it only if that clearly helps. The physics always goes by CSS pixels.
- **Tempo** — every world takes 60 steps a second, whatever the display's refresh rate, and is drawn after
  a step (Navis also in between, with trails that last as long on any display). A slow device catches up at
  most one step per frame, and only with time to spare; Primordium II and Lenia never do. A paused world is
  only drawn again when something in the picture changes.
- **Primordium** — O(n) particle simulation on a spatial hash, asymmetric force matrix. A television that
  opens it is sent on to [primordium-tv.html](primordium-tv.html): the same step, seeds and looks in
  JavaScript that Chrome 47 (in Samsung sets of 2017) still understands, drawn with WebGL 1. The world is as
  high as a laptop's window, so that the dots can be seen from a couch, and gets new rules every four
  minutes. *OK* on the remote control gives full screen, and after that another world.
- **Primordium II on a television** — a television that opens it is sent on to
  [primordium2-tv.html](primordium2-tv.html). The graphics chip of an old set cannot keep numbers with fractions, so
  there the processor moves the swarm, in a thread of its own and in JavaScript that Chrome 47 (in Samsung sets of
  2017) still understands: a Fourier transform does all the blurring of the density fields at once. The force law, the
  seeds and the presets are the same. There are 30000 particles instead of 120000, each about twice as large, and they
  go at half speed. Every two and a half minutes the swarm gets other rules and other colours, by turns from a seed and
  from a preset. *OK* on the remote control gives full screen, and after that other rules.
- **Primordium II** — the same force law in its continuum limit, entirely on the GPU (WebGL2): each species deposits a density field, the fields are blurred to the interaction radius, and every particle surfs their gradients in a fragment shader. Rendered with HDR trails and a two-level bloom pyramid. Scales to hundreds of thousands of particles. On a GPU that cannot keep up it sheds nearly half of them after four seconds and says so, unless you set their number yourself; if that makes no clear difference they all come back.
- **Lenia on a television** — a television that opens it is sent on to [lenia-tv.html](lenia-tv.html). The graphics
  chip of an old set cannot keep numbers with fractions, so there the processor grows the dish, in a thread of its own
  and in JavaScript that Chrome 47 (in Samsung sets of 2017) still understands: what some 400 neighbours of every cell
  add up to comes out of a Fourier transform. The rule, the seeds and the presets are the same. The dish is 288 by 144
  cells, goes at half speed and keeps drifting as with *Evolve*, and Orbium sails as a small fleet with a stranger now
  and then. After 42 to 80 seconds another rule comes up. *OK* on the remote control gives full screen, and after that
  another rule.
- **Lenia** — Bert Chan's continuous cellular automaton on the GPU: a polar-sampled ring kernel convolved in a fragment shader, a Gaussian growth function, bicubic upscaling and HDR bloom. The Orbium preset plants the authentic published creature; the dish reseeds itself after extinctions.
- **Formica on a television** — a television that opens it is sent on to [formica-tv.html](formica-tv.html): the
  same step, maps and presets, ant for ant, in JavaScript that Chrome 47 (in Samsung sets of 2017) still understands,
  computed in a thread of its own and drawn with WebGL 1. The story of a colony is soon told: scouts swarm out, roads
  to the food appear, and the shortest of them remain. So there it goes at half speed with five times as much food,
  and after 28 to 44 seconds another colony starts on another map. *OK* on the remote control gives full screen, and
  after that another colony.
- **Mycelia / Formica** — agents reading & depositing onto diffusing scent fields (separable box-blur + evaporation), rendered by tone-mapping the field.
- **Mycelia on a television** — a television that opens it is sent on to [mycelia-tv.html](mycelia-tv.html): the
  same 14000 crawlers and rules in JavaScript that Chrome 47 (in Samsung sets of 2017) still understands, computed in
  a thread of its own, and the field enlarged with WebGL 1. A crawler keeps its heading as a direction instead of an
  angle, which spares a hundred thousand sines a step. A culture is at its best while it grows, so after 15 to 50
  seconds a new one is sown, with other rules and colours. *OK* on the remote control gives full screen, and after
  that another culture.
- **Vivarium** — Primordium's simulation plus a measurement layer: union-find clustering over the
  spatial hash (sharing one neighbour sweep with the species-mixing metric), circular-mean centroids
  for bodies straddling the toroidal seam, covariance eigenvalues for elongation, and *n*-fold
  symmetry computed by raising each particle's unit vector to the *n*-th power through an
  angle-addition recurrence — no `atan2`, `sin` or `cos` in the hot loop.
- **Vivarium on a television** — a television that opens it is sent on to [vivarium-tv.html](vivarium-tv.html): the
  same game, creature for creature to the last bit, in JavaScript that Chrome 47 (in Samsung sets of 2017) still
  understands, with the dish drawn by WebGL 1. It is laid out for a couch: the dish on the right, and large letters and
  buttons for a pointer that is moved with the remote control. The six dishes of the breeding lab share a fixed time per
  picture, so on a slow set a generation takes longer but looks as smooth. Catches are kept under the same key in the
  same form; the export to the clipboard is left out.
- **Navis** — Primordium's step on a camera-centred torus with renewal at the seam, one matrix of up
  to 16×16 for locals and guests (every species carrying its own hue and its own laws of nature; the
  grid cells are as wide as the widest radius, and where paces differ the camera and towing work with
  displacement per step instead of velocity), a ring of 600
  snapshots for exact rewind (interpolated for smooth scrubbing), fixed 60 steps/s drawn in between
  steps for even motion, and BFS over the spatial hash to find and re-identify forms.
- **Abyssus** — Primordium's step in 3D at a fixed 60 steps/s on the CPU. The grid is laid over the cube
  around the camera's centre, and the particles are counting-sorted by cell every step so that each cell's
  neighbours lie side by side in memory, with the wrap folded into a per-cell shift instead of a test per
  pair. Within a cell they go in order of a lasting id, so every sum of forces depends on the state alone
  and replays are exact; forms, tow lists and bonds go by id too, and forms are found by BFS over the same
  grid. Every random choice of the step comes from the world's own generator, whose state is part of every
  snapshot. History holds a picture every 0.2 s (positions by id as 16-bit integers relative to the centre,
  species, the followed form, the rules and how far the life story had come) and the exact state every
  second; to continue from a picture, the last exact state before it is restored and the untouched steps
  in between (at most 48) are computed again. While the world is being touched, and when a step takes more
  than 3 ms, the exact state is kept every 0.2 s, so playing on from the past never makes you wait. A
  minute of history takes about 18 MB, or 55 MB with all exact states. *Settings* only rolls combinations
  the processor can handle (particles² × radius³ up to three times the default), and sliding beyond that
  yourself brings up a warning. Drawn with WebGL2: instanced sphere impostors stretched into streaks,
  depth-sorted on the CPU and blended far to near into an HDR target, then a bloom pyramid, a tone map and
  dithering; the brackets around a form and the food rings are a 2D overlay, and picking uses a grid of its
  own over the moment on screen, live or past. Without WebGL2 it falls back to Canvas sprites in the same
  order (`?2d` forces it). *Auto quality* watches the frame rate against the processor's own work per
  frame: when frames come too slowly while the processor has time to spare, the deep is drawn with fewer
  pixels (in steps down to about half the resolution, the overlay staying sharp) and with more again after
  6 s of easy frames, waiting a minute after a step up that did not hold. A step down that does not make
  frames come clearly faster is taken back and not tried again for five minutes: then something else sets
  the pace, such as a browser that saves the battery at 30 frames a second. When the processor is the
  bottleneck it says once that fewer particles will help. Save PNG always renders at full resolution.
- **Sturnus** — boids with **topological** neighbours (the *k* nearest, not a fixed radius) on a spatial hash; that is why the flock stays whole and scale-free. Separation grows the closer two birds come and cohesion fades there, so a flock keeps its birds apart instead of collapsing; the roost pulls rather than steers, so a flock can wheel around it. A television that opens it is sent on to
  [sturnus-tv.html](sturnus-tv.html): the same flock of 1800 birds, step for step, in JavaScript that Chrome 47 (in
  Samsung sets of 2017) still understands, computed in a thread of its own and drawn with WebGL 1. Every four minutes it
  flies in another way under another sky, and the falcon comes by now and then. *OK* on the remote control gives full
  screen, and after that another sky.

Pure vanilla JavaScript and the Canvas / WebGL2 / Web Audio APIs. Nothing else.

## Running locally

Just open any of the `.html` files directly in a browser — they need no server. To serve the whole collection:

```sh
python -m http.server      # then visit http://localhost:8000
```

---

Built with [Claude](https://claude.com/claude-code).
