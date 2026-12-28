# CHAOS COLLECTION

A cartoon co-op garbage-crew game for two players on one screen (split screen), or one player plus a robot buddy.
Drive the garbage truck or walk behind it, feed it every bin, gnome, flamingo and barbecue in the neighbourhood,
put out the fires you start by accident, and reach the dump without the truck exploding.
Only the explosion loses. Everything else just makes the neighbours complain.

![The title screen](docs/screenshots/title.jpg)

<table>
<tr><td width="50%"><img src="docs/screenshots/maple-street.jpg" alt="Maple Street: something always lands on the lens"><br><sub>Maple Street: something always lands on the lens</sub></td><td width="50%"><img src="docs/screenshots/trash-dash.jpg" alt="Trash Dash, one of the sudden mini games"><br><sub>Trash Dash, one of the sudden mini games</sub></td></tr>
<tr><td width="50%"><img src="docs/screenshots/seagull-bay.jpg" alt="Seagull Bay: swim, splash, get swept away"><br><sub>Seagull Bay: swim, splash, get swept away</sub></td><td width="50%"><img src="docs/screenshots/bumper-bins.jpg" alt="Bumper Bins on the bouncy castle in the sky"><br><sub>Bumper Bins on the bouncy castle in the sky</sub></td></tr>
<tr><td width="50%"><img src="docs/screenshots/pumpkin-farm.jpg" alt="Pumpkin Farm Lane"><br><sub>Pumpkin Farm Lane</sub></td><td width="50%"><img src="docs/screenshots/frostbite.jpg" alt="Frostbite Village, with a small barbecue problem"><br><sub>Frostbite Village, with a small barbecue problem</sub></td></tr>
<tr><td width="50%"><img src="docs/screenshots/night-market.jpg" alt="Neon Night Market"><br><sub>Neon Night Market</sub></td><td width="50%"><img src="docs/screenshots/phone-call.jpg" alt="Characters call your real phone"><br><sub>Characters call your real phone</sub></td></tr>
</table>

## Six places

Pick one on the PICK A PLACE screen (after the truck garage). The next place opens once your best score on the one before
reaches its target (1000 on Maple Street, then +200 per place); the card shows the target and how close your best try got.

| # | Place | What makes it different |
|---|---|---|
| 1 | Maple Street | the suburb: hedges, gnomes, barbecues, raging neighbours |
| 2 | Seagull Bay | beach huts on stilts, a pier; waves wash over the road every ~30 s (and once a giant friendly whale), thief gulls (honk!), soft sand |
| 3 | Pumpkin Farm Lane | farmhouses and barns; cows wander onto the lane (honk or shove), gusts roll hay bales, mud slows you |
| 4 | Frostbite Village | snowy chalets; ice you slide on, roof snow that slides onto the yard (snow hats), a runaway snowball |
| 5 | Neon Night Market | shops, stalls and neon; a smiling tram with barriers, it scoops up whoever stands on the rails for a free ride |
| 6 | Thunderstorm Hill | the old night street: rain, lightning, the most chaos |

The pictures on the cards are drawn by the game (`zsh tools/make_thumbs.sh build/chaos`, then rebuild) into `assets/thumbs`.

C++20, raylib 6.0 (fetched by CMake), SDL2 for the controllers. No external assets: every model is built from
primitives and every sound and tune is synthesized at startup.

## Run it

```
./run.sh                 # configure + build (Release) + launch
./run.sh --fullscreen    # extra args go to the game
```

Needs: Apple clang / a C++20 compiler, CMake >= 3.20, SDL2 (`brew install sdl2`). raylib is downloaded by CMake on the
first build. Nothing is installed system-wide.

## Controls

The game is made for two Retro-Bit Tribute64 V2 pads (2.4G dongles, N64 layout). Keyboard works for both players at
once, and pads and keyboard can be mixed.

| Action | N64 pad | P1 keys (WASD) | P2 keys (arrows) |
|---|---|---|---|
| Move / steer | Stick | W A S D | Arrows |
| A: grab, drop, feed the truck (driving: gas) | A | F | . |
| B: throw (hold to charge), brake / reverse | B | G | / |
| Z: sprint / dive, handbrake | Z | Left Shift | Right Shift |
| R: use (extinguisher, slap, wrench at the hood, crusher at the hopper) | R | E | O |
| L: lift arm (near the hopper or in the cab) | L | Q | U |
| C-up: honk or taunt | C-up | R | I |
| C-down: get in / out of the truck | C-down | C | K |
| C-left / C-right: swing the camera left / right, like the N64 classics (tap C-right in solo: change buddy order) | C-left / C-right | Z / X | J / L |
| Start: join, pause, take over the robot buddy | Start | Tab | Enter |

One person at the keyboard can use both columns at once (plus Space to grab); the keys are only split when a second person
joins with the arrow keys. In menus: arrows or WASD, Enter/Space/F to confirm, Esc to go back, or the mouse. In a shift Esc
pauses. Every screen shows the buttons of the device in use: each half of a split screen its own player's, menus the one
touched last. Key caps show the letters of your keyboard layout.

Menus: stick or D-pad to move, A to pick, B to go back. In every menu the toy buttons (Z, L, R, C) do something silly.

Stability is the big green bar with the truck's face on it. Collisions, fire, volatile stuff (propane, fireworks,
chilli) and a truck that has gone hungry for too long drain it. Crush at the right moment, spray fires, whack the
engine and toss volatile things out to keep it up.

If nobody is in the cab, GARY-9000 (the truck) drives itself from house to house, honks a warning and leaves after a
countdown. Catch up in time and feed the hopper at every stop.

## Pad setup

A pad it does not know starts the **pad wizard** when it joins: push the stick up, press A, B, Z, L, R, the four C buttons and Start.
Buttons, axes and hat switches are all accepted, axes with a non-zero rest value are handled, a step can be skipped
(Esc on the keyboard) and the result is saved per pad. Re-run it any time from the title screen (PAD SETUP).
Two identical pads (same GUID) are told apart and get separate profiles.

`./build/chaos --pad-debug` prints every attached pad with the raw buttons/axes/hats and what the game makes of them.
Unplugging a pad pauses the game with a joke; plugging it back in resumes (or hand the seat to the robot buddy from
the pause menu).

## What a shift is about

- **The hungry gate.** The dump gate wants to see bins (the counter beside the route bar). Arrive too skinny and a giant boot kicks the truck back down
  the street. Gary alone is let through on his third try, for a bronze medal at most.
- **Truck health.** The bar shows what hurts the truck (FIRE, HUNGRY, BUMP ...). At zero the engine needs three whacks at the hood before the time is up.
  After an explosion the screen says why, and what helps.
- **Tips.** Each player sees the most urgent thing as a card with picture and button, and a marker over the place to go. When something burns, the red
  bottles on both sides of the truck glow.
- **Everything can be beaten.** Dino: three boops, kicks or throws. Bees: three honks or a spray. Thieves: tickle. Mower: boop. Gulls: honk. Hose: two boops.
  Sinkhole: throw something in. Angry hug: wave. Jammed crusher: three whacks at the hopper.
- **Crew jobs, chaos levels, twists.** Small jobs with a timer (three in a row turn the truck golden), chaos that rises from level 1 to 5, and every shift
  has a surprise rule: BOING DAY opens the session (everything bounces, and a bounced shot into the truck is a TRICK SHOT), then others such as
  MOON DAY or SHY BINS. After shift 3 the NIGHT SHIFTS go on for ever.
- **Whole houses.** Hold the lift button at a house until it pops out, carry it through everything and feed it to the truck. The family underneath simply goes on living there (seven different families, ring their doorbell). The truck needs 45 seconds to digest a house.
- **Wonders.** Ten little happenings react to what you do, 5 to 7 of them per shift: houses with eyes, a sneezing tree, a whale in the lawn, a zebra that was a zebra crossing, and more. Stand still sometimes.
- **Secrets.** Lift sheds, cars, trees, bushes, lamps and signs: 27 small scenes hide there, 10 more surprises live in the street, different every time.
  SECRETS in the title menu is the book of what you have found.

## A secret

Now and then a purple button turns up beside a stop. It says DO NOT PRESS. `--zerog` makes sure it is there.

## Mini games

**MINI GAMES** in the title menu plays nothing but mini games, one after the other: pick the crew, pick the fighters, go. Six games make a cup. Every
place is worth points (5, 3, 2, 1), the last game counts double, and then somebody stands on the top step. The next cup starts with the games you have not seen
yet. Pause has SKIP THIS GAME. Two players, or one and the robot; GARY and Granny always play along.

In a normal shift they turn up by themselves: up to three times the street holds its breath and everybody competes for half a minute. Afterwards the
shift goes on exactly where it stopped. There is nothing to lose, only points (and a prouder truck if one of you wins). Settings > MINI GAMES switches
these sudden ones off.

| No. | | |
|---|---|---|
| 0 | **TRASH DASH** | A kart race down the very street you are working in. You only steer; yellow arrows make you fast, ramps make you fly, purple bins hide turbo beans, banana peels, a tuba and a bubble that takes one hit for you. Mind the rolling tyres. |
| 1 | **BUMPER BINS** | Bump the others off a bouncy castle in the sky. It shrinks. Whoever gets the pill becomes a giant. |
| 2 | **IT'S RAINING TRASH** | Catch things with the basket on your head. Trophies count triple, green bags stink. Five in a row and everything counts double; then the wind comes up, and at the end it rains trophies. |
| 3 | **STINKY POTATO** | Don't be the one holding the bag when it goes SPLOOSH. Every round has a rule of its own: ice rink, turbo feet, and the last bag counts double. |
| 4 | **SAUSAGE SPIN** | Jump over a giant sausage that turns faster and faster, and dodge the mustard it squirts. |
| 5 | **PUMP IT UP** | Hammer the button until both your balloons go KA-BANG. In a turbo every push counts double. A hedgehog on the balloon? Hands off! |
| 6 | **WOBBLY WAFFLES** | The floor is breakfast. Every waffle takes two bites, then it drops. Butter makes you fly, and somebody up there has a giant fork. |
| 7 | **COLOUR PANIC** | Run to the colour on the sign before all the others fall away. Do not trust the sign completely, and remember the colours: once the lights go out. |
| 8 | **CHICKEN CHASE** | Catch chickens. They live on your head now. The golden one counts triple. A fox steals from the tallest tower: catch it and the chicken is yours. |
| 9 | **SPLAT THE MAT** | Paint the floor in your colour, over everybody else's. Buckets make one giant splat. A cleaning robot wipes it all up, unless you give it a push: then it paints for you. |
| 10 | **MUSICAL TOILETS** | The music stops, everybody sits. There is always one toilet too few, and one of them bites. |
| 11 | **GNOME ALONE** | Steal three cookies behind the giant gnome's back. When he turns round: freeze. Or wear a cardboard box, that fools him once. |
| 12 | **SPLASH DASH** | A race down a giant waterslide in the sky. You slide by yourself; steer, take the inside of the curves, overtake, torpedo the others out of the way, and ride the big wave when it comes from behind. |

`./run.sh --party` starts the mode right away (`--mini N` picks the first game); `./run.sh --mini N` is a shift that soon turns into that game.
A new one needs two files of its own, see `src/sim/minis/mini_ext.hpp`.

## The sea at Seagull Bay

The sea is for swimming: walk in, and you wade, then swim. The current pulls you along the shore and a little out, big waves carry you back in.
Z is a strong stroke, B splashes your partner. Whoever is swept too far out gets a lift home from a dolphin taxi.

## Practice yard

After a new pad (or the keyboard) is used for the first time, every player gets about a minute in a fenced yard: first the moves
on foot, then the truck (two players swap). The pad drawing lights up whatever is pressed, a command ticks itself off when it has
been used, and a button that isn't found for a few seconds pulses. Start skips. Any time again: PRACTICE in the title menu, or
`./build/chaos --practice` (add `--solo` for one player). Nothing can break there.

## Playing solo with a robot buddy

On the crew screen choose PLAY ALONE WITH THE ROBOT (it is preselected). In your very first shift an arrow and one short line show where
to go and what to press. Solo is one full-screen
view. The buddy follows you, collects, or drives, and does roughly 40-50 percent of the work. Tap C-right to cycle its
order (follow / collect / drive). A second player can take over the buddy at any time by pressing Start on a free
device; the view then splits. If a player leaves or a pad disconnects, the buddy takes over that seat.

## Neighbour rage (and why nobody gets hurt)

Residents love their trash cans. They do not love their precious things (marked with a sparkle and a heart): feed
one of those to the truck and the owner goes from a long stare, to a red-faced steaming fist-shake, to a full
rampage after you. A rampager can grab what you carry for a tug of war, tickle the truck with a feather duster
until it sneezes their stuff back out, or ride the back of the truck. Ways out: give the thing back (best), outrun them, taunt with Dave, charm with
Nana, drop a decoy gnome, or just let the truck drive off. They cool down with time and distance. At most three
neighbours chase at once; a second angry house starts a small mob.

The whole game is strictly cartoon: no violence, no weapons, no shooting, no blood. Neighbours only throw soft silly
things (slippers, wet sponges, pancakes, wet laundry, water balloons), the mob carries feather dusters, pool noodles
and tiny signs, and a hit is a funny tumble after which you pop straight back up. Players cannot hit neighbours or
animals: the wrench is for the engine only, and the slap is a harmless BOOP between crewmates. Animals are cheeky,
never harmed. Fire and the big explosion are comic puffs.

## The phone: characters call you

Now and then a character takes out a telephone (or a banana) and rings **your real phone**. Pick up and talk: they ask what to do,
you answer in your own words, and after you hang up the street looks different. While you talk the whole game stands still
and makes no sound: the voice comes from the phone, and only from there.
Expect about three calls a shift (at most three in the first, five later), never in the middle of something exciting. Every answer is a good answer,
and nothing bad happens if nobody picks up: the character then decides alone, in the silliest way.

**Setting it up** (title screen > PHONE, and once before the first shift; PLAY WITHOUT PHONE skips it)

1. Phone and computer in the same Wi-Fi. Scan the code on the screen with the phone's camera.
2. The browser shows a warning about the certificate. That is expected: the computer makes its own certificate, and no authority
   has signed it. iPhone: *Show Details > visit this website > Visit Website*. Android: *Advanced > Proceed*.
   Only do this for the address you just scanned from your own screen. It is needed once per phone and address.
3. Tap the green phone and allow the microphone. The voice loads now; the bar shows how far it is. You can start playing meanwhile.

Keep the page open and the phone unlocked: a web page can't ring in the background. The very first time needs the internet (Python
packages, then the voice model after the phone has connected) and at least 5 GB of free disk space. All of it goes into
`~/Library/Application Support/ChaosCollection/phone`; delete that folder to get rid of it. Nothing is installed system-wide.

**On the call**: say what you want, or tap a picture on the phone. START (or the red button on the phone) hangs up.
After you have chosen they answer what you say, so chat with them a little. The police may ask whether everything is fine in your
street: think about it before you say yes. The reporter wants a **photo of your TV**: tap *Take the photo!*, point the phone at one of
the three pictures and snap. Your photo lands on the front page (and stays on your phone).
Everybody speaks English. Settings > PHONE CALLS switches the feature off.

**Between calls the phone helps out.** Four buttons do something in the street: HONK the truck's horn, a RAIN cloud that puts out fires, a PARCEL
on a parachute, and a DISCO that calms cross neighbours. They cost stars, which fill up by themselves. In a mini game the phone turns into a stick
and a button, and whoever holds it takes over GARY's place: that makes three players.

<img src="docs/screenshots/phone-gadgets.jpg" width="240" alt="Four gadget buttons on the phone"> <img src="docs/screenshots/phone-stick.jpg" width="240" alt="The phone as a stick in a mini game">

**Privacy**: the voice runs on your computer. Photos never leave the phone. What you say travels only between phone and computer in your own network, encrypted; it is
not recorded, not written to disk and not logged. The page is reachable only with the secret address in the code, which changes with
every start. The server starts with the PHONE screen and ends with the game.

| Trouble | What helps |
|---|---|
| The page does not load | Same Wi-Fi? Guest networks often keep devices apart. If macOS asked whether Python may accept connections, the answer must be *Allow* (System Settings > Network > Firewall > Options). A VPN can block it too. |
| Game sound stutters or hangs | The game writes `sound.log` next to its settings: which output, how many frames per block, every hiccup. If the sound card stops asking for sound it is started again after a second by itself. |
| It does not ring | Page open, phone unlocked, volume up (use the test ring on the page). About three calls per shift, the first after a minute or so. |
| The warning comes back | The computer got a new address in the network. Accept it again. |
| "All telephone lines are busy" | Another copy of the game is running. |
| "The computer is too full" | Less than 5 GB free. |
| "The telephone was left at home" | This copy of the game has no `phone/` folder next to it. `CC_PHONE_DIR` can point to it. |
| No phone at hand | `./run.sh --phone-fake` (there is no code to scan in this mode): **P** connects, picks up and hangs up, **1 2 3** decide. |

More for developers: `docs/PHONE.md` (the contract) and `phone/server/NOTES.md`.

## Tips

- Kid mode (per player, press L on the character screen) makes everything more forgiving, and so does the Easy difficulty.
- One weak player can never lose alone. Only the truck exploding ends a shift.
- Heavy things (sofa, fridge, piano) are painfully slow alone. Two people, or a throw, work better.
- Feed the truck regularly. A hungry truck gets grumpy, and it is not bluffing.
- Honk and taunt at the neighbours. It is always a good idea, in a bad way.
- Medals unlock garage parts. Better medals, sillier trucks.

## Command line

```
./build/chaos [options]
  --fullscreen                     --width W --height H     --no-vsync     --no-audio
                                   (F11 or Alt+Enter toggles fullscreen; windows larger than the screen are fitted to it)
  --config-dir DIR                 config and pad profiles (default ~/Library/Application Support/ChaosCollection)
  --pad-debug                      live pad readout (--seconds N to stop by itself)
  --dump-audio DIR                 render every synthesized sound to WAV files
  --scene NAME                     title|join|join2|characters|select|garage|levels|thumb|settings|wizard|solo|shift|boom|results|chars|
                                   phoneqr|phonesetup|phoneready|phoneerror|phonering|phonecall|phonesplash|phonefx|
                                   swim|dolphin|gadgets|party|mini_cup|mini_<name> (race, bumper, rain, potato, sausage, pump, waffle,
                                   colour, chicken, paint, toilet, gnome, slide)
                                   (CC_SIT=0..11 picks the situation, CC_OPT=0..2 the answer, CC_SAY=text other words)|practice|practice1
  --practice                       straight into the practice yard with the connected pads (else WASD keys); --solo: one player
  --out DIR --screenshot-at T,T    save screenshots (seconds) from a scene and exit; prints frame-time JSON
  --quality 0..3                   Low|Medium|High|Ultra (shadows, MSAA, SSAO, bloom, grass density); also in Settings > GRAPHICS.
                                   Until you pick one yourself the game lowers it (and says so) if it cannot hold 60 fps
  --render-scale PCT               internal resolution 50..200% of the (Retina) window; also in Settings > RENDER SCALE
  --hidpi / --no-hidpi             native Retina rendering (default on for the live window)
  --bots [--bot-seconds N]         windowed: let scripted bots play (and exit after N seconds)
  --party                          straight into the mini games mode (--solo: with the robot; --mini N comes first)
  --mini 0..12                     a shift that soon turns into this mini game; --minis: mini games in --bots and --headless runs as well
  --zerog                          this shift surely hides the secret button (see A secret)
  --phone-fake                     a pretend phone: P connects, picks up and hangs up, 1 2 3 decide, 4 5 6 7 are the gadgets. With --bots or --headless the
                                   answers come by themselves (seeded); without it headless runs have no calls
  --bench SECONDS                  plays --scene from a fixed seed in a hidden window and prints the time per picture and the longest ones;
                                   --bench-paced runs it at 60 Hz with the sound mixer on, silently. All scenes: tests/bench.sh build/chaos
                                   CC_AUDIOLOG=1 prints what the sound card saw (gaps, underruns) at the end
                                   CC_FPSLOG=1 prints pictures per second every 5 s (at most 60, 30 during a call)
  --headless                       no window; combine with --bots | --idle | --solo | --handover; prints a JSON summary
        --seed S --shift 1..6 --difficulty 0..2 (easy/normal/hard) --seconds N --chaos X --skill 0..1 --expect win|lose
```

Headless examples:

```
./build/chaos --headless --bots --seed 11 --shift 2 --seconds 1200      # two bot players
./build/chaos --headless --solo --seed 11 --shift 3 --seconds 1200      # one scripted human + robot buddy
./build/chaos --headless --idle --chaos 0 --seed 5 --shift 1            # nobody plays: autopilot must still finish
```

The JSON contains win/lose, houses served, items fed and the robot buddy's share, damage by cause, minimum
stability and the comedy metrics (funny beats per minute and the longest quiet gap).

## Tests

Hidden runs (`--out`) and bots never read or write the player's own settings unless `--config-dir` is given. Menus are tested
by playing them with scripted keys, mouse and pads (needs a graphics card, so not part of ctest):
`tests/menu_walk.sh $PWD/build/chaos /some/empty/folder` runs the scripts in tests/menus.

```
cd build && ctest        # unit tests, audio dump, and seeded headless soak runs for all six places
```

The soak tests check win rates for bots, solo play and mid-shift handover, that autopilot always finishes, and that no
run produces NaNs, stuck trucks or players outside the world. The phone is tested without Python or a phone: limits of the director, every
situation with every answer, the freeze, and the connection to a stand-in server. By hand, with the real server and its stand-in voice:
`CC_PHONE_SERVER_FAKE=1 CC_PHONE_DIR=$PWD/phone build/chaos_tests --phone-server URLFILE 5`, then open the address in URLFILE.

## Layout

```
src/core    tuning constants (tuning.hpp), maths, rng, helpers
src/sim     deterministic 60 Hz simulation (no rendering), AI, autopilot, chaos events, summary
src/render  toon renderer: models from primitives, scene, particles, HDR targets and post-processing
src/audio   synthesized sound effects and music
src/input   SDL2 joysticks, keyboard devices, pad profiles and the capture wizard
src/ui      HUD, menus drawing helpers, fonts
src/phone   the line to the phone: child process, messages, calls (phone/ holds the server and the page)
src/app     app loop, menus, config, headless runner, tools
tests       unit tests and soak scripts
docs        DESIGN.md, PHONE.md
```

## License

[MIT](LICENSE). The libraries and voice models that are downloaded when you build or play keep their own licenses.
