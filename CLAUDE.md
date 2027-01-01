# Andx Core (Andx_Core)

Shared scripts of Andx' vehicle mods (KAT1, LKW 2t mil, Fennek, Andx Trailers).

- **Prefix** `Andx_Core`, addon ID `FF96AC6B3F21D326`, seed for resource IDs `Andx_Core:`. Never change them after the first release
- **Depends on the base game only.** Nothing here may name a vehicle or the Bundeswehr Mod: what differs is an attribute in the prefab
- A public class or attribute is a promise to all mods: rename or remove it only together with them

## Moving something here
1. From the simplest to the largest, one topic at a time.
2. Compare the copies in all mods first and take the best state of each.
3. Move it, switch the mod, remove its copy.
4. Test: the Core alone with `validate`, then with the mod in the game, with a control run where possible. Go on only when that is done.
5. The versions with the Core become 2.0 for all three mods: new names and saves that no longer load are allowed until then, not afterwards. A component whose state is saved brings its serializer along, in the same file.
6. A vehicle mod that uses the Core can only be published after the Core is on the Workshop.

## Release
GitHub first, then the same commit on the Workshop under the same number. Only when asked.
1. Changes at the top of `workshop/changelog.txt`, merge into `main`. `validate` the scripts for every platform (`validate PC`, `XBOX`, `PS4`, `PS5`), server test with the vehicle mods and `-Car swap`.
2. GitHub release: tag `v1.2.3`, title `1.2.3`, text from the changelog.
3. Check out the tag, `start`, `check`, publish with the texts from `workshop/`, then `check package`. There is nothing to import: a package of some hundred kB or less is right here.

Before vehicle mods that need something new from it.

## Trailer: options if the joint is not good enough
Today: a joint, the trailer belongs to whoever owns the truck, server and driver both simulate both. **Keep it unless a test shows a problem.** Nothing below is built or tested here; it comes from two posts in `#enfusion_physics` on Discord (27 October and 16 November 2026). The first recommends what we do, the second got a tow truck working on a dedicated server without joint and without handing the trailer over.

**Test first:** dedicated server, driver with about 50, 100 and 150 ms ping, logged every frame. Look at the truck (is the driver set back?) and at the gap of the coupling separately. So far there was only a local server with one client.

1. **Only the coupling jumps: raise the movement tolerance** of the network movement components of truck and trailer, so that the server corrects less often. Smallest change, prefabs only. Which attribute it is has to be looked up.
2. **Still jumps: draw the trailer on the coupling**, only on the driver's machine and only the picture, not the body. Hides the jumps (up to 19 cm, see Lessons) and leaves the physics alone. How to move only the picture is open.
3. **The truck itself is set back: only the server moves the trailer.** No joint, no `FollowOwner()`, and no force on the truck: according to the post that is what sets the driver back, more with higher ping.
   - Forces on the trailer only: spring and damper pull the eye to the coupling, a second control holds the height of the drawbar, the angle to the truck stays limited (`LimitAngle()`).
   - Collisions between truck and trailer have to be switched off separately, today the joint does that.
   - Needs option 2 as well, or the trailer trails behind by speed times ping: 1 m at 36 km/h and 100 ms.
   - Gain: no joint on the client, so the crash when the truck changes hands has no cause any more. Price: the truck no longer feels the trailer (pulling, braking, pushing), the fifth wheel needs its limits for nodding and leaning rebuilt, and everything measured with the joint has to be tested again.

## Lessons
- Port of the Workbench tool: 5796 (Fennek 5775, KAT1 5790, LKW 5794, Trailers 5798).
- `tool cat scripts/Game/...` reads a script of the game into `cat.txt` in the profile folder.
- Truck and trailer of two mods in one Workbench: an empty addon that depends on both, both folders in `-addonsDir`. If `find` does not show the prefabs of one, its cached entries are ignored: `touch` its `.et.meta` files and start again (seen twice, cause unknown). The test tools keep their state apart: send `stop` to both, or driving and camera stay dead without a message.
- `slot "x z"` asks a depot's parking slot whether it is taken. With a KAT1 5 t with canvas: 50 script errors without `Andx_CoreDepotSlot.c`, none with it.
- `reload` may answer "Compilation failed" right after a file has come back; `validate` tells the truth.
- `LimitAngle()` holds a trailer at its largest angle in reverse. The truck then pushes it sideways over its tyres: it also has to be kept upright, or one with a centre of mass 0.9 m high tips over (field kitchen, both trucks). Removing only the turn outwards was not enough, it kept creeping.
- Joints: `Physics6DOFJoint.SetAngularLimits` wants radians. Given degrees it holds nothing, without an error: a push tipped the trailer by 22 degrees instead of 4. Test a limit by force, driving alone looked right.
- **A joint must not exist on a client while messages from the server are handled.** When the truck changes hands (somebody else drives, the driver gets out) the client's body turns kinematic at that moment, and the game crashes with an access violation in the next step of the physics if a joint still holds it. Checking every frame comes too late, and so does leaving out `Destroy()`. The client makes the joint in `EOnSimulate` and drops it in `EOnPostSimulate`; the server keeps its joint so that parked trailers can sleep.
- **Truck and trailer have to change hands in the same step** (`FollowOwner()`). Handed over 0.25 s later, the trailer stood on the client's own brakes for 8 frames while the truck rolled on: a gap of 15 to 35 cm after the driver got out, now below 5 cm (five server tests, measured every frame)
- While driving, the coupling still jumps up to 19 cm on the driver's machine for about half a second, now and then: the engine sets truck or trailer back by one frame when the server corrects it, each for itself, and smooths it out. Not from our script, no remedy known. To see such things log every frame, twice a second misses them
- `FIXEDFRAME` is not every step of the physics, `SIMULATE` is.
- Support wheel with a crank: `m_sCrankSignal` and `m_fCrankTime`. Left alone, the wheel comes down first and is then wound out; coupled, it is wound in first. An empty signal leaves out the crank.
- A soldier standing in the way holds the trailer 13 cm off the coupling until they step aside. Test tools: move them away before measuring.
- Points of a joint count from the centre of mass of each body.
- `variant "prefab component attribute value"` changes a prefab for the session, `joint "x z radius [push]"` measures a coupled trailer. Tested with a KAT1 5 t and the MiV 85 (2.9 t): gap at most 2 mm up to 31 km/h, in bends and in reverse, jaw and fifth wheel alike. The LKW 2t mil pulls it as well (2.6 mm at 27 km/h). There is no real semitrailer yet, the fifth wheel was tested with the MiV.
- `where "x z radius [0/1]"` lists vehicles of any mod with speed and handbrake; `pick` of a mod's own tool finds only its own. 0 or 1 sets the handbrake of the closest one, but the wheels of a vehicle that was winched before stay free: use fresh vehicles.
- Test on a server: `pwsh -File ../kat1_testserver/run.ps1`, with `-Quick` in a minute. A prefab spawned there needs its ID in front of the path, or the client builds the base of it and is thrown out.
- The Core has its own `Car.conf` (saved games) and `Edit.conf` (Game Master) over the game's files. With KAT1 and LKW loaded together all lists are merged, seen with `entries "{ID}path list"`. What belongs to the Core stands only there, or it appears once per mod.
- Saved games: `save "x z"` writes and removes a vehicle, `load` brings it back (call it again for the answer). Needs a world with `SCR_PersistenceSystem`: a test addon of its own that depends on the mods and brings a `Configs/Systems/ChimeraSystemsConfig.conf` with it. Never put that into a mod.
- `lamps "x z"` lists every slot that can glow and its brightness. Warning lamps are slots `Warn_...`, a vehicle has only those of its lamps.
- `track "x z seconds model"` watches every bone of a part, `track` alone tells how far each went. Two runs of the same MG3 burst and reload agree to 1 cm. Reload with the key (`input "TurretReload 1 0.3"` of the mod), `DoReloadWeaponWith` skips the animation. The Fennek has a gun script of its own for four weapons.
- Markings: each mod derives its component from `Andx_CoreMarkingsComponent` (`GetSymbol`, `GetMaterial`, `GetMore`, `ApplyAll`) and its serializer from `Andx_CoreMarkingsComponentSerializer`, which only names the component. A subclass cannot give an inherited attribute another default: plate number and texts stand in the prefab.
- Convoy flag: the game's `FlagAnimationComponent` ignores wind and vehicle. Its cloth trails backwards and swings by 85 degrees to both sides. `Guide()` turns it into the free sector (`m_fFrom` to `m_fTo`), only within 80 m of the camera: put the camera there before measuring. `cloth "x z [flag] [wind from] [m/s]"` sets the wind and lists the bones. That the game's angle tells where the wind comes from is an assumption.
- Server test for any vehicle mod: `pwsh -File ../kat1_testserver/run_mod.ps1 -Car kat1|lkw|fennek|trailers`, under 2 minutes. `-Car swap` hands a truck with trailer between server and client 210 times: run it after every change to the joint, a wrong one crashes the client within seconds. Keep the screen on and unlocked: otherwise Windows slows the game about threefold, then use `-Wait 600` and do not trust gaps or times.
- End a Workbench by the process that listens on its port (`Get-NetTCPConnection -State Listen`). The first line of `netstat` may be a closed connection without a process: seven of them were left open that way, 7 GB of memory.
- The canvas stays in the mods, it differs too much.
