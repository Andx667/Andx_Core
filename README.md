# Andx Core

Shared base of Andx' vehicle mods for Arma Reforger: the scripts that more than one of them needs. It adds nothing to the game by itself.

Depends on the base game only, not on the Bundeswehr Mod, so that any vehicle mod can use it.

**Players** do not need to do anything: the game downloads Andx Core together with a mod that uses it.

## Contents

| Part | What it does |
| --- | --- |
| `Andx_CoreVehicle` | Small questions: is it a wreck, does it stand still, is this the driver, which entity has this network ID |
| `Andx_CorePartComponent` | Attached parts vanish or burn with their vehicle |
| `Andx_CoreMirrorsComponent` | Live pictures in the mirrors, only for a player who sees the glass |
| `Andx_CoreCarriedComponent` | Things a soldier carries in front of them; base class for hooks, tripods and the like |
| `Andx_CoreWinchComponent` | Winch with a cable at the front, at the rear or both. Pulls the vehicle to the hook, or the other vehicle here if the handbrake is on |
| `Andx_CoreHookComponent` | Its hook: is carried, holds on terrain, buildings and vehicles, draws the cable |
| `Andx_CoreSignalsComponent` | Positions of moving parts: the server decides, every player sees the same, also after joining later |
| `Andx_CoreDoorComponent` | Passes the state of the crew doors on to their animations |
| `Andx_CoreHitchComponent` | Coupling of a truck: place, types of trailer that fit, heaviest trailer |
| `Andx_CoreTrailerComponent` | Trailer: couples to any truck with a coupling that fits, follows its brakes and lamps. Its support wheel comes down when it is left alone and goes up when it is coupled, with a crank if it has one |
| `Andx_CoreTurntableTrailerComponent` | **Not tested yet.** The same for a trailer with two axles, whose front one sits on a turntable and is steered by the drawbar. The turntable can be locked for reversing (`Andx_CoreTurntableLockAction`) |
| `Andx_CoreFlagComponent` | Convoy flag: none, blue or green. Saved |
| `Andx_CoreWindowCoversComponent` | Covers on windows and headlamps of a parked vehicle, keeps the headlamps off. Saved, and in the Game Master's properties of a vehicle |
| `Andx_CoreMarkingsComponent` | Number plate, tape over it and tactical sign, each character a material of its own. Base class: the mod adds its symbols and materials. The tape is saved, and in the Game Master's properties of a vehicle |
| `Andx_CoreWarningLampsComponent` | Handbrake, battery, oil, heat and stop lamps on the dashboard, each in a slot `Warn_...` |
| `Andx_CoreBlackoutAction`, `Andx_CoreDriverActions.c` | Switches of the driver: blackout lights, lights, high beam, hazard lights |
| `Andx_CoreMG3Component` | Moving parts, belt, reload and hands of an MG3 on a post with a belt box |
| `Andx_CoreDepotSlot.c` | Vehicle depots in Conflict: parts without physics (lamps, canvas, covers) no longer cause script errors when a parking slot is checked |

## Couplings

| Type | For | Joint |
| --- | --- | --- |
| `JAW` | Drawbar eye in a jaw with a pin | Turns in every direction |
| `PINTLE` | Ring on a hook (NATO) | Turns in every direction |
| `BALL` | Light trailers | Turns in every direction |
| `FIFTH_WHEEL` | Semitrailers | Turns to the sides, nods up to 15 degrees, leans up to 4 degrees |

A truck can offer several types (`m_eTypes`), a trailer needs one (`m_eType`). `m_fMaxMass` limits the weight in kilograms, 0 means any.

## Use it in a mod

1. Add `FF96AC6B3F21D326` to `Dependencies` in the `.gproj` of the mod.
2. Put the working copy of this repository next to that of the mod. `tools/workbench.py` of the mod passes it to Workbench; another place goes into the variable `ANDX_CORE`.

## Test

`python tools/workbench.py start`, then `validate`, compiles the Core alone. `tool <command>` calls a function of `Andx_CoreNetApi.c`; from a vehicle mod the same is `python tools/workbench.py core <command>`.

## Licence

[Arma Public License](LICENSE)
