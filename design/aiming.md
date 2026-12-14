# Aiming and targeting

Status: **draft**.

With fixed cameras, the player often can't judge depth. That's why so many swings miss. 1.5 solves this with targeting, not with a free camera.

## Soft lock-on

- Holding **R1** (ready) locks onto the best target: the nearest enemy within a ~60° cone in front of Jennifer, weighted toward the stick direction.
- Jennifer faces the target while moving (strafing).
- A small, period-appropriate marker (an ink-like dot or a faint rose outline) shows the target. It can be switched off.
- If the target dies, the lock moves to the next nearest enemy after a short delay. If there isn't one, the lock drops.

## Target switching

- Flick the right stick left or right to switch to the next enemy in that direction.
- Flicking toward the camera picks the target closest to Jennifer.

## Swing assistance

- When a swing starts, Jennifer turns up to 45° toward the locked target, or the nearest enemy if nothing is locked.
- With a short blade, she steps forward up to about 0.5 m if the target is just out of reach.
- These don't apply when the target is behind Jennifer, so you can't spin around and hit something you can't see.

## Hitboxes

- Measure the original hitboxes first (Phase 1).
- If they're very small compared to the weapon model, make them match the model, with a small extra margin in the 1.5 preset.

## Ranged weapons

When a ranged weapon is available (for example the revolver from the story, or restored weapons), aiming locks to the target's body. Holding the stick up or down adjusts the aim height. There's no free-aim mode, since it doesn't fit fixed cameras.

## Options

| Option | Values | 1.5 default |
|---|---|---|
| Lock-on | Hold / Toggle / Off | Hold |
| Target marker | On / Off | On |
| Swing auto-turn | Off / Low (20°) / Normal (45°) | Normal |
