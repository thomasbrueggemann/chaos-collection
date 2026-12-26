# CHAOS COLLECTION: design and build spec

A hilarious 2-player split-screen co-op game. You are a garbage crew. Survive the
shift without the garbage truck exploding. Everything goes wrong.

## Tech
- C++20, CMake, macOS arm64 first (keep it portable). Window, 3D and audio: raylib, pinned with
  FetchContent to tag 6.0 (fall back to 5.5 if it doesn't build). No other dependencies except SDL2.
- **Input: SDL2 joystick subsystem only** (no SDL video). raylib/GLFW ignores pads without a known
  mapping, and the target pad has none on macOS. Use `find_package(SDL2)`; FetchContent if missing.
- No external assets. Models are built from primitives/generated meshes; every sound is synthesized in code.
- `./run.sh` configures, builds (Release) and launches. README covers controls, pad setup, tips.
- Split code into focused modules under `src/` (input, audio, world, truck, player, trash, chaos events,
  fire/fx, render, ui/menus, game/state). No giant single file. Simulation is independent of rendering
  and runs on a fixed 60 Hz step, so it can run headless. Seeded RNG. All tuning constants in one header.

## Controllers: Retro-Bit Tribute64 V2 2.4G (x2)
N64 layout: analog stick, D-pad, A, B, four C buttons, L, R, Z (some versions have ZL/ZR), Start.
There is NO right stick. The dongle may enumerate as a Switch Pro pad, XInput-like pad or generic HID,
and C buttons may appear as buttons OR as right-stick axes.
- Read raw SDL joysticks (buttons, axes, hats). Seed the bindings from SDL's GameController mapping if there is one.
- **Pad setup wizard**: "Push the stick UP", "Press A", ... for stick directions, A, B, Z, L, R, C-up/down/left/right,
  Start. Must accept button, axis direction or hat for each; must handle axes whose rest value isn't 0;
  a prompt can be skipped. Saved per GUID in a config file; runs automatically when an unknown pad joins;
  can be re-run from the menu. Keyboard can always drive/cancel it.
- N64 sticks don't reach full range: calibrate max per axis, sensible dead zone.
- Two identical pads share a GUID: tell them apart by instance ID. Hot-plug: disconnect pauses with a joke, reconnect resumes.
- Keyboard fallback for both players at once (P1 WASD cluster, P2 arrows cluster), so it's playable and testable without pads.
  Pads and keyboard can be mixed. Any device joins by pressing A/Start on the join screen.

On foot: stick move (camera-relative), A grab / drop / feed truck, B throw (hold to charge), Z sprint/dive,
R use (extinguisher spray, slap, bonk), C-left/right rotate camera, C-up honk/taunt, C-down enter/exit truck, Start pause.
Driving: stick steer, A gas, B brake/reverse, Z handbrake, R hydraulic crusher, L drop lift arm, C-up horn, C-down exit.
On-screen prompts must use the N64 button names and colours (A blue, B green, C yellow).

## Core loop
1. Title -> join -> character select -> truck garage -> PICK A PLACE (picture cards, difficulty) -> shift -> results
   (medals, silly stats) -> next place/retry. Six places (sim/places, render/places): each has its own buildings, props,
   ground and one signature mechanic (waves, cows and hay, ice and roof snow, trams). A place opens by score on the one before.
2. A shift is a procedurally generated suburban street route (bends, junctions, cul-de-sac) with 8-14 houses,
   ending at the dump. Target 6-9 minutes. At least 3 shifts with rising chaos and different mood
   (sunny morning; windy autumn/Halloween; night in a thunderstorm).
3. Each house has bins on the kerb. Carry/drag/throw/kick bins and bags to the hopper at the back of the truck.
   Heavy items (sofa, fridge, piano) need both players, or are painfully slow alone.
4. **Anything can be fed to the truck**: gnomes, flamingos, BBQs, mailboxes, lawnmowers, trampolines, fences,
   inflatable pools, satellite dishes, a tuba... Each item has points, a smell/volatility value and a custom hopper reaction.
5. **Truck Stability meter** (shared, big, always visible). Collisions, fire, volatile items (propane tank, fireworks,
   car battery, "mystery barrel", chilli con carne), overfilling and overheating reduce it. Players counteract by
   extinguishing, crushing at the right moment (timed crusher), hitting the engine with a wrench, and tossing out
   volatile stuff before it blows. Zero = 5-second panic countdown with one last-chance fix, then a glorious explosion and game over.
6. Win = reach the dump with the truck intact. Score = trash quota + style/chaos minus resident complaints. Missing the quota
   gives a lower medal, never a loss. Only the explosion loses.

## Driving and autopilot
- Either player can drive; the second can ride shotgun or hang on the back step (and gets flung off on sharp turns).
- **If nobody is in the cab, the truck goes on AUTOPILOT from house to house**: drives slowly along the road, stops at
  each house, beeps, and waits long enough to empty the kerb. It waits while players are loading, leaves after a visible
  countdown (about 20-25 s, shorter in later shifts), gives a warning honk first, and never gets more than about one house
  ahead of the nearest player. It has a name and personality ("GARY-9000") with speech bubbles and passive-aggressive remarks.
  It must never get permanently stuck: detect and recover.
- A player who falls far behind gets a comedic catch-up (catapulted portable toilet, or scooter).

## Things going wrong
Physics-lite: everything in the front yards is destructible or knockable, with bounce, spin and squash.
Fire spreads between flammable things (hedges, bins, fences, trampolines, players' trousers) and can reach the truck.
Extinguishers are on the truck; garden hoses and burst hydrants help too.
Implement at least 12 chaos events, scheduled by a director that paces them (quiet -> build -> peak -> breather),
never stacking unfairly. For example: raccoon ambush from a bin; bin on wheels rolling downhill; angry grandma with a
handbag; dog stealing a bag; goose attack; hydrant geyser launching players; runaway lawnmower; brakes fail; crusher
jams and spits garbage back; escaped inflatable dinosaur; bee swarm; gas BBQ rocket; sinkhole; seagull cloud;
the truck's radio stuck on polka; garbage juice slick; wind gust; lightning.
Player failure is funny, not punishing: ragdoll tumble, get stuck head-first in a bin.
The crew never go into the truck. No permanent death. Co-op friendly fire is slapstick (bonking knocks the other over).

## Characters (at least 6, each with a distinct silhouette, stat quirk, idle animation, voice pitch/gibberish)
e.g. Big Barb (strong, slow), Skinny Pete Moss (fast, flings far, weak), Nana Compost (wrench expert, residents like them),
Sir Reeks-a-Lot (knight in bin armour, fireproof-ish), Gus the Raccoon in a hi-vis vest (raccoons ignore him),
Disco Dumpster Dave (glitter footprints, taunts calm residents). Original characters only. Both may not pick the same one + colour.

## Truck customisation (garage)
Shared, both players can navigate: body style (3+), paint, stripe/decal pattern, horn sound (6+), roof ornament
(giant duck, flamingo, traffic cone, disco ball...), wheels, and a perk part with a trade-off.
Turntable preview, live in-game. Saved between runs. Some parts unlock with medals.

## Look
Bright cartoon 3D: toon/cel shading with 2-3 bands, dark outlines, saturated palette, chunky proportions, big eyes,
squash and stretch, blob or simple shadows, comic text pops ("SPLORCH!", "KABLAM!"), particles (smoke, flies, goo, confetti),
screen shake. Split screen: two viewports side by side with a thick comic divider (top/bottom option), each with its own
camera, third person follow behind the player or truck. An arrow points to the truck when it is off-screen.
HUD readable from a sofa. Target 60 fps at 1080p split on Apple Silicon.

## Audio (synthesized)
Funny sound effects are a headline feature: 30+ distinct sounds with pitch variation: farty squelches, boings, slide
whistles, honks, crusher crunch with random surprise squeak, cat yowl, goose honk, grandma gibberish, per-character gibberish,
truck engine with rpm, reverse beeper, burps from the hopper, fire crackle, record scratch, fail trombone, explosion. Music:
procedural bouncy oompah/ska loop that speeds up as stability drops; polka event version; menu and results jingles.
Limit voices and master volume so nothing clips. Volume settings.

## Testability (required)
- `--headless --seed N --shift N --bots --seconds S`: no window/audio; two bots play; prints JSON summary (outcome, houses served,
  items fed, events fired, truck progress, stability over time, NaN check). Non-zero exit on invariant failure
  (NaN, truck stuck > 30 s, player permanently out of world).
- `--bots` windowed, and `--screenshot-at T1,T2,... --out DIR` with `--scene title|join|characters|garage|shift|results|wizard`,
  writing PNGs and exiting.
- `--pad-debug`: prints connected joysticks with GUIDs and live raw input.
- `--dump-audio DIR`: writes each sound as WAV.
- CTest: headless soak of several seeds x every shift, autopilot with idle players reaches the dump, input binding
  tests (axis/hat/button capture, rest offsets, two pads with the same GUID using SDL virtual joysticks if practical), config round trip.
- Balance target: a lazy idle crew may or may not lose; competent bots should win most shift 1 runs and find shift 3 hard.

## Definition of done
Clean build with -Wall -Wextra without warnings from our code, ctest green, every item above implemented or listed honestly in the
final report as missing, and screenshots of every scene actually looked at and improved until they are attractive and legible.

## The bar: it makes a kid laugh (top priority, added by the user)
The player is a parent playing with their son. The game must have hilarious details all along and slightly chaotic,
funny gameplay. When choosing between realism/depth and a laugh, choose the laugh.
- **Something funny every 10-15 seconds**, even in quiet stretches, and something silly to find in every yard.
- **Messing up is the funniest part**: big tumbles, trousers on fire running in circles, head stuck in a bin with legs
  kicking. Back in control within ~2-3 s, never scolded.
- **The truck is a character**: googly eyes on the cab, chews, burps, farts, hiccups, sneezes, turns green when it eats
  something awful. Distinct reactions per item (tuba: honks for a while; beans: rocket fart boost; soap: bubbles;
  trampoline: spits things up high; disco ball: party lights).
- **Silly details everywhere**: street names, house signs, for-sale signs, bumper stickers, lawn ornaments, residents with
  routines (bathrobe, garden gnome fan, man asleep in a pool), animals with attitude, items with ridiculous names.
- **Visual first**: the son may not read fluently or know English. Jokes must land through animation and sound; keep text
  short and use icons for prompts and goals.
- **Forgiving for a young player**: generous grab/throw assist, a "Kid mode" per player (more assist, shorter stuns),
  and an easy difficulty. One weaker player must never be able to lose the shift alone.
- **Chaos stays readable**: funny, not frustrating. Nothing scary, gory or mean. Running gags and escalation beat randomness;
  vary reactions so repeats stay funny.
- **Toy buttons**: taunt/fart/honk always does something silly, also in menus and while waiting.

## Graphics passes (added by the user: graphics design should be impressive)
After the first complete, playable version there are two separate high-fidelity graphics passes. Each starts from a written
critique of fresh screenshots of every scene and ends with before/after shots. 60 fps at 1080p split must hold throughout.
- **Pass 1, rendering and world**: shadow maps with soft edges, cel shading with rim light and coloured ambient, clean
  consistent outlines, ambient occlusion, bloom on fire and lamps, anti-aliasing, gradient sky with stylised clouds, fog/depth
  haze, colour grading per shift, wet roads and lightning at night, wind in grass and trees, dense and varied houses/yards/props.
- **Pass 2, characters, motion and graphic design**: expressive characters and truck (faces, blinking, squash and stretch,
  secondary motion), layered fire/smoke/goo/explosion effects, scorch marks and tyre tracks, camera work, one art direction
  for logo, fonts, HUD, icons, menus, character select, garage and results, with animated transitions.

## Solo play with an NPC crewmate (added by the user)
One player can play the whole game with a computer-controlled partner.
- Join screen: if only one player has joined, offer "Play with a robot buddy" style choice. The player picks the partner's character
  or leaves it random. Solo uses the full screen, not split screen.
- A second player can take over the NPC mid-shift by pressing Start on a free device (view splits), and the NPC takes over if
  that player leaves or their pad disconnects (offer it in the pause screen).
- The NPC is a useful, funny helper, not an optimal bot: separate from the `--bots` test players, though it may share navigation.
  It collects bins and feeds the truck, comes to help lift heavy items, puts out fires, rescues a stuck player, drives when
  the player is on foot for long or asks, and leaves the cab when the player wants to drive.
- Leaves the fun to the player: doesn't clear a yard alone or hog the cab; roughly 40-50% of the work; paces itself to the player.
- Simple orders, one button (C-right tap when on foot, hold still rotates the camera; pick another if it clashes): cycle
  follow me / collect / drive, with icon bubbles rather than text.
- Comic personality per character: gets distracted by butterflies, proudly brings wrong items (a cat, a garden gnome), naps,
  high-fives, panics at geese, gets its head stuck. Mistakes are funny and never cause a loss on their own.
- Must never get permanently stuck or block the player. Balance a solo shift to be as winnable as a two-player one.
- Tests: headless `--solo` (one bot player + NPC) and `--solo --idle` soaks, plus a handover test (join/leave mid-shift).

## Character look (added by the user: as goofy as the characters in "Dear Passengers")
Match the level and kind of goofiness; do not copy its characters, outfits, logo or assets. Applies to crew, NPC partner,
residents and (eyes especially) animals and the truck.
- **Eyes are the joke**: two huge white glossy spheres, each about a third of the head width, bulging well out of the head
  and past its silhouette, set close together and slightly mismatched in size/height. Tiny black, slightly irregular pupils
  that often point in different directions. Pupils jiggle on impact, track things, cross when dizzy, shrink in panic.
- **Head**: smooth bean/thumb shape that runs straight into the body with hardly any neck or chin; no nose or almost none;
  a small, thin, deadpan mouth. The blank stare while disaster unfolds is the gag; the mouth opens huge only for screams.
- **Body**: soft, pear-shaped, smooth, matte "vinyl toy" surface; narrow shoulders, small belly, short bendy legs, floppy
  arms with big chunky four-finger mitten hands. No visible joints between primitives: use smooth blended meshes
  (metaballs/SDF meshed at start-up, or lofted capsules with skinning), not stacked spheres and boxes.
- **Colour**: some crew are a single saturated body colour (tomato red, slime green, banana yellow, sky blue), others have
  natural skin tones with chunky sculpted hair. On top goes a small, too-serious uniform: hi-vis vest, cap, gloves, boots.
  The contrast between the official outfit and the idiot wearing it is the point.
- **Movement**: floppy and over-committed. Leaning run with knees high and arms flailing, wobble when stopping, limp ragdoll
  when hit, whole body stretches when carrying something heavy. Idle: vacant staring, slow blinks with one eye late.
- **Surface**: soft shading with gentle gradients, rim light and soft shadows suits these characters better than hard cel bands.
  Keep outlines thin or drop them on characters if it looks better; the whole game must still read as one style.
- The six characters must be recognisable by silhouette: vary height, width, headgear and hair strongly.

## Status after graphics pass 2 (2026-12-19)
Done: speed (shared rounded-box mesh, culling, MSAA 2 at High), characters (big mismatched glossy eyes, soft bodies, caps, springs for squash/stretch,
hats and bellies), cartoon fire, explosion (fireball blobs, shockwave, debris, bouncing eye), scorch marks, tyre tracks, own generated font
(src/ui/font_gen.cpp, original, no licence needed), comic UI kit (src/ui/kit.cpp), garage as a real workshop, results screen with a dance routine,
camera avoids the truck and gives knocked-down players a wider view, render-side anger levels 0-3 (Pose::anger, Arms::Fist/Throw/Tug) and
drawPreciousMarker for the neighbour-rage feature (looks only; no gameplay yet).
Open: night/rain at High is about 12 ms, lightning not re-checked, 120 Hz interpolation not verified, real pads and sound by ear untested,
1920 wide windows crash GLFW on the 1512x982 dev display (1800x1012 used instead).

## Neighbour rage: precious things vs. trash (added by the user; build after graphics pass 2)
Taking trash is the job. Taking a neighbour's precious things is funny, profitable and has consequences.
- **Precious items** belong to a house: gnome, flamingo, BBQ, trampoline, tuba, telescope, garden throne... They are worth more than
  trash and marked without text (sparkle and a small heart). Bins, bags and kerbside junk never anger anyone.
- **Rage per house**, shown on the resident: 1 suspicious stare, pupils follow you -> 2 red face, steam from the ears, fist shaking
  -> 3 full rampage. Grabbing raises it a little; leaving the yard, breaking or feeding the item to the truck raises it a lot.
- **Rampage**: the resident chases the thief in bathrobe and slippers, throws slippers, sponges, pancakes, wet laundry, water balloons and hose water (all soft), tugs at the
  carried item (tug of war, mash A), tickles the truck with a feather duster until it sneezes their thing back out (nobody goes
  into the truck), or rides on the outside of the truck and bangs on
  it (small stability loss). Each resident type has their own silly style; Grandma is the boss.
- **Ways out**: give the item back (heart, hug, bonus), outrun them, Dave's taunt, Nana's charm, distract with another gnome, or let
  the truck drive away. Rage cools with time and distance, and they walk home grumbling.
- **Escalation**: several robbed houses form a small mob with feather dusters, pool noodles and a tiny protest sign; at most 3 chasers at once.
- **Fair and kid-friendly**: silly, never mean or scary. Chases last about 15 s, a hit is a short tumble, Kid mode gets milder
  chasers. Rage alone can never blow up the truck. The robot buddy sometimes steals by mistake and runs away screaming.
- **Trade-off must be real**: stealing pays clearly more but costs time, tumbles and stability; a clean, polite run and a
  thieving run should both be able to earn gold. Results screen: "Most wanted" and "Neighbour of the year".
- Tests: rage rises and cools, trash never triggers it, return calms, chasers never stuck or permanent; rerun win rates.

## No real violence (rule from the user, applies to everything)
- No shooting, no guns or gun-like objects, no weapons, no aiming crosshairs. No blood, injuries, pain or death.
- Slapstick only: bonks, splats, tumbles, slippers, water, goo, cushions. Everyone bounces back up at once, unhurt and silly.
- Neighbours throw only soft, silly things: slippers, sponges, wet laundry, pancakes, water balloons. No rolling pins, tools or
  other hard objects; the mob carries feather dusters, pool noodles and tiny protest signs instead of garden tools.
- Neighbours want their things back, never to hurt anyone. Players can't attack neighbours or animals: the wrench is for the
  engine only, and a player's slap is a harmless "boop" between crewmates.
- Animals are cheeky and never harmed. Explosions and fire are cartoon puffs: sooty faces and smoking trousers, nothing worse.
- This rule overrides anything above that conflicts with it.

## Practice yard (added by the user: try out the commands before the real game)
"a tutorial screen once the gamepad is configured, where each player can test out what the different commands are". Later: "should just be
quick, like 1 minute, nothing crazy. There's not really rewards needed. Maybe a little bit of funny stuff."
- **About one minute in all**, small to build. After a newly set-up pad and character select, once; later from the main menu. START skips it.
- One simple fenced yard with the real simulation, controls, characters and truck; nothing can be lost. Split screen with two players.
- Each player sees a drawing of their own pad (or keys) with their saved mapping. Whatever is pressed lights up with its icon for what it does.
- Two short steps, free order within each, every command ticks itself off when used: **on foot** (move, grab/feed A, throw B, dive Z, spray R,
  honk C-up), then **in the truck** (climb in C-down, gas A, brake B, crusher R, lift L, horn C-up). With two players one starts in the truck, then
  they swap. If a command isn't found for a few seconds, its button pulses. Pictures, hardly any words.
- All ticked, skipped, or after about 90 seconds: on to the game. No medals, scores, ghost characters or cooperative tasks.
- A little fun: the normal silly sounds and reactions of the game, and Boss Bruno asleep in a deckchair who wakes up at every honk.
- Tests: finish by scripted input on pad and keyboard, skip, one and two players, pad disconnect; headless shift results unchanged.

## Button prompts (added by the user)
"when a gamepad is connected, we should show the actual keys on the gamepad. when we play with keyboard it should show the keyboard keys"
- Every prompt shows the device that controls that player, per player in split screen, and switches at once when the device changes.
- Pad: real Tribute64 labels, colours and shapes. Keyboard: keycaps with that player's real keys, as printed on the user's layout.
- Applies to the HUD, menus, pause, garage, results, phone screens, practice yard, hints and every text that names a button.

## More fun and chaos in play (added by the user: "we need something more fun and chaotic happening during the gameplay")
Measured: a shift already has 35-50 small events, one every 12-16 s, but they are small, short, often off screen and unconnected. So: fewer
random pings, more BIG moments the player sees, causes, and can make worse or better. Quality of laughs, not event count.
- **Set pieces**: 8-10 new ones, 2-3 per shift plus one finale near the dump, each 15-40 s, filling the screen, changing the street and
  what the players do. Build-up (a sound, a shadow, a wobble) -> blow-up -> silly aftermath that stays visible. Ideas, pick the funniest:
  a giant rubber duck rolling down the street; the truck overeats and burps everything back in a fountain; a trampoline delivery gone wrong, so
  everyone and all bins bounce; a foam flood from a washing machine, with sliding; a runaway ice-cream van chased by the whole
  neighbourhood; an inflatable castle that takes off with someone hanging on; a magnet that sticks all metal bins to the truck (and the robot);
  garden gnomes on the march to free a gnome; a pudding lorry; a goose parade that ignores traffic; low gravity from a leaking helium tank.
- **Chain reactions**: simple general rules instead of scripts: foam makes slippery, wind moves light things, bouncy things launch, beans
  make gas, gas plus fire makes a (cartoon) rocket truck, animals follow food, magnets pull metal. Events should set each other off; things
  the players do (throw, feed, honk) must be able to start, steer and end them.
- **Player toys**: a few found items that are fun to use at once, e.g. leaf blower, plunger, banana box, whoopee cushion, megaphone.
- **The truck reacts big**: wrong food has a clear, strong, short effect (hiccups hop the truck, chilli gives a flame burp, soap blows bubbles).
- **Pace**: first laugh within 15 s of the shift, for a player who does nothing too; first set piece within 60-90 s; then calm - build - peak, with
  real quiet gaps. Never two set pieces at once unless one causes the other. Stay in view: start near the players, camera gives a short look, no lost control.
- **Fair**: chaos costs a laugh, rarely the shift. Control is back in 2-3 s. Kid and easy mode: as much chaos, fewer penalties. No violence, nothing
  mean or scary. Fits with phone calls: none starts during a call or the 10 s around it.

## Feedback after the user's first full shift (2026-12-19), binding
"the character bumps/slips on a lot of things. the goose is very annoying and I'd love to be able to lift trees, light posts, houses and throw
them in the garbage truck too, for extra sillyness"
- **Steady feet**: falling over is a rare, clear joke, not the normal state. Walking into small things pushes them aside; into big things you slide
  along. A human-controlled player falls only for a visible, big reason (set piece, dive, own mistake with a puddle while sprinting), at most about
  once per 45 s on average and never twice within 12 s; control is back in 1.5 s; what they carry stays in hand unless the joke is about it.
  Walking (not sprinting) through puddles only wobbles. Measured before: 152 tumbles per 9-minute shift for two.
- **The goose is a funny guest, not a pest**: at most one visit per shift outside set pieces, short, announced by a honk; it does something silly
  (steals a hat, marches along, sits on the truck) and never knocks a player down, blocks or makes them drop things. One honk, boop or any food sends
  it off happily, or makes it a friend that helps. The same test for every other pest: annoying twice is too much.
- **Lift anything**: trees, light posts, street signs, hedges, parked cars, sheds and whole houses can be pulled out and fed to the truck. People never go in: the sunbather's parasol, the lifeguard tower and the ice-cream kiosk stay where they are. Anywhere else the thing goes and the person stays: the stall keeper, the café guest and whoever waits for the tram are left standing on the spot, waving, and nobody is at the windows of a house that is being carried off.
  So can nearly all other scenery of the six places (cones, benches, snowmen, boats, market stalls, tractors, even the windmill): `upSpot()` says how heavy each
  piece is and how large it looks on the shoulders. Fixed: puddles, the dump and its gate, the pier, flags over the road. Cows and hens can be carried and
  tossed too, but the truck never eats an animal. Preview: `--scene liftshow --shift N`, `--scene cowlift`; quick test: `chaos_tests --lift`.
  Same button as always (grab; hold for big things) with a strain animation, wobble, then POP. Size shows: tree and post alone (waddling under
  it), house with both players or the robot, or alone with a long funny struggle. Roots, cables, a bath and a surprised resident in the tub stay behind; the
  house keeps its lights on, curtains twitch, someone waves from the window. The truck opens its mouth absurdly wide, gulps, bulges in the shape of
  the thing, burps out a door, a roof tile or a bird's nest. The place stays empty; residents react funny, nobody is hurt, they settle in a tent.
  Big things are worth a lot but fill the truck fast; a house is the highlight of a shift, not routine.

## Zero gravity (added by the user: "a secret zero gravity mode where everything is flying around and it gets super chaotic")
- **Secret and rare**: one shift in four or so (never two running) a purple button, DO NOT PRESS, turns up on the pavement by a stop. Nobody has to press
  it. It comes to at most three stops and works once a shift. The robot buddy never presses it.
- **Everything floats**: houses, trees, scenery, the truck, neighbours, animals and all loose things. GARY does not drive, nothing hurts the truck, no
  hunger, no phone calls, set pieces or mini games. Nobody can fall over.
- **Swimming**: stick to paddle, hold the sprint button to go up, tap it for a stroke, let go to drift down. Grab and throw work as always; a thrown thing
  sails straight, and in the hopper it is a SPACE SNACK. About every ten seconds a great WHOOSH shuffles everything.
- **The way back**: a green button hangs over the street, with a beam and an arrow to it. It does nothing for the first 8 s; after 75 s GARY does it himself.
- Preview: `--scene zerog` (`CC_ZG=button|away`), quick test: `chaos_tests --zerog`.

